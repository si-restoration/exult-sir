# Cheat window NPC names

The themed cheat window (NPCs section, and the game doctor's NPC browser) lists each NPC under its own stored name (from `npc.dat`, or the initial `INITGAME.DAT`), the same name the Classic cheat screen shows. A nameless NPC shows its shape name.

A free NPC slot, one the game itself marks unused, gets " (unused)" after the name. Serpent Isle's original data has such placeholder NPCs from Origin's development: NPC 254 is shape 747 (an iron automaton) stored as "Lasher", and 233 to 255 are all free slots. "Lasher" is not a Black Gate name lookup; it is in Serpent Isle's own `INITGAME.DAT`.

The tag comes from the unused flag in the game data, so no NPC numbers are in the code. NPCs that are only temporarily off the map are not tagged. The Classic cheat screen is unchanged (it already prints its own unused marker). The string id is `0x1200` in `exultmsg.txt`.

Test: `tools/mui/tests/cheat-npc-names.mui` (every NPC listed under its stored name, free slots tagged, 254 is "Lasher (unused)").
