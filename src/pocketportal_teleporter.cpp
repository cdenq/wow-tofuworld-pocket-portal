/* Tofu Worldview: A.R.T.H.A.S <Teleporter> (creature 900000, ScriptName npc_tofu_pocket_portal).
 * Every menu page and teleport comes from pocketportal_menu.yml in configs/modules (conf key PocketPortal.MenuFile), read at startup and again on .reload config, so menus change without a rebuild or restart.
 * A list value [map, x, y, z, orientation(, icon)] is a teleport button; a nested list or mapping is a submenu (cogwheel icon). Back is added as the last button of every page except the top one and returns one level up.
 * He stands on GM Island. The Pocket Portal item opens the same menu itself (pocketportal.cpp), so the menu functions take the GUID the clicks come back to, not a creature.
 * The hub button (conf PocketPortal.HubLabel) reads Original Location while the character stands at the hub it was teleported to (pocketportal_return.cpp). A Wayfarer sees that button alone, an Exiled character none that leads to GM Island, and the greeting says why.
 * If the file is missing or broken at a reload, the previous menu stays; at startup the NPC then shows only its greeting.
 */

#include "Config.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "GridDefines.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ScriptedGossip.h"
#include "WorldScript.h"

#include "pocketportal.h"
#include "pocketportal_menu.h"

#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace
{
    constexpr uint32 GREETING_TEXT = 900013;    // npc_text "Arcane Robotic Teleportation & Hyperspace Access System: ONLINE." (module SQL)
    constexpr uint32 WAYFARER_TEXT = 900246;    // sworn to travel the world: the hub and back only
    constexpr uint32 EXILED_TEXT = 900247;      // banned from GM Island: every other button is still there
    constexpr uint32 NOWHERE_TEXT = 900248;     // both of them: no button is left
    constexpr uint32 ACTION_ROOT = 1;
    constexpr uint32 ACTION_RETURN = 2;
    constexpr uint32 ACTION_NODE_BASE = 100;
    constexpr char const* BACK_LABEL = "Back";
    constexpr char const* RETURN_LABEL = "Original Location";

    // The live tree. Readers copy the shared pointer under the lock, then read the immutable tree without it, so a reload never changes a tree a gossip handler is using.
    std::mutex sMenuLock;
    std::shared_ptr<PocketPortalMenu::Tree const> sMenu;
    uint32 sGeneration = 0;
    PocketPortal::Hub sHub;

    std::shared_ptr<PocketPortalMenu::Tree const> GetMenu()
    {
        std::lock_guard<std::mutex> guard(sMenuLock);
        return sMenu;
    }

    std::string MenuPath()
    {
        std::string file = sConfigMgr->GetOption<std::string>("PocketPortal.MenuFile", "pocketportal_menu.yml");
        bool absolute = !file.empty() && (file[0] == '/' || file[0] == '\\' || (file.size() > 1 && file[1] == ':'));
        return absolute ? file : sConfigMgr->GetConfigPath() + "modules/" + file;
    }

    void LoadMenu(bool reload)
    {
        std::string const path = MenuPath();
        std::ifstream in(path, std::ios::binary);
        if (!in)
        {
            LOG_ERROR("module", "PocketPortal: cannot open the menu file '{}' (conf PocketPortal.MenuFile). {}", path, GetMenu() ? "Keeping the previous menu." : "A.R.T.H.A.S shows no buttons.");
            return;
        }

        auto tree = std::make_shared<PocketPortalMenu::Tree>();
        std::vector<std::string> warnings;
        std::string error;
        bool ok = PocketPortalMenu::Parse(in, *tree, warnings, error, [](float x, float y, float z, float o) { return Acore::IsValidMapCoord(x, y, z, o); });

        for (std::string const& warning : warnings)
            LOG_WARN("module", "PocketPortal: {}: {}", path, warning);

        if (!ok)
        {
            LOG_ERROR("module", "PocketPortal: {}: {} {}", path, error, GetMenu() ? "Keeping the previous menu." : "A.R.T.H.A.S shows no buttons.");
            return;
        }

        std::string const hubLabel = sConfigMgr->GetOption<std::string>("PocketPortal.HubLabel", "Guild Hub");
        PocketPortal::Hub hub;
        for (uint32 child : tree->rootChildren)
        {
            PocketPortalMenu::Node const& node = tree->nodes[child];
            if (hub.known || !node.teleport || node.label != hubLabel)
                continue;
            hub.known = true;
            hub.spot = WorldLocation(node.mapId, node.x, node.y, node.z, node.o);
        }
        if (!hub.known)
            LOG_WARN("module", "PocketPortal: {}: no teleport named \"{}\" on the top page (conf PocketPortal.HubLabel), so nobody is offered Original Location and a Wayfarer has no destination.", path, hubLabel);

        uint32 teleports = 0;
        for (PocketPortalMenu::Node const& node : tree->nodes)
            if (node.teleport)
                ++teleports;

        {
            std::lock_guard<std::mutex> guard(sMenuLock);
            tree->generation = ++sGeneration;
            sMenu = tree;
            sHub = hub;
        }

        LOG_INFO("module", "PocketPortal: {} menu from {}: {} entries ({} teleports, {} submenus, {} on the top page), {} warning(s).", reload ? "reloaded" : "loaded", path, tree->nodes.size(), teleports, tree->nodes.size() - teleports, tree->rootChildren.size(), warnings.size());
    }

    bool IsHub(PocketPortalMenu::Node const& node, PocketPortal::Hub const& hub)
    {
        return hub.known && node.teleport && node.mapId == hub.spot.GetMapId() && node.x == hub.spot.GetPositionX() && node.y == hub.spot.GetPositionY() && node.z == hub.spot.GetPositionZ();
    }

    // Whether the character's challenges leave it this button.
    bool IsOpenTo(Player* player, PocketPortalMenu::Node const& node, PocketPortal::Hub const& hub)
    {
        if (PocketPortal::IsWayfarer(player) && !IsHub(node, hub))
            return false;
        return !node.teleport || !PocketPortal::IsClosedTo(player, node.mapId, node.x, node.y, node.z);
    }

    // index -1 is the top page.
    void SendPage(Player* player, ObjectGuid source, PocketPortalMenu::Tree const* tree, int32 index)
    {
        ClearGossipMenuFor(player);

        PocketPortal::Hub const hub = PocketPortal::GetHub();
        bool const wayfarer = PocketPortal::IsWayfarer(player);
        bool const hubClosed = hub.known && PocketPortal::IsClosedTo(player, hub.spot.GetMapId(), hub.spot.GetPositionX(), hub.spot.GetPositionY(), hub.spot.GetPositionZ());
        bool const canReturn = PocketPortal::HasReturn(player);
        uint32 text = GREETING_TEXT;
        if (wayfarer)
            text = hubClosed && !canReturn ? NOWHERE_TEXT : WAYFARER_TEXT;
        else if (hubClosed)
            text = EXILED_TEXT;

        if (tree)
        {
            uint32 const sender = tree->generation;
            std::vector<uint32> const& children = index < 0 ? tree->rootChildren : tree->nodes[index].children;

            for (uint32 child : children)
            {
                PocketPortalMenu::Node const& c = tree->nodes[child];
                if (canReturn && index < 0 && IsHub(c, hub))
                {
                    AddGossipItemFor(player, c.icon, RETURN_LABEL, sender, ACTION_RETURN);
                    continue;
                }
                if (!IsOpenTo(player, c, hub))
                    continue;
                AddGossipItemFor(player, c.icon, c.label, sender, ACTION_NODE_BASE + child);
            }

            if (index >= 0)
            {
                int32 parent = tree->nodes[index].parent;
                AddGossipItemFor(player, PocketPortalMenu::ICON_BACK, BACK_LABEL, sender, parent < 0 ? ACTION_ROOT : ACTION_NODE_BASE + uint32(parent));
            }
        }

        SendGossipMenuFor(player, text, source);
    }
}

PocketPortal::Hub PocketPortal::GetHub()
{
    std::lock_guard<std::mutex> guard(sMenuLock);
    return sHub;
}

void PocketPortal::OpenMenu(Player* player, ObjectGuid source)
{
    auto tree = GetMenu();
    SendPage(player, source, tree.get(), -1);
}

void PocketPortal::SelectOption(Player* player, ObjectGuid source, uint32 sender, uint32 action)
{
    auto tree = GetMenu();
    if (!tree)
    {
        CloseGossipMenuFor(player);
        return;
    }

    if (action == ACTION_RETURN)
    {
        CloseGossipMenuFor(player);
        if (HasReturn(player))
            GoBack(player);
        return;
    }

    // A menu opened before a .reload config carries the old generation; its indexes may now point elsewhere, so start over at the top.
    if (sender != tree->generation || action < ACTION_NODE_BASE || action - ACTION_NODE_BASE >= tree->nodes.size())
    {
        SendPage(player, source, tree.get(), -1);
        return;
    }

    uint32 const index = action - ACTION_NODE_BASE;
    PocketPortalMenu::Node const& node = tree->nodes[index];
    if (!IsOpenTo(player, node, GetHub())) // taken a challenge while the menu was open
    {
        SendPage(player, source, tree.get(), -1);
        return;
    }
    if (!node.teleport)
    {
        SendPage(player, source, tree.get(), int32(index));
        return;
    }

    CloseGossipMenuFor(player);
    if (!player->TeleportTo(node.mapId, node.x, node.y, node.z, node.o))
        LOG_WARN("module", "PocketPortal: teleport '{}' to map {} ({}, {}, {}) failed for {}.", node.path, node.mapId, node.x, node.y, node.z, player->GetName());
}

class npc_tofu_pocket_portal : public CreatureScript
{
public:
    npc_tofu_pocket_portal() : CreatureScript("npc_tofu_pocket_portal") { }

    bool OnGossipHello(Player* player, Creature* creature) override
    {
        player->TalkedToCreature(creature->GetEntry(), creature->GetGUID());
        PocketPortal::OpenMenu(player, creature->GetGUID());
        return true;
    }

    bool OnGossipSelect(Player* player, Creature* creature, uint32 sender, uint32 action) override
    {
        PocketPortal::SelectOption(player, creature->GetGUID(), sender, action);
        return true;
    }
};

class PocketPortal_World : public WorldScript
{
public:
    PocketPortal_World() : WorldScript("PocketPortal_World", { WORLDHOOK_ON_AFTER_CONFIG_LOAD }) { }

    void OnAfterConfigLoad(bool reload) override
    {
        LoadMenu(reload);
    }
};

void AddSC_pocket_portal_teleporter()
{
    new PocketPortal_World();
    new npc_tofu_pocket_portal();
}
