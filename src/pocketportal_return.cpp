/* Tofu Worldview: the way back from the Guild Hub (Chris, 2026-12-25).
 * The hub is wherever the menu's Guild Hub button leads (conf PocketPortal.HubLabel, PocketPortal.HubRange), so moving that button moves all of this with it.
 * - Whatever teleports a character to the hub (the Pocket Portal, Kreemo, a hearthstone, a summons), the spot it leaves is kept. On the hub the menu then offers Original Location instead of the hub.
 * - Leaving the hub in any way, Original Location included, forgets the spot.
 * - From a dungeon or raid the spot is its entrance outside: going straight back in could land in a fresh copy past its bosses. From the air it is the ground (or the water) below, since a far teleport takes the mount away.
 * - From a ship, a zeppelin, or a flight path it is the hearthstone's place.
 * - Kept in character_settings (source SETTING_SOURCE), so it survives a logout at the hub. The core deletes those rows with the character.
 * - Exiled characters (mod-challenge-modes) are refused a menu teleport to GM Island here; the other ways there are refused by that module.
 */

#include "Config.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ScriptMgr.h"
#include "WorldScript.h"
#include "WorldSession.h"

#include "pocketportal.h"

#if __has_include("ChallengeModes.h")
#include "ChallengeModes.h"
#define TOFU_HAS_CHALLENGE_MODES
#endif

#include <algorithm>
#include <bit>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
    std::string const SETTING_SOURCE = "mod-pocket-portal";
    // Setting indexes. Never renumber. The coordinates are the bits of the float.
    constexpr uint8 SETTING_MAP = 0; // map ID + 1, 0 = no spot kept
    constexpr uint8 SETTING_X = 1;
    constexpr uint8 SETTING_Y = 2;
    constexpr uint8 SETTING_Z = 3;
    constexpr uint8 SETTING_O = 4;

    constexpr uint32 CHECK_MS = 1000;
    constexpr float AIR_HEIGHT = 3.0f; // higher than this above the ground counts as in the air

    // Everyone with a spot kept. Filled on the map threads and at login, checked on the world thread.
    std::mutex sLock;
    std::unordered_map<ObjectGuid, WorldLocation> sReturns;

    // Whether the character was on a ship, a zeppelin, or a flight path at the last check. Written on the world thread while no map runs.
    struct Riding : public DataMap::Base { bool now = false; };
    std::string const RIDING_KEY = "TofuPortalRiding";

    bool Near(PocketPortal::Hub const& hub, uint32 mapId, float x, float y, float z)
    {
        if (!hub.known || mapId != hub.spot.GetMapId())
            return false;
        float const range = std::max(1.0f, sConfigMgr->GetOption<float>("PocketPortal.HubRange", 300.0f));
        return hub.spot.GetExactDistSq(x, y, z) <= range * range;
    }

    bool AtHub(Player* player)
    {
        return Near(PocketPortal::GetHub(), player->GetMapId(), player->GetPositionX(), player->GetPositionY(), player->GetPositionZ());
    }

    // Where the character should come back to. False when there is no such place.
    bool SpotOf(Player* player, WorldLocation& spot)
    {
        Map* map = player->FindMap();
        if (!map)
            return false;

        if (map->IsBattlegroundOrArena())
        {
            spot = player->GetEntryPoint();
            return spot.GetMapId() != MAPID_INVALID;
        }
        if (map->Instanceable())
        {
            AreaTriggerTeleport const* exit = sObjectMgr->GetGoBackTrigger(map->GetId());
            if (!exit)
                return false;
            spot = WorldLocation(exit->target_mapId, exit->target_X, exit->target_Y, exit->target_Z, exit->target_Orientation);
            return true;
        }

        // The ship or the flight is gone by the time it comes back. The core has already taken it off both when this runs, so the last check counts.
        if (Riding const* riding = player->CustomData.Get<Riding>(RIDING_KEY); riding && riding->now)
        {
            spot = WorldLocation(player->m_homebindMapId, player->m_homebindX, player->m_homebindY, player->m_homebindZ, player->GetOrientation());
            return !Near(PocketPortal::GetHub(), spot.GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ());
        }

        spot = WorldLocation(player->GetMapId(), player->GetPositionX(), player->GetPositionY(), player->GetPositionZ(), player->GetOrientation());
        float const level = player->GetMapWaterOrGroundLevel(player->GetPositionX(), player->GetPositionY(), player->GetPositionZ());
        if (level > INVALID_HEIGHT && player->GetPositionZ() - level > AIR_HEIGHT)
            spot.m_positionZ = level + 0.5f;
        return true;
    }

    void Keep(Player* player, WorldLocation const& spot)
    {
        {
            std::lock_guard<std::mutex> guard(sLock);
            sReturns[player->GetGUID()] = spot;
        }
        player->UpdatePlayerSetting(SETTING_SOURCE, SETTING_X, std::bit_cast<uint32>(spot.GetPositionX()));
        player->UpdatePlayerSetting(SETTING_SOURCE, SETTING_Y, std::bit_cast<uint32>(spot.GetPositionY()));
        player->UpdatePlayerSetting(SETTING_SOURCE, SETTING_Z, std::bit_cast<uint32>(spot.GetPositionZ()));
        player->UpdatePlayerSetting(SETTING_SOURCE, SETTING_O, std::bit_cast<uint32>(spot.GetOrientation()));
        player->UpdatePlayerSetting(SETTING_SOURCE, SETTING_MAP, spot.GetMapId() + 1); // last: it makes the row count
    }

    void Forget(Player* player)
    {
        {
            std::lock_guard<std::mutex> guard(sLock);
            sReturns.erase(player->GetGUID());
        }
        if (player->GetPlayerSetting(SETTING_SOURCE, SETTING_MAP).value)
            player->UpdatePlayerSetting(SETTING_SOURCE, SETTING_MAP, 0);
    }
}

bool PocketPortal::HasReturn(Player* player)
{
    if (!AtHub(player))
        return false;
    std::lock_guard<std::mutex> guard(sLock);
    return sReturns.contains(player->GetGUID());
}

void PocketPortal::GoBack(Player* player)
{
    WorldLocation spot;
    {
        std::lock_guard<std::mutex> guard(sLock);
        auto it = sReturns.find(player->GetGUID());
        if (it == sReturns.end())
            return;
        spot = it->second;
    }
    // The spot is forgotten by the check below once the character is gone from the hub.
    if (!player->TeleportTo(spot))
        player->SendSystemMessage("The Pocket Portal can't reach your original location right now.");
}

bool PocketPortal::IsClosedTo([[maybe_unused]] Player* player, [[maybe_unused]] uint32 mapId, [[maybe_unused]] float x, [[maybe_unused]] float y, [[maybe_unused]] float z)
{
#ifdef TOFU_HAS_CHALLENGE_MODES
    return sChallengeModes->isExiled(player) && ChallengeModes::isOnGMIsland(mapId, x, y, z);
#else
    return false;
#endif
}

bool PocketPortal::IsWayfarer([[maybe_unused]] Player* player)
{
#ifdef TOFU_HAS_CHALLENGE_MODES
    return sChallengeModes->challengeEnabledForPlayer(SETTING_QUEST_XP_ONLY, player);
#else
    return false;
#endif
}

class PocketPortal_ReturnPlayer : public PlayerScript
{
public:
    PocketPortal_ReturnPlayer() : PlayerScript("PocketPortal_ReturnPlayer", { PLAYERHOOK_ON_LOGIN, PLAYERHOOK_ON_LOGOUT, PLAYERHOOK_ON_BEFORE_TELEPORT }) { }

    bool OnPlayerBeforeTeleport(Player* player, uint32 mapid, float x, float y, float z, float /*orientation*/, uint32 /*options*/, Unit* /*target*/) override
    {
        if (player->GetSession()->IsHeadless() || !player->IsInWorld())
            return true;
        // A teleport that another module or the core still refuses leaves the character where it is, and the check below forgets the spot again.
        WorldLocation spot;
        if (Near(PocketPortal::GetHub(), mapid, x, y, z) && !AtHub(player) && SpotOf(player, spot))
            Keep(player, spot);
        return true;
    }

    void OnPlayerLogin(Player* player) override
    {
        if (player->GetSession()->IsHeadless()) // reading a setting creates its row, and no bot needs one
            return;
        uint32 const map = player->GetPlayerSetting(SETTING_SOURCE, SETTING_MAP).value;
        if (!map)
            return;
        auto read = [player](uint8 index) { return std::bit_cast<float>(player->GetPlayerSetting(SETTING_SOURCE, index).value); };
        std::lock_guard<std::mutex> guard(sLock);
        sReturns[player->GetGUID()] = WorldLocation(map - 1, read(SETTING_X), read(SETTING_Y), read(SETTING_Z), read(SETTING_O));
    }

    void OnPlayerLogout(Player* player) override
    {
        std::lock_guard<std::mutex> guard(sLock);
        sReturns.erase(player->GetGUID());
    }
};

class PocketPortal_ReturnWorld : public WorldScript
{
public:
    PocketPortal_ReturnWorld() : WorldScript("PocketPortal_ReturnWorld", { WORLDHOOK_ON_UPDATE }) { }

    void OnUpdate(uint32 diff) override
    {
        _elapsed += diff;
        if (_elapsed < CHECK_MS)
            return;
        _elapsed = 0;

        {
            std::shared_lock<std::shared_mutex> lock(*HashMapHolder<Player>::GetLock());
            for (auto const& [guid, player] : ObjectAccessor::GetPlayers())
                if (player && player->IsInWorld() && !player->IsBeingTeleported() && !player->GetSession()->IsHeadless())
                    player->CustomData.GetDefault<Riding>(RIDING_KEY)->now = player->GetTransport() || player->IsInFlight();
        }

        std::vector<ObjectGuid> kept;
        {
            std::lock_guard<std::mutex> guard(sLock);
            for (auto const& entry : sReturns)
                kept.push_back(entry.first);
        }
        for (ObjectGuid const& guid : kept)
            if (Player* player = ObjectAccessor::FindPlayer(guid))
                if (!player->IsBeingTeleported() && !AtHub(player))
                    Forget(player);
    }

private:
    uint32 _elapsed = 0;
};

void AddSC_pocket_portal_return()
{
    new PocketPortal_ReturnPlayer();
    new PocketPortal_ReturnWorld();
}
