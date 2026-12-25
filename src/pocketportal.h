/* Tofu Worldview: what the Pocket Portal item (pocketportal.cpp) and A.R.T.H.A.S (pocketportal_teleporter.cpp) share. */

#ifndef TOFU_POCKETPORTAL_H
#define TOFU_POCKETPORTAL_H

#include "Define.h"
#include "ObjectGuid.h"

class Player;

namespace PocketPortal
{
    // The item's rules (not in combat, a duel, a battleground, and so on). Tells the player when the answer is no.
    bool CheckUse(Player* player);

    // Opens the top page of the destination menu. source is what the client sends its clicks back to: A.R.T.H.A.S, or the item itself.
    void OpenMenu(Player* player, ObjectGuid source);

    // Handles a click in the menu: opens a page or teleports.
    void SelectOption(Player* player, ObjectGuid source, uint32 sender, uint32 action);
}

#endif
