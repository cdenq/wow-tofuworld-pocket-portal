/* Tofu Worldview: the A.R.T.H.A.S menu tree, read from a YAML file (pocketportal_menu.yml). Only standard headers here, so the parser builds and tests without the core. */

#ifndef TOFU_POCKETPORTAL_MENU_H
#define TOFU_POCKETPORTAL_MENU_H

#include <cstdint>
#include <functional>
#include <istream>
#include <string>
#include <vector>

namespace PocketPortalMenu
{
    constexpr std::uint32_t ICON_PAGE = 4;          // GOSSIP_ICON_INTERACT_1, cogwheel: opens a page
    constexpr std::uint32_t ICON_TELEPORT = 2;      // GOSSIP_ICON_TAXI, flight marker: default for a teleport
    constexpr std::uint32_t ICON_BACK = 0;          // GOSSIP_ICON_CHAT, plain chat bubble (every Back on GM Island)
    constexpr std::uint32_t MAX_ICON = 20;          // GOSSIP_ICON_CHAT_20; 14 and 15 are invalid
    constexpr std::size_t MAX_ROOT_BUTTONS = 32;    // GOSSIP_MAX_MENU_ITEMS
    constexpr std::size_t MAX_PAGE_BUTTONS = 31;    // GOSSIP_MAX_MENU_ITEMS minus Back
    constexpr std::size_t MAX_NODES = 5000;

    struct Node
    {
        std::string label;
        std::string path;                           // labels from the root joined with " > ", for log lines
        std::uint32_t icon = ICON_PAGE;
        std::int32_t parent = -1;                   // -1 means the root page
        bool teleport = false;
        std::uint32_t mapId = 0;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float o = 0.0f;
        std::vector<std::uint32_t> children;        // node indexes in file order
    };

    struct Tree
    {
        std::uint32_t generation = 0;
        std::vector<Node> nodes;
        std::vector<std::uint32_t> rootChildren;
    };

    // Checks x, y, z, o of a teleport; the game passes Acore::IsValidMapCoord. The map ID is checked by Player::TeleportTo at click time, because the map store is not loaded when the file is first read.
    using CoordCheck = std::function<bool(float, float, float, float)>;

    // Parses the YAML text into tree. Returns false and sets error when the file cannot be used at all (bad YAML, wrong root type); bad entries are skipped with one line each in warnings.
    bool Parse(std::istream& in, Tree& tree, std::vector<std::string>& warnings, std::string& error, CoordCheck const& coordCheck);
}

#endif
