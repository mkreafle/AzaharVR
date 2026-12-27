# What Azahar Lightgun adds to Azahar for Frame

Azahar Lightgun is an unofficial fork of [Azahar for Frame](https://github.com/simplysanatori/AzaharVR) by simplysanatori, based on its 1.6.0 RC 3. Everything in that version is still here. This page lists what is new or changed in Azahar Lightgun, up to version 1.1.0.

## At a glance

| | Azahar for Frame | Azahar Lightgun |
|---|---|---|
| 3DS, DS, GBA and GB/GBC games in VR | Yes | Yes |
| Point to aim in Kid Icarus: Uprising (Direct Aim) | Yes | Yes |
| NES and SNES games | No | Yes |
| Genesis, Sega CD, 32X and arcade games | No | Yes, with a core you download |
| VR controllers as console light guns | No | Yes |
| Shot styles and scenery for light gun games | No | Yes |

## New consoles

| Console | Runs on | You add |
|---|---|---|
| NES | Mesen2, built in | Nothing |
| SNES | Mesen2, built in | Nothing |
| Genesis | Genesis Plus GX | The core |
| Sega CD | Genesis Plus GX | The core and a BIOS file |
| 32X, Sega CD 32X | PicoDrive with our light gun patch | The core, and a BIOS file for Sega CD 32X |
| Arcade | MAME 2003-Plus | The core |

They were added for their light gun games. Other games for these consoles can be played with the buttons, but few have been tried. If a core or BIOS file is missing, the app says which file it needs and where to put it.

## Your controllers are the guns

- Either controller can be the gun: point at the screen and pull the trigger.
- A red laser line and dot show where you aim. **Laser Line** turns them off. They start off in games that draw their own sight.
- The controller gives a recoil pulse with each shot.
- Shoot off the screen to reload in games that ask for it. The other controller can do that while the first one keeps aiming.
- It stands in for the NES Zapper, the SNES Super Scope, the Sega light guns and arcade guns.

[Light gun games](LIGHT_GUN_GAMES.md) lists the games and how far each one has been tested.

## Shot styles

**Shot Style** changes how your shots look, from the gun to where they hit. It is off until you choose one:

Tracer, Ray Gun, 8-Bit, Comic Dots, Synthwave, Color Split, Speed Lines, Lightning, Dragon's Breath, Plasma, Hard Light, Paintball, Confetti and Music Notes.

[Shot styles](SHOT_STYLES.md) shows each one in motion.

With **Chimes** on, each Music Notes shot plays the next note of Ode to Joy.

## Play spaces

Light gun games can have a scene around the screen: a 3D place you stand in, or flat 8-bit scenery beside the screen. **Play Space** starts with a scene that suits the game, and you can pick any scene, or none, for each game. **3D Play Space** switches between 3D and flat, and **Ground Fog** clears the fog. [Play spaces](PLAY_SPACES.md) has pictures of each.

| Scene | Games that start with it |
|---|---|
| Meadow | Duck Hunt, Clay Pigeon, Baby Boomer, Yoshi's Safari |
| Old West town | Wild Gunman, Mad Dog McCree I and II, Lethal Enforcers II, Tin Star, The Lone Ranger, Crossbow, Cheyenne, Showdown |
| Future war | T2, Battle Clash, Metal Combat, Bazooka Blitzkrieg, Body Count, Steel Gunner, Night Stocker |
| Deep space | X Zone, To the Earth, Space Gun |
| City street | Hogan's Alley, Lethal Enforcers, Crime Patrol, Gumshoe, Snatcher, Police Trainer, Lucky & Wild and others |
| Zombie island | Corpse Killer, Zombie Raid, Beast Busters, Chiller, Crypt Killer and others |
| Fairground | Point Blank, CarnEvil, Bang!, Zero Point, Shooting Range, Super Scope 6 and others |
| Jungle outpost | Operation Wolf, Operation Thunderbolt, Mechanized Attack, Jurassic Park, Maximum Force and others |
| Secret hangar | Area 51, Alien3: The Gun |
| Rock concert | Revolution X |
| Theater lobby | Time Crisis, and any light gun game the app does not know |

These settings are behind **Light Gun** on the VR menu's **Main** tab, and in the VR settings of the app's window. They can be set for all games or for one.

## Discord status

While Discord runs on the same device, your status can show the game, its console, whether you are in VR and the time played. This works for every game, not only light gun games. On the Steam Frame, the Discord app Equibop works in its place.

It is off at first, and nothing is sent to Discord until you turn it on. Open the app's settings, **Network**, and check **Show the game you play in your Discord status**.

## Full view for streaming (PC)

**Full View in PC Window** shows the game, the play space, the laser and your shots in the app's window on a PC, with a steadied camera, so OBS or Discord can capture it. It is off at first. Turn it on in **Emulation > Configure > Graphics**, in the **VR** group. It works for every console but the 3DS.

## Menus that fit the console

- In a light gun game the controls help says what the trigger does, and names the Super Scope's buttons on the SNES.
- Settings and controls for a second screen, a touch screen or the 3DS's Immersive Mode are left out for consoles without them.

## Games list

- One **System** menu, with a count for each console, replaces the row of filter buttons.
- A **Light Gun** switch shows only your light gun games.
- Arcade light gun games find their covers by title.

## Fixes

- DS, GBA and GB/GBC games have sound again when the game before them was closed while paused.

## The app itself

- It has its own name, artwork, Steam library entry, saves and settings, so both apps can be installed.
- It looks for updates on [this fork](https://github.com/mkreafle/AzaharVR/releases).
- **Report a Problem** saves a report on your device and sends nothing. Please report problems with this app [here](https://github.com/mkreafle/AzaharVR/issues), not to Azahar for Frame's developer.
