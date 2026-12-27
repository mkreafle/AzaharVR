# Azahar Lightgun 1.1.0

Four new play spaces, Time Crisis with a pedal, and a view of the whole scene for streaming on a PC.

## New play spaces

<img src="https://raw.githubusercontent.com/mkreafle/AzaharVR/feature/lightgun/docs/images/spaces/space-theater-lobby-3d.jpg" width="49%" alt="Theater Lobby"> <img src="https://raw.githubusercontent.com/mkreafle/AzaharVR/feature/lightgun/docs/images/spaces/space-secret-hangar-3d.jpg" width="49%" alt="Secret Hangar">
<img src="https://raw.githubusercontent.com/mkreafle/AzaharVR/feature/lightgun/docs/images/spaces/space-rock-concert-3d.jpg" width="49%" alt="Rock Concert"> <img src="https://raw.githubusercontent.com/mkreafle/AzaharVR/feature/lightgun/docs/images/spaces/space-jungle-outpost-3d.jpg" width="49%" alt="Jungle Outpost">

- **Theater Lobby**, **Secret Hangar**, **Rock Concert** and **Jungle Outpost**, each in 3D or flat. That makes eleven.
- Every light gun game now starts with a play space. Area 51 starts in the hangar, Revolution X at the concert and Operation Wolf in the jungle. A game the app does not know starts in the theater lobby.
- You can still pick any play space, or none, in every light gun game. If you chose one before, the game keeps it. Set **Play Space** to **Automatic** to get the game's own.

[Play spaces](https://github.com/mkreafle/AzaharVR/blob/feature/lightgun/docs/PLAY_SPACES.md) has pictures of all of them.

## Games that work now

- **Time Crisis** (arcade): the other controller's trigger is the pedal. Hold it to step out and shoot, and let go to hide and reload. It needs a MAME 2003-Plus core from November 2026 or newer, so [download the core again](https://github.com/mkreafle/AzaharVR/blob/feature/lightgun/README.md#cores-and-bios-files) if yours is older.
- **Lethal Enforcers** (SNES): it has its gun now, Konami's Justifier.
- **Operation Wolf 3** (arcade): it no longer stays on a black screen.

[Light gun games](https://github.com/mkreafle/AzaharVR/blob/feature/lightgun/docs/LIGHT_GUN_GAMES.md) lists every game that has been tried.

## Streaming and recording on a PC

- **Full View in PC Window** shows the game, the play space, the laser and your shots in the app's window, with a steadied camera. OBS or Discord can capture that window.
- It is off at first. Turn it on in **Emulation > Configure > Graphics**, in the **VR** group. It works for every console but the 3DS.

## Menus

- **Light Gun** is on the VR menu's **Main** tab in light gun games.
- The controls help and **Edit Controls** show what the buttons do in the light gun game you are playing.
- Settings that do nothing for a console are left out.
- Arcade games find their covers by title.

## Fixed

- PC: the trigger fires the gun with Meta Quest, Valve Index and Vive Focus 3 controllers. In 1.0.0 the grip did.

## Known problems

- Point Blank has no sound.
- The PC versions have had little play in a headset. Please [open an issue](https://github.com/mkreafle/AzaharVR/issues) if something is wrong.
- **Report a Problem** saves reports on your device only. Please open an issue instead.

## Updating from 1.0.0

Close the app first. Your games, saves and settings are kept.

- **Steam Frame**: [install the new version](https://github.com/mkreafle/AzaharVR/blob/feature/lightgun/README.md#install-on-the-steam-frame) the same way as the first time.
- **PC**: replace the program's files with the new ones.

No games, cores or BIOS files are included. Thanks to simplysanatori for Azahar for Frame, and to the developers of Azahar, CitraVR, Mesen2 and the libretro cores.
