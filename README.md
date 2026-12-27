# mod-pocket-portal

Fork of [mod-pocket-portal](https://github.com/azerothcore/mod-pocket-portal) by the AzerothCore team, which gives players an item that summons a teleporter with a menu of destinations. This fork opens the menu from the item directly and moves every destination into a text file.

<!-- screenshot: The Pocket Portal destination menu (docs/mod-pocket-portal.png) -->

- Menus live in `pocketportal_menu.yml` and change on `.reload config`, with no rebuild.
- Each player has their own cooldown.
- After a trip to the hub (`PocketPortal.HubLabel`), the menu offers the way back.

## Install

Clone into your AzerothCore source: `git clone https://github.com/Tofu-Worldview-AzerothCore/mod-tofu-pocket-portal modules/mod-pocket-portal`, re-run CMake, and rebuild. Copy `conf/pocketportal.conf.dist` to `pocketportal.conf` and `conf/pocketportal_menu.yml.dist` to `pocketportal_menu.yml`.

Requires the Tofu client patch for the item to be right-clicked.

License: GPL-3.0. Maintained for [Tofu Worldview](https://github.com/Tofu-Worldview-AzerothCore).
