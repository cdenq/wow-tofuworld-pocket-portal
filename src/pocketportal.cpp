/* Credits: Micrah/Milestorme Module creator */
/* Tofu Worldview changes: per-player cooldown, every use is handled by the script so the item's own spell never casts, and the item opens the destination menu itself instead of summoning a teleporter.
 * Never summon a creature here: the 3.3.5a client can crash when it creates one as a passenger of a moving ship (gunship, zeppelin, or boat). */

#include "Config.h"
#include "DataMap.h"
#include "GameTime.h"
#include "Item.h"
#include "Map.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ScriptedGossip.h"
#include "SharedDefines.h"
#include "StringFormat.h"
#include "Unit.h"

#include "pocketportal.h"

#include <algorithm>

namespace
{
    constexpr char const* POCKET_PORTAL_DATA_KEY = "TofuPocketPortal";

    // Per-player state, stored on the Player object itself, so each player has their own cooldown and it is only touched from that player's map thread.
    struct PocketPortalData : public DataMap::Base
    {
        bool hasUsed = false;
        Milliseconds lastUse = 0ms;
    };
}

bool PocketPortal::CheckUse(Player* player)
{
    if (!sConfigMgr->GetOption<bool>("PocketPortal.Enable", true))
    {
        player->SendSystemMessage("The Pocket Portal is disabled on this server.");
        return false;
    }

    if (player->duel || player->GetMap()->IsBattleArena() || player->InBattleground() || player->HasFlag(UNIT_FIELD_FLAGS_2, UNIT_FLAG2_FEIGN_DEATH) || player->isDead() || player->IsInCombat() || player->IsInFlight() || player->HasStealthAura() || player->HasInvisibilityAura())
    {
        player->SendSystemMessage("You can't use the Pocket Portal right now.");
        return false;
    }

    return true;
}

class pocket_portal : public ItemScript
{
public:
    pocket_portal() : ItemScript("pocket_portal") { }

    // Every path returns true: true tells the core the use was handled here, so it does not cast the item's own on-use spell.
    bool OnUse(Player* player, Item* item, SpellCastTargets const& /*targets*/) override
    {
        if (!PocketPortal::CheckUse(player))
            return true;

        PocketPortalData* data = player->CustomData.GetDefault<PocketPortalData>(POCKET_PORTAL_DATA_KEY);

        Milliseconds const now = GameTime::GetGameTimeMS();
        Milliseconds const cooldown = Seconds(std::max<int32>(0, sConfigMgr->GetOption<int32>("PocketPortal.Cooldown", 3)));

        if (data->hasUsed && now < data->lastUse + cooldown)
        {
            Milliseconds const remaining = data->lastUse + cooldown - now;
            uint32 const secondsLeft = uint32((remaining.count() + 999) / 1000);
            player->SendSystemMessage(Acore::StringFormat("Pocket Portal is on cooldown. Try again in {} seconds.", secondsLeft));
            return true;
        }

        data->lastUse = now;
        data->hasUsed = true;
        PocketPortal::OpenMenu(player, item->GetGUID());
        return true;
    }

    // Clicks in the menu the item opened. There is no NPC to walk away from, so the item's rules are checked again at each click.
    void OnGossipSelect(Player* player, Item* item, uint32 sender, uint32 action) override
    {
        if (!PocketPortal::CheckUse(player))
        {
            CloseGossipMenuFor(player);
            return;
        }

        PocketPortal::SelectOption(player, item->GetGUID(), sender, action);
    }
};

void AddSC_pocket_portal_teleporter();
void AddSC_pocket_portal_return();

void Addmod_pocket_portalScripts()
{
    new pocket_portal();
    AddSC_pocket_portal_teleporter();
    AddSC_pocket_portal_return();
}
