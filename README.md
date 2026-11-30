# House of the Dead: Overkill VR

A VR mod for *House of the Dead: Overkill*: play the whole game in a PC VR headset, look around
in full 3D, and shoot zombies with a gun that fires wherever you point it.

![A headset view in the Naked Terror level: the player shoots a zombie in a dressing room with the
AMS Magnum, the muzzle flashes and the gun kicks, a second shot drops the zombie, and the rail
camera starts to move on](media/shooting.gif)

> **Early release.** It plays from start to finish, but expect rough edges. Feedback is very
> welcome in [Issues](https://github.com/idio-sync/hotd-overkill-vr/issues).

## Features

- **Full stereo 3D with head tracking.** The game still carries you along its rail; look and lean
  around wherever it takes you.
- **Your controller is the gun.** Shots go exactly where the barrel points, so you can shoot from
  the hip, around corners or with your arm out to the side.
- **The game's own guns in your hand**, for every weapon, with working parts: slides snap back,
  hammers fall, the revolver's cylinder turns, the pump racks and the minigun spins.
- **Muzzle flash, recoil and per-weapon haptics** on every shot.
- **Comfort options** for the fast rail camera: vignette, smoothed turns and a level horizon.
- **Menus and cutscenes on a big virtual screen**: point and pull the trigger to select.
- Story mode and the mini-games.

![Both eyes side by side, as the headset shows them](media/stereo-pair.jpg)

## Requirements

- ***The Typing of the Dead: Overkill* on Steam (Windows).** House of the Dead: Overkill is one of
  its modes. The mod supports the current Steam version only.
- **SteamVR** and a PC VR headset with two motion controllers. It has been played on a Steam
  Frame, Pico 4 and Quest 3. Quest and Pico players: connect through Link, Air Link, Steam Link or
  Virtual Desktop, and start SteamVR before the game.

## Installation

1. Download the latest `hotd-overkill-vr-<version>.zip` from
   [Releases](https://github.com/idio-sync/hotd-overkill-vr/releases).
2. In Steam, right-click *The Typing of the Dead: Overkill* → **Manage** → **Browse local files**.
3. Extract the zip into that folder, so `XINPUT1_3.dll` sits next to `HOTD_NG.exe`.

To update, extract the new zip over the old files; your settings are kept.

> If the folder already has an `XINPUT1_3.dll` from another mod, don't overwrite it: the two can't
> be used together.

## Playing

1. Turn on your controllers and start **SteamVR**.
2. Start the game from Steam.
3. Choose **The House of the Dead: Overkill** on the main menu (the typing modes don't work in VR).

To play without VR for one session, hold **Shift** while the game starts.

![The loadout screen on the big virtual screen, with the gun pointing at START](media/loadout.jpg)

### Controls

The gun is in your right hand by default (`hand=left` in the settings for left-handed play).

| Button | Action |
|---|---|
| Trigger | Fire (hold for automatic weapons) / select in menus |
| A or X | Reload |
| B or Y | Switch weapon |
| Grip | Throw a grenade |
| B/Y or A/X on the other hand | Pause / skip cutscenes |
| Hold the gun hand's stick for 1 s | Recentre the view |

<p>
<img src="media/magnum.jpg" width="49%" alt="The AMS Magnum in the player's hand, with zombies behind it">
<img src="media/smg.jpg" width="49%" alt="The SMG held up close">
</p>

## Settings

Settings live in `hovr\hovr.ini` in the game folder, created on first start with a comment on
each line. Edit, save and restart the game; delete the file to get the defaults back.

| Setting | Default | What it does |
|---|---|---|
| `eye_scale` | `1.0` | Render resolution. Lower it (e.g. `0.8`) if the game stutters |
| `hand` | `right` | Gun hand: `right` or `left` |
| `hand_pitch` | `0` | Raise (+) or lower (−) the aim in degrees if shots land below or above the barrel |
| `gun_grip` | `0,-0.03,0.05` | Where the gun sits in your hand, in metres (right, up, back) |
| `haptics` | `1.0` | Vibration strength (`0` = off) |
| `recoil` | `1.0` | How hard the gun kicks (`0` = off; your aim never moves) |
| `muzzle_flash` | `1` | `0` = no muzzle flash |
| `marker` | `0` | `1` = a red dot where your shots will land |
| `comfort_vignette` | `0.6` | Darken the edges of the view during fast rail moves (`0` = off) |
| `comfort_smooth_ms` | `150` | Ease into the rail's turns (`0` = off) |
| `comfort_level` | `1` | Level horizon: `0` = as the game, `1` = no roll, `2` = no tilt at all |
| `camera_shake` | `0` | `1` = keep the game's camera shake when you're hit |
| `mode` | `openvr` | `off` = always play without VR |

All settings: [docs/SETTINGS.md](docs/SETTINGS.md).

## Troubleshooting

- **The game doesn't go into VR.** Make sure SteamVR is running before you start the game. If
  `hovr\hovr.log` says "not the supported build", another patch changed `HOTD_NG.exe`: in Steam,
  use **Properties → Installed Files → Verify integrity of game files** and try again.
- **Split or side-by-side picture.** On your monitor that's normal: it mirrors both eyes. In the
  headset it isn't; please report it with your log.
- **Stutter or reprojection.** Set `eye_scale=0.8`, or run the headset at 90 Hz or lower.
- **Shots land above or below the barrel.** Adjust `hand_pitch`.
- **Controllers stop working when the game window isn't in front.** Set `keep_active=1`.
- **Menu text is hard to read.** Make the screen bigger with `screen_width` or bring it closer with
  `screen_distance`.
- **Something else.** Hold **Shift** at start to play without VR, and please open an
  [issue](https://github.com/idio-sync/hotd-overkill-vr/issues) with `hovr\hovr.log` attached
  (and `hovr\crash.dmp` after a crash; it may contain your Windows user name in file paths).
  Mention your headset, graphics card and the game's resolution setting.

### Known issues

- Single player only; no co-op.
- Looking more than about 35° away from the rail's direction can show missing scenery: the game
  only draws what it expects the camera to see.
- The pause and death screens appear where the rail faces, not where you look.

## Uninstall

Delete `XINPUT1_3.dll`, `openvr_api.dll` and the `hovr` folder from the game folder. Nothing else
is changed, and your save is never touched.

## Credits and licence

- MIT licence (see [LICENSE](LICENSE)). Includes Valve's OpenVR SDK (BSD 3-clause) and miniz
  (MIT); see `LICENSES.txt`.
- Not affiliated with or endorsed by SEGA or Valve. No game files are included; you need your own
  copy of the game.

[Changelog](CHANGELOG.md) · [How it works and building it](docs/DEVELOPMENT.md)
