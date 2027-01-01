<div align="center">
  <h1 align="center">Peng Boy</h1>
  <p>A story mode trainer for <strong>Grand Theft Auto VI</strong> on Windows.</p>
  <p><strong><a href="https://github.com/RisPNG/pengboy-vi/releases/latest">Download for Windows x64</a></strong> &nbsp; / &nbsp; <a href="#install">Install</a> &nbsp; / &nbsp; <a href="#controls">Controls</a> &nbsp; / &nbsp; <a href="docs/README.md">Full guide</a></p>
</div>

<img align="right" width="42%" src="dev/menu.png" alt="Peng Boy's story mode menu with Appearance selected, rendered in the simulator">

### Keep the haircut. Let the story change the outfit.

Save a complete appearance in any of 12 slots per character. Restore the whole outfit down to the hat and glasses, keep today’s clothes, or load a single feature. Give Jason his old beard back without changing his haircut. Search **Body > Character presets** for Cal Hampton to try his build on either lead and keep your outfit and Player size. Turn on a lock to keep what you see. If you change that feature in Peng Boy or load it from a slot, the lock follows your choice.

Open **Wardrobe & map > Found accessories** to try a hat or glasses without using a Found slot. Press **Ctrl+F** to search by name, then save the outfit with your look.

### Get back to a favourite spot

Save a location, give it a name, and bind a key to it. If you are driving, the car goes with you. **Return to previous location** takes you back after a jump.

### Decide who gets the effects

Give both leads infinite stamina and spare ammo. Your guns still need reloading, and the throwables you carry refill. Turn on **Stay fed and rested** to take care of meals and sleep for the characters you select.

In **Player > Skills**, choose Jason or Lucia. Set Strength, Cardio, or Focus individually, or select **Max all skills** for that character. Turn on **Player > Prevent skill decay** to keep the workout windows open while you train.

Try **Player > First person** on foot. Press **Tab** on the option to give it a shortcut. Switch it off to return to the normal view.

Set **Player > Parachute** to **Soft never** to carry one during missions and leave it behind in free roam. **Always** keeps one in stock. You decide whether to show it in the game's Items menu.

Choose **Normal** and **3x** under **Fun bullets** for three rounds per shot without an added effect. With **Vehicle cannon**, the next shot could send a car, a boat, or a plane toward your crosshair.

<br clear="right">

## Install

You need the **Xbox Series 1.0.2.1** build running on **Windows x64** with [ViceHook 0.36.0](https://github.com/0x000NULL/vicehook/releases/tag/v0.36.0). The game, runtime, and loader are separate.

The same plugin runs on Tequila, Anachronic, and VODKA. For face transfer, use [Tequila 1.0.0 with its renderer patch](docs/README.md#tequila), [patched Anachronic 1.0.2 or 1.0.3](docs/README.md#anachronic), or VODKA 0.9.0 or 0.9.1. The patches for Tequila 1.0.0 and Anachronic 1.0.3 also let you toggle **Remove vignette** while playing. The installer leaves your renderer in place.

1. Make a separate manual save and close the game.
2. Download the **PengBoy-...-win64.zip** asset from the [latest release](https://github.com/RisPNG/pengboy-vi/releases/latest) and extract it to a temporary folder.
3. Open PowerShell in that folder. Replace the example path below with the folder that contains `mods\ViceHook.dll`. The first command previews the installation. The second installs it.

```powershell
.\Install-Trainer.ps1 -GameDirectory 'D:\Games\Victory\Build' -WhatIf
.\Install-Trainer.ps1 -GameDirectory 'D:\Games\Victory\Build'
```

Start the game as usual, load story mode, and tap <kbd>F2</kbd>. If the menu is off screen, hold <kbd>F2</kbd> to bring it back to the top left.

**Prefer to install manually?** Copy `mods\PengBoy.asi` and the entire `mods\PengBoy` folder into your runtime's `mods` folder. Keep the icons, prompts, and licenses together. On Tequila, also copy the [key profile](docs/README.md#tequila) for F2, F3, and F4.

## Controls

| Key | What it does |
| --- | --- |
| <kbd>F2</kbd> | Open or close the menu. Drag the illustrated banner to move it. |
| <kbd>F3</kbd> | Unlock a nearby vehicle, flip it upright, or clear its security. A stolen flag alone stays off the HUD. |
| <kbd>F4</kbd> | Release the wanted lock and clear pursuits, witness reports, and police recognition for both loaded characters. |
| <kbd>Ctrl</kbd> + <kbd>F</kbd> | Search the current page. Try `Messy Ponytail` in **Choose hairstyle**. |
| <kbd>Tab</kbd> or middle click | Assign or remove a key for the selected action. Review bindings in **Shortcuts**. |
| Arrow keys, <kbd>Enter</kbd>, and <kbd>Esc</kbd> | Move, adjust, select, and go back. The mouse works throughout the menu. |

The game keeps running while the menu is open. The keyboard and mouse control Peng Boy, and your controller stays with the game. Close the menu to use F3, F4, and your own shortcuts. Look halfway down the left edge of the screen for vehicle and police actions.

## What carries over?

**Peng Boy** stores your locks, looks, shortcuts, and saved locations in `mods\PengBoy\profile.ini`. The same profile applies across saves and restarts. **Settings > Reset all effects** releases the locks and keeps your saved looks and shortcuts.

In **Money**, set a [target amount](docs/README.md#money) for each character's **Wallet** or for shared **BuckMe** checking. **Set balance** applies it once. **Restore on load** applies it when you load a save and lets you spend normally. **Hold exact balance** returns the balance to your target after purchases and earnings. A lower target takes money out.

**The game** can save changes to skills, workout windows, sleep, nutrition, money, inventory, wardrobe ownership, vehicle mod unlocks, and map discovery. Resetting the trainer cannot undo those changes. Keep your earlier save, especially before removing items or unlocking the wardrobe.

To update, run the installer again with the game closed. It keeps your profile and backs up replaced files. To disable Peng Boy, rename `mods\PengBoy.asi` to `PengBoy.asi.disabled` while the game is closed.

See the [full guide](docs/README.md) for [appearance locks](docs/README.md#appearance), [mission settings](docs/README.md#wanted-level-and-missions), [troubleshooting](docs/README.md#troubleshooting), and [building from source](docs/README.md#build-and-test).

## Credits and license

Thanks to [ViceHook](https://github.com/0x000NULL/vicehook), [worldsmith by worldsmithh](https://git.gtahub.st/WorldSmith/WorldSmithTrainerVI), KLVS and Z-ROX, and the other [contributors and projects](licenses/SOURCES.md).

Peng Boy is an unofficial trainer. The Grand Theft Auto VI logos, Coquette illustration, HUD artwork, and map icons belong to Rockstar Games. The keyboard and mouse prompts come from [Xelu's set](https://thoseawesomeguys.com/prompts/).

The complete trainer is licensed under [GPLv3](LICENSE). RisPNG's original contributions are also available under [0BSD](licenses/0BSD.txt). The [third-party notices](THIRD-PARTY-NOTICES) explain which material keeps its own license.
