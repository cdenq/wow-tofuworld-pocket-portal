/* Tofu Worldview: A.R.T.H.A.S <Teleporter> (creature 900000, ScriptName npc_tofu_pocket_portal).
 * Every menu page and teleport comes from pocketportal_menu.yml in configs/modules (conf key PocketPortal.MenuFile), read at startup and again on .reload config, so menus change without a rebuild or restart.
 * A list value [map, x, y, z, orientation(, icon)] is a teleport button; a nested list or mapping is a submenu (cogwheel icon). Back is added as the last button of every page except the top one and returns one level up.
 * He stands on GM Island. The Pocket Portal item opens the same menu itself (pocketportal.cpp), so the menu functions take the GUID the clicks come back to, not a creature.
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
    constexpr uint32 ACTION_ROOT = 1;
    constexpr uint32 ACTION_NODE_BASE = 100;
    constexpr char const* BACK_LABEL = "Back";

    // The live tree. Readers copy the shared pointer under the lock, then read the immutable tree without it, so a reload never changes a tree a gossip handler is using.
    std::mutex sMenuLock;
    std::shared_ptr<PocketPortalMenu::Tree const> sMenu;
    uint32 sGeneration = 0;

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

        uint32 teleports = 0;
        for (PocketPortalMenu::Node const& node : tree->nodes)
            if (node.teleport)
                ++teleports;

        {
            std::lock_guard<std::mutex> guard(sMenuLock);
            tree->generation = ++sGeneration;
            sMenu = tree;
        }

        LOG_INFO("module", "PocketPortal: {} menu from {}: {} entries ({} teleports, {} submenus, {} on the top page), {} warning(s).", reload ? "reloaded" : "loaded", path, tree->nodes.size(), teleports, tree->nodes.size() - teleports, tree->rootChildren.size(), warnings.size());
    }

    // index -1 is the top page.
    void SendPage(Player* player, ObjectGuid source, PocketPortalMenu::Tree const* tree, int32 index)
    {
        ClearGossipMenuFor(player);

        if (tree)
        {
            uint32 const sender = tree->generation;
            std::vector<uint32> const& children = index < 0 ? tree->rootChildren : tree->nodes[index].children;

            for (uint32 child : children)
            {
                PocketPortalMenu::Node const& c = tree->nodes[child];
                AddGossipItemFor(player, c.icon, c.label, sender, ACTION_NODE_BASE + child);
            }

            if (index >= 0)
            {
                int32 parent = tree->nodes[index].parent;
                AddGossipItemFor(player, PocketPortalMenu::ICON_BACK, BACK_LABEL, sender, parent < 0 ? ACTION_ROOT : ACTION_NODE_BASE + uint32(parent));
            }
        }

        SendGossipMenuFor(player, GREETING_TEXT, source);
    }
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

    // A menu opened before a .reload config carries the old generation; its indexes may now point elsewhere, so start over at the top.
    if (sender != tree->generation || action < ACTION_NODE_BASE || action - ACTION_NODE_BASE >= tree->nodes.size())
    {
        SendPage(player, source, tree.get(), -1);
        return;
    }

    uint32 const index = action - ACTION_NODE_BASE;
    PocketPortalMenu::Node const& node = tree->nodes[index];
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
