-- mod-pocket-portal, Tofu Worldview fork: what A.R.T.H.A.S and the Pocket Portal say to characters on the Wayfarer and Exiled challenges.
-- IDs:      npc_text 900246 (Wayfarer), 900247 (Exiled), 900248 (both) (registry/ids.tsv of the internal repo)
-- Check:    SELECT ID, LEFT(text0_0, 40) FROM acore_world.npc_text WHERE ID BETWEEN 900246 AND 900248; -- expected 3 rows
-- Re-runnable: yes

DELETE FROM `npc_text` WHERE `ID` BETWEEN 900246 AND 900248;
INSERT INTO `npc_text` (`ID`, `text0_0`, `text0_1`, `BroadcastTextID0`, `lang0`, `Probability0`, `VerifiedBuild`) VALUES
(900246, 'Arcane Robotic Teleportation & Hyperspace Access System: LIMITED. Traveler $n is registered as a Wayfarer.$B$BA Wayfarer''s road is walked, not skipped, so I have sealed every destination but one. Even a wanderer may visit home.', '', 0, 0, 1, 0),
(900247, 'Arcane Robotic Teleportation & Hyperspace Access System: ONLINE. Notice for $n: the Guild Hub has struck you from its guest list. All other destinations remain available.', '', 0, 0, 1, 0),
(900248, 'Arcane Robotic Teleportation & Hyperspace Access System: NO DESTINATIONS FOUND. The Wayfarer''s oath seals the world, and your exile seals the Guild Hub.$B$BRecommended alternative: feet.', '', 0, 0, 1, 0);
