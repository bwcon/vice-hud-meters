![HUD Meters: relationship and criminal levels](docs/media/banner.jpg)

# HUD Meters

[![Latest release](https://img.shields.io/github/v/release/bwcon/vice-hud-meters?color=ff3c96)](https://github.com/bwcon/vice-hud-meters/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/bwcon/vice-hud-meters/total?color=aa5dd4)](https://github.com/bwcon/vice-hud-meters/releases)
[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-30363d)](LICENSE)

**See and control your relationship and your criminal profile in Vice City.** The game hides these two scores. HUD Meters shows them live on your screen, and a small menu raises, lowers and locks them.

**[⬇ Download](https://github.com/bwcon/vice-hud-meters/releases/latest)** · **[▶ Watch the trailer (41 seconds)](https://bwcon.github.io/vice-hud-meters/)** · press **F12** (or **RB + left stick click**) in the game

🌴 **[Check out my other mods here](https://bwcon.github.io/vcmods/)**

![The relationship meter appears and goes up by 1](docs/media/demo.gif)

## Install in 1 minute

You need [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest) 0.9.0 or later. If you already use ViceMenu, you have it. The new menu needs ViceHook 0.11, and 0.15 for its own font. With an older one, you get the plain menu.

1. **Close the game.**
2. **Download** the zip and open it.
3. **Copy** `HudMeters.asi`, `HudMeters.manifest.ini` and the folder `HudMeters` into your `mods` folder. It is the folder `mods` of your game runner, the one that has `ViceHook.dll`:

   ```
   mods
   ├── ViceHook.dll        (you have this already)
   ├── HudMeters.asi       <- copy this
   ├── HudMeters.manifest.ini  <- this
   └── HudMeters           <- and this folder
   ```
4. **Start the game.** The message "HUD Meters on" at the top right tells you that it works. Load your story and press **F12**.

No ViceHook, but you have VISE? See [Install with VISE](#install-with-vise).

## See your scores

![How to read a meter](docs/media/how-to-read.png)

The meter appears when a score changes, flashes green or red, and goes away after 6 seconds. You can also keep it on the screen, or turn it off.

| A score goes up | A score goes down |
|---|---|
| ![The relationship goes up by 1](docs/media/score-up.jpg) | ![The criminal profile goes down to Hardened](docs/media/score-down.jpg) |

At the bottom right, the meters slide up when a game menu needs the room, and then they go back down.

![The meter slides up for the button hints of the game](docs/media/slide.gif)

### The levels

![All levels of the criminal profile and the relationship](docs/media/levels.png)

Each time you reach a new level, the icon, the color and the font of its name change. Jason and Lucia each have their own criminal profile. Below Psychopathic, the game gives two warnings, and then the profile is Irredeemable. The face on the meter cracks to show this.

## Control your scores

![The menu of HUD Meters in the game](docs/media/menu.jpg)

The menu has four pages: **Criminal**, **Relationship**, **Options** and **About**. While it is open, the meters are inside it.

| Relationship | Options |
|---|---|
| ![The page Relationship with the four levels](docs/media/menu-relationship.jpg) | ![The page Options with a sample meter that shows the look](docs/media/menu-options.jpg) |

| In the menu | What it does |
|---|---|
| **Criminal profile**, **Relationship** | Left and Right change the score by 1 point. Hold the key to go fast. |
| **Jump to level** | Goes to another level, for example from Violent to Professional. |
| **Lock** | Holds the score, so that the game does not change it. Set it to Off to unlock. |
| **Undo** | Brings back the scores from the moment you loaded your save. |
| **Profile meter**, **Relationship meter** | On, Off or Dynamic (only when the score changes). |
| **Position**, **Size**, **Flash on a change** | Make the meters look the way you like. |
| **Ruler** | The notches on the bars, one for each point: on or off. |
| **Transparency** | How much of the game you see through the meters, from 0% to 70%. |
| **Arrows** | The arrows next to a change: white, or green for up and red for down. |

| | Keyboard | Controller |
|---|---|---|
| Open or close the menu | F12 | RB + left stick click |
| Go to another page | Q, E | LB, RB |
| Select a line | Up, Down | D-pad up, down |
| Change it | Left, Right | D-pad left, right |
| Undo, or turn a switch | Enter | A |
| Close | Esc, Backspace | B |

If you have VISE Menu 0.5.0 or later, the same controls are also there: **F4**, then *Extensions & Custom Menus*, then *HUD Meters*.

> [!IMPORTANT]
> A changed score is part of your game. **Your next save keeps it, also an autosave.** Before the first change, the mod copies your saves to `mods\HudMeters\backups`. If you only want the meters, do not use the menu: then the mod only reads.

> [!IMPORTANT]
> **Save by hand each time that you start the game, before you change a score or use a lock.** That save shows the mod which saves folder your game uses. Without it, the mod changes nothing and tells you so. An autosave also counts. Saves of other runners on your PC stay out of the backup.

## Questions

**Does it work with my version?** The mod is for game build 1.0.2.1, in a game runner (the program that runs Vice City on your PC) that loads ViceHook. If it does not work with yours, please tell me in the [issues](https://github.com/bwcon/vice-hud-meters/issues).

**F12 does something else on my PC.** F12 is also the key for screenshots in Steam. Open `mods\HudMeters\HudMeters.ini`, change `key=F12` to another key, for example `key=F9`, and start the game again.

**The relationship does not change.** The story can lock it, or keep it above or below a limit for some time. The mod shows this and leaves it as it is.

**The mod says "Save the game by hand".** Save in a new slot and try again. If the message comes back, the mod cannot find your saves folder. The folder ends with `data\7952987A\saves`. Write its path in `mods\HudMeters\HudMeters.ini`, for example `saves=D:\My runner\data\7952987A\saves`. Then try again. The folder must have a save from this game session here too.

**The mod says "More than one saves folder is in use".** Write the path of your folder after `saves=`, as in the answer above.

**How do I put a backup back?** Close the game and make a copy of your saves folder. Then delete what is in your saves folder. Open `mods\HudMeters\backups`, then the date that you want, then `saves`, and copy everything from there into your saves folder. From version 1.0.4, the file `from.txt` next to it has the path of your saves folder.

**Something is wrong.** Please open an [issue](https://github.com/bwcon/vice-hud-meters/issues) and add the file `mods\HudMeters\HudMeters.log`.

**How do I remove it?** Delete `HudMeters.asi` and the folder `HudMeters`. Your save backups are in that folder.

## Install with VISE

Use this way only if you do not have ViceHook. Put the mod in one loader, not in both.

<details>
<summary>Show the steps</summary>

1. Close the game.
2. Make sure that `ViceHook.dll` from the [VISE](https://github.com/letilav0/VISE) 0.5.0 download is in the folder of your runner, next to `vise_core.dll`.
3. Make sure that `vise.ini` has the line `enable_overlay = true`.
4. Copy `HudMeters.asi` into the folder `plugins` of your runner.
5. Start the game. The message "HUD Meters on" tells you that it works.

Some things are different in VISE:

- The folder `HudMeters` with the settings and the backups is next to `vise_core.dll`, not in `mods`.
- The marker is a white line, because VISE cannot draw the icons yet.
- The menu is the plain one: one page with all lines.
- VISE does not stop the game from reading your keys while the menu is open. So the arrow keys and the D-pad can also do something in the game.

</details>

## More

<details>
<summary>All settings</summary>

The file is `mods\HudMeters\HudMeters.ini`. The mod makes it at the first start. The menu writes all settings except `seconds`, `key`, `pad`, `backup` and `saves`. For these five, change the file. Then start the game again, but not for `saves`: the mod reads it when it needs it.

| Setting | Values | Default |
|---|---|---|
| `profile`, `relationship` | `on`, `off`, `dynamic` | `dynamic` |
| `characters` | `current`, `both` | `current` |
| `position` | `top left`, `top center`, `top right`, `bottom left`, `bottom right` | `bottom right` |
| `size` | `small`, `medium`, `large`, `huge` | `medium` |
| `flash` | `on`, `off` | `on` |
| `lock jason`, `lock lucia`, `lock relationship` | `on`, `off` | `off` |
| `seconds` | 2 to 30: how long a dynamic meter stays | `6` |
| `key` | F1 to F24, a letter, a number, `home`, `end`, a key code such as `0x7B`, or `none` | `F12` |
| `pad` | two or more of A B X Y LB RB LS RS VIEW MENU UP DOWN LEFT RIGHT with +, or `none` | `RB+LS` |
| `backup` | `1`, `0` | `1` |
| `saves` | your saves folder, only if the mod cannot find it | empty |

</details>

<details>
<summary>How the locks work</summary>

- While a lock is on, the mod puts the score back within one second after the game changes it.
- You can still change a locked score in the menu. The lock then holds the new score.
- A lock stays on when you start the game again or load another save. It then holds the score of that save.
- The lock of the story comes first. If the story sets a limit, your lock holds the score at that limit.
- A lock does not stop the warnings for a Psychopathic profile.
- Some missions change these scores on purpose. If a mission does something strange, turn the locks off and try it again.

</details>

<details>
<summary>Known limits</summary>

- At the bottom right, the meters slide up while the game shows its menu for a person (Greet, Talk, Hold hands), and while you hold D-pad right for the menu of your partner (Meet Up, Check In, Split Up). With a keyboard, they do not move for the menu of your partner. The button hints for a thing that you carry, such as a drink, can still be behind a meter. Choose another position if this is a problem.
- A change shows up to one second late, because the mod reads once per second.
- At 100, a good choice cannot raise the relationship, so a dynamic meter does not appear.
- The size `small` has a notch for each fifth point only, if the window has fewer than about 1330 lines.
- Some trainers, for example Kerosene and VISE Menu, can also change or lock these scores. Use the lock of one mod only.
- The install with VISE, without ViceHook, passed its tests outside the game. It needs more tests in the game.

</details>

<details>
<summary>Use the icons of the game</summary>

The mod has its own icons. You can replace them with the real ones of the game. Those are pictures of the game, so they are not in this download. You make them from your own copy of the game.

You need [vicerpf](https://github.com/0x000NULL/vicerpf), Python 3.8 or later, and Microsoft Edge or Chrome. Put your own game folder in place of `GAME`, and the name of the main program in that folder in place of `THE-GAME.exe`:

```powershell
vicerpf extract "GAME\data.rpf" -p "*scaleform_platform_xbsx.rpf" -o out
vicerpf extract out\data.rpf\data\ui\scaleform\scaleform_platform_xbsx.rpf --exe "GAME\THE-GAME.exe" -p "hud.*" -o out
python tools\get_icons.py out\scaleform_platform_xbsx.rpf\hud.gfx icons
```

Copy the new folder `icons` into `mods\HudMeters`, and start the game again. To go back, delete the folder `icons`.

</details>

<details>
<summary>Build it yourself</summary>

Run `build.cmd` with the Visual Studio 2022 Build Tools. It builds the plugin, checks it, draws the pictures in `mockups`, and runs the plugin against a small fake game. Before a release, set `version` in `HudMeters.manifest.ini` to the new version. Then `package.ps1 -Version 1.2.1` makes the zip. It stops if the two versions differ. How the mod reads and writes the scores: [docs/SCORES.md](docs/SCORES.md).

</details>

## Credits and license

- [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich runs the mod.
- [karma-control](https://github.com/fartcannon420/karma-control) by fartcannon420 found the limits and the names of the criminal profile levels.
- [vi-natives](https://github.com/ragetools/vi-natives) has the names of the game functions.
- **Original menu design:** DeraFPV (Chidera Okonkwo), the creator of [LeonidaFPV](https://github.com/0x-denzel/LeonidaFPV). The menu of version 1.1.3 used that design, with other colors. From 1.2.0, the menu has its own shape. Thank you!
- The fonts of the menu are [Goldman](https://github.com/magictype/goldman) by the Goldman Project Authors, slanted for this menu, and [Chakra Petch](https://github.com/m4rc1e/Chakra-Petch) by the Chakra Petch Project Authors. The names of the levels use Black Ops One, Cinzel, Metal Mania, Mr Dafoe, Pacifico, Protest Revolution, Rubik Distressed, Rubik Glitch and Special Elite. Their authors and licenses are in [THIRD_PARTY.md](THIRD_PARTY.md).

GPL-3.0, see [LICENSE](LICENSE). Details: [THIRD_PARTY.md](THIRD_PARTY.md). Changes: [CHANGELOG.md](CHANGELOG.md). For the story mode only. The mod contains no game files, and it is not connected to the makers of the game.
