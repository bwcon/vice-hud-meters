# How the plugin reads and writes the scores

Game build 1.0.2.1. The names of the functions come from [vi-natives](https://github.com/ragetools/vi-natives). On 2026-12-13, the reads, both "set value" functions and Undo worked in the running game.

## Criminal profile

| Function | Id | Use |
|---|---|---|
| get value | `0xDBC5FD94E329B1B7` | (character id) gives a float |
| get level | `0x6FD083FFCF8D1155` | 2, 4, 5 or 7; 6 means "no record" |
| get condition | `0x8E7E5529D775CC9F` | 0 none, 1 and 2 warnings, 3 Irredeemable |
| set value | `0x4FA3A918D3A62600` | (character id, float) |

- The character ids are `0x257E5BAC` (jason) and `0x2FE5AF54` (lucia).
- "set value" finds the record and stores the float. It does nothing else and has no limits, so the plugin keeps the score from -100 to 10 itself.
- The scripts call it with -85, -55, -25 and 0 for the four levels. The menu jumps to the same scores.
- karma-control sends its changes through the event function of the game, with a patch in memory, so that the icon of the game appears. This plugin does not patch the game, so a change from the menu can come without the icon of the game.

## Relationship

| Function | Id | Use |
|---|---|---|
| get value | `0x90E741FD01D39097` | a float from 0 to 100 |
| get state | `0x079CC8ACD422F8FD` | the level, 0 to 3 |
| get setting | `0x3BD829C2732F126A` | level starts: `0x8D39A637` (21), `0x7B63028A` (61), `0xF1ACEF1C` (86) |
| locked (two tests) | `0x7FDE211BF54D8DD8`, `0xD91F18C8268DCF73` | the story can lock it |
| set value | `0xE511D254B392363D` | (int score, reason) |
| set state | `0x3F29BC097139E9E0` | (int level) |

- The scripts always set the value and then the state of the same level, and use reason 0 or a named reason. The plugin does the same with reason 0. The game then takes its usual reason.
- "set value" does nothing when the relationship is locked. It keeps the score inside a lower and an upper limit, which the story can set, and under 100. The plugin reads the value back after the write and sets the state for the value that it got. It never changes the limits or the lock.
- The scripts compare the value with the settings as "equal or more". So Crazy in Love starts at 61 exactly.

## The menu for a person

| Function | Id | Use |
|---|---|---|
| player index | `0x26A8372BB81C7A4F` | the number for the two functions below |
| interactive focus | `0xF8F71B7DE5AE4019` | (player) true while the player holds the focus on a person |
| has a target | `0xF06CA07CB9FA3991` | (player) true while the player has a target |

- The plugin asks ten times per second, and only with the position at the bottom right. If one of the two is true, the meters slide up. `HudMeters.log` tells which one answered first.
- These two work in the game (tested on 2026-12-13). They do not answer for the menu of the partner, which D-pad right opens. For that menu, the plugin looks at the button on the controller.

## Reading safely

- The profile functions read through the player manager without a test for null, and ViceHook stops a function for good after three faults. So the plugin first makes sure that a player ped is there and that the current player id is Jason or Lucia.
- A new id of the script thread means that a save was loaded. The scores count only after two equal readings, one second apart.

## The level icons

- The icons are vector movies in `hud.gfx`: the symbols `TemperamentComp` (faces) and `RelationshipComp` (hearts). `tools/get_icons.py` draws the still frame of each one.
- The level of the profile gives the face: 2 is blue-grey, 4 is purple, 5 is orange, 7 is yellow. There are three more faces for the two warnings and Irredeemable.
- The hearts go from the broken heart (level 0) to the burning heart (level 3).
