/* Tofu Worldview: what the Pocket Portal item (pocketportal.cpp), A.R.T.H.A.S (pocketportal_teleporter.cpp), and the way back from the hub (pocketportal_return.cpp) share. mod-tofu-innkeeper uses IsClosedTo. */

#ifndef TOFU_POCKETPORTAL_H
#define TOFU_POCKETPORTAL_H

#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"

class Player;

namespace PocketPortal
{
    // The item's rules (not in combat, a duel, a battleground, and so on). Tells the player when the answer is no.
    bool CheckUse(Player* player);

    // Opens the top page of the destination menu. source is what the client sends its clicks back to: A.R.T.H.A.S, or the item itself.
    void OpenMenu(Player* player, ObjectGuid source);

    // Handles a click in the menu: opens a page or teleports.
    void SelectOption(Player* player, ObjectGuid source, uint32 sender, uint32 action);

    // The Guild Hub: where the menu's button of that name leads (conf PocketPortal.HubLabel). known is false when the menu has no such button.
    struct Hub
    {
        bool known = false;
        WorldLocation spot;
    };
    Hub GetHub();

    // The character stands at the hub and the spot it came from is kept, and the teleport back to it.
    bool HasReturn(Player* player);
    void GoBack(Player* player);

    // Challenges (mod-challenge-modes): an Exiled character may not be taken to this place (GM Island), and a Wayfarer's portal leads only to the hub and back.
    bool IsClosedTo(Player* player, uint32 mapId, float x, float y, float z);
    bool IsWayfarer(Player* player);
}

#endif
