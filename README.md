<p align="center"><img src="assets/branding/icon.png" width="96" alt=""></p>

<h1 align="center">Trinity</h1>

<p align="center"><b>English</b> · <a href="README.pt-BR.md">Português</a></p>

<p align="center"><b>Your Game Boy Advance games running natively on the Nintendo 3DS. Not an emulator.</b></p>

<p align="center"><img src="docs/images/brasil.png" width="100" alt="Pixel art flag of Brazil"><br>
<b>Made in Brazil</b> by <a href="https://github.com/glaucohd">glaucohd</a>, a mobile developer for more than 8 years</p>

<p align="center"><b>No conversion needed.</b> Copy the <code>.gba</code> file to the SD card, pick it on screen and play.</p>

| Pick by cover | List, letters and delete | While playing |
|---|---|---|
| <img src="docs/images/carrossel.gif" width="270" alt="Browsing covers and the Recent, Games and Favorites tabs"> | <img src="docs/images/lista.gif" width="270" alt="Jumping by letter and opening the delete confirmation"> | <img src="docs/images/painel.png" width="270" alt="Panel with brightness, screen size, screen off and exit"> |

> **Test version (0.6.0).** Works on an Old 3DS with Luma3DS 13.5. **Never tested on a New 3DS or a 2DS.** The engine runs
> with full access to the console: keep a NAND backup outside the SD card before using it.
>
> The app's menus are in Brazilian Portuguese only for now.

## Not an emulator

The 3DS already has the Game Boy Advance processor inside it, and a dedicated mode to run those games. It is the native
feature Nintendo used for the GBA games it released on the 3DS.

- **An emulator** imitates the Game Boy Advance in software.
- **Trinity** turns that native mode on and hands the game to it. The console's own hardware runs the game.

That is why there are no save states or fast forward: those are emulator features.

The GBA mode is started by the [open_agb_firm](https://github.com/profi200/open_agb_firm) engine, with our patches. Trinity
puts a HOME Menu app in front of it: pick a game by its cover, press A and play.

- Covers downloaded automatically over Wi-Fi.
- Recent, Games and Favorites tabs, with letter shortcuts.
- In-game panel: brightness, battery, clock and screen size.

| | Trinity | open_agb_firm | Game as `.cia` | GBA emulators |
|---|---|---|---|---|
| How it runs | **Native, on hardware** | Native, on hardware | Native, on hardware | Emulator |
| Games must be converted | **No** | No | Yes, one by one | No |
| How it opens | HOME Menu | Holding START at power on | One icon per game | Varies |
| Leaving a game | Restarts the console | Powers the console off | Back to HOME | Varies |
| Save states and fast forward | No | No | No | Usually |
| Game Boy and Game Boy Color | No | No | No | Some |

## Install

You need a 3DS with custom firmware ([Luma3DS](https://github.com/LumaTeam/Luma3DS)) and FBI.

1. Download the latest `.cia` from the [Releases](https://github.com/glaucohd/trinity/releases) page.
2. Turn the console on holding SELECT and enable **Enable loading external FIRMs and modules** in Luma.
3. Copy the `.cia` to the `CIAS` folder on the SD card.
4. Copy your `.gba` games to `roms/gba`. Subfolders work.
5. In FBI, open **SD → CIAS**, choose Trinity, then **Install CIA**.

To update, install the new version over the old one: favorites, covers and saves are kept. To remove it, see
[Install and remove](docs/sd-installation.md) (in Portuguese).

## Use

| In the menu | |
|---|---|
| D-Pad | Choose a game |
| Touch the letters | Jump to that letter |
| A | Play |
| X | Delete the game and its save, after confirming |
| Y | Favorite |
| L and R | Switch tabs |
| SELECT | Information and cover downloads |

| In a game | |
|---|---|
| Tap HOME | Turn the panel on or off |
| Hold HOME | Write the save to the SD card and restart into the HOME Menu |
| X + up or down | Change the brightness |

**Save inside the game and leave with HOME.** If the battery dies before you leave, that save is lost.

Covers come from [libretro-thumbnails](https://github.com/libretro-thumbnails/Nintendo_-_Game_Boy_Advance) on GitHub. To turn
the download off, press SELECT and then Y. To use your own, see
[how to add covers](tools/covers/COMO-COLOCAR-CAPAS.txt) (in Portuguese).

## If something goes wrong

- **Black screen for more than a minute:** hold POWER until it turns off, turn it on normally and open Trinity without
  starting a game.
- **To report a problem:** send the `trinity/log.txt` file from the SD card, the console model and the Luma version. The log
  shows the names of the games you opened.

## Build

Needs Docker. The `.cia` has only been built on an Apple silicon Mac.

```sh
sh gba/build.sh   # the engine, into gba/build/
make docker       # build/Trinity.3dsx
make cia          # build/Trinity.cia
make test         # tests on the computer
```

More (in Portuguese): [architecture](docs/architecture.md) · [engine](gba/README.md) · [tests](docs/testing.md) ·
[risks](docs/risks.md) · [next steps](docs/backlog.md)

## Credits

The heart of Trinity is **[open_agb_firm](https://github.com/profi200/open_agb_firm)**, by **profi200**, **derrek**, **d0k3**
and contributors. It is what makes the games run directly on the 3DS hardware. We also use the work of
[Igor-Domin's fork](https://github.com/Igor-Domin/open_agb_firm), which showed how to open the engine from the 3DS menu and
return with HOME. Thank you!

Please report Trinity problems here, not to them. The other licenses are in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

This project was developed with the help of AI.

## License

[GPL-3.0](LICENSE). No games, BIOS, firmware or keys included. Independent project, not affiliated with Nintendo; Game Boy
Advance and Nintendo 3DS are its trademarks.
