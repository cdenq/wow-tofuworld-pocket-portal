-- --------------------------------------------------------------------------------------
-- Pocket Portal (Tofu Worldview fork)
--
-- What it changes: item 900000 "Pocket Portal" (Heirloom quality, Bind-on-Account, cannot be sold or bought), teleporter NPC 900000 "A.R.T.H.A.S" <Teleporter> with ScriptName npc_tofu_pocket_portal and greeting npc_text 900013, and the removal of the NPC's old database menus (gossip_menu and gossip_menu_option 900000 to 900026, its SmartAI rows).
-- Since 2026-12-05 every menu page and teleport is built by the C++ script from configs/modules/pocketportal_menu.yml (conf PocketPortal.MenuFile; format in conf/pocketportal_menu.yml.dist), so this file holds no menus.
-- Target schema: acore_world (module SQL, applied by the worldserver updater with state MODULE).
-- Restart: worldserver restart; players need a cleared client Cache only after an item, name, or npc_text change.
-- Tofu changes from upstream: NPC renamed from "Jeffery" to "A.R.T.H.A.S" <Teleporter>; IDs moved from item 701002, creature 128, menus 92000 and 1200000 into the Tofu custom range; not sold by any vendor; SellPrice 0 and BuyPrice 0; spellcategory_1 cleared; menus moved from gossip_menu_option and SmartAI to the YAML file read by the script.
-- Re-runnable: every insert is preceded by a delete of the same keys.
-- Check:
--   SELECT entry, name, Quality, Flags, bonding, BuyPrice, SellPrice, ScriptName FROM acore_world.item_template WHERE entry = 900000; -- expected 1 row: Pocket Portal, 7, 134217728, 1, 0, 0, pocket_portal
--   SELECT COUNT(*) FROM acore_world.npc_vendor WHERE item = 900000; -- expected 0
--   SELECT entry, name, subname, gossip_menu_id, AIName, ScriptName FROM acore_world.creature_template WHERE entry = 900000; -- expected 900000, A.R.T.H.A.S, Teleporter, 0, '', npc_tofu_pocket_portal
--   SELECT COUNT(*) FROM acore_world.gossip_menu WHERE MenuID BETWEEN 900000 AND 900026; -- expected 0
--   SELECT COUNT(*) FROM acore_world.gossip_menu_option WHERE MenuID BETWEEN 900000 AND 900026; -- expected 0
--   SELECT COUNT(*) FROM acore_world.smart_scripts WHERE entryorguid = 900000 AND source_type = 0; -- expected 0
--   SELECT ID, text0_0 FROM acore_world.npc_text WHERE ID = 900013; -- expected 1 row with the ONLINE line
-- --------------------------------------------------------------------------------------
SET
@ITEMENTRY      := 900000,
@NAME           := "Pocket Portal",
@QUALITY        := 7,
@FLAGS          := 134217728, -- ITEM_FLAG_IS_BOUND_TO_ACCOUNT
@SPELL          := 51371,     -- on-use spell; never cast (the script handles every use), but the client needs an on-use spell to let the item be used
@SCRIPTNAME     := 'pocket_portal';

-- Not sold by any vendor
DELETE FROM `npc_vendor` WHERE `item` = @ITEMENTRY;

-- --------------------------------------------------------------------------------------
-- Teleporter Item (columns not listed keep their table defaults)
-- --------------------------------------------------------------------------------------
DELETE FROM `item_template` WHERE `entry` = @ITEMENTRY;
INSERT INTO `item_template` (`entry`, `class`, `subclass`, `name`, `displayid`, `Quality`, `Flags`, `BuyCount`, `BuyPrice`, `SellPrice`, `InventoryType`, `AllowableClass`, `AllowableRace`, `ItemLevel`, `RequiredLevel`, `maxcount`, `stackable`, `spellid_1`, `spelltrigger_1`, `spellcharges_1`, `spellcooldown_1`, `spellcategory_1`, `spellcategorycooldown_1`, `bonding`, `description`, `Material`, `ScriptName`, `VerifiedBuild`) VALUES
(@ITEMENTRY, 0, 0, @NAME, 28862, @QUALITY, @FLAGS, 1, 0, 0, 0, -1, -1, 1, 0, 1, 1, @SPELL, 0, 0, -1, 0, -1, 1, 'This humming stone remembers every road in Azeroth, and a few beyond it.', -1, @SCRIPTNAME, 12340);

SET @ENTRY       := 900000;
SET @NAME_NPC    := 'A.R.T.H.A.S';
SET @GREET_TEXT  := 900013; -- npc_text shown on every menu page by the script (registry: npc_text 900013, pocket-portal)
SET @NPC_SCRIPT  := 'npc_tofu_pocket_portal'; -- C++ gossip script; every menu comes from configs/modules/pocketportal_menu.yml

-- --------------------------------------------------------------------------------------
-- Teleporter NPC
-- `modelid` = 30076 (Jeeves), 27320 (Goblin Mechanic), 21572 (Elven Portal Master)
-- --------------------------------------------------------------------------------------
DELETE FROM `creature_template` WHERE `entry` = @ENTRY;
INSERT INTO `creature_template` (`entry`, `name`, `subname`, `IconName`, `gossip_menu_id`, `minlevel`, `maxlevel`, `HealthModifier`, `ManaModifier`, `ArmorModifier`, `faction`, `npcflag`, `speed_walk`, `speed_run`, `rank`, `DamageModifier`, `unit_class`, `unit_flags`, `type`, `type_flags`, `RegenHealth`, `flags_extra`, `AIName`, `ScriptName`) VALUES
(@ENTRY, @NAME_NPC, 'Teleporter', 'Directions', 0, 60, 60, 1.56, 1.56, 1.56, 35, 1, 1, 1.14286, 1, 1, 1, 2, 7, 138936390, 1, 2, '', @NPC_SCRIPT);

DELETE FROM `creature_template_model` WHERE `CreatureID` = @ENTRY;
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`, `VerifiedBuild`) VALUES
(@ENTRY, 0, 30076, 1, 1, 0);

DELETE FROM `creature_template_movement` WHERE `CreatureId` = @ENTRY;
INSERT INTO `creature_template_movement` (`CreatureId`, `Ground`, `Swim`, `Flight`, `Rooted`, `Chase`, `Random`, `InteractionPauseTimer`) VALUES
(@ENTRY, 1, 1, 0, 0, 0, 0, NULL);

-- --------------------------------------------------------------------------------------
-- Greeting shown on every menu page (the script sends it with SendGossipMenuFor)
-- --------------------------------------------------------------------------------------
DELETE FROM `npc_text` WHERE `ID` = @GREET_TEXT;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `BroadcastTextID0`, `lang0`, `Probability0`) VALUES
(@GREET_TEXT, 'Arcane Robotic Teleportation & Hyperspace Access System: ONLINE.', 'Arcane Robotic Teleportation & Hyperspace Access System: ONLINE.', 0, 0, 1);

-- --------------------------------------------------------------------------------------
-- Old database menus (before 2026-12-05): removed, the script builds every menu
-- --------------------------------------------------------------------------------------
DELETE FROM `gossip_menu` WHERE `MenuID` BETWEEN 900000 AND 900008;
DELETE FROM `gossip_menu` WHERE `MenuID` BETWEEN 900010 AND 900026;
DELETE FROM `gossip_menu_option` WHERE `MenuID` BETWEEN 900000 AND 900008;
DELETE FROM `gossip_menu_option` WHERE `MenuID` BETWEEN 900010 AND 900026;
DELETE FROM `smart_scripts` WHERE `entryorguid` = @ENTRY AND `source_type` = 0;
