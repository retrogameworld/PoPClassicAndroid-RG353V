# Prince of Persia Classic (Android) for the RG353V (PortMaster port)

**Prince of Persia Classic** (Ubisoft, 2012), the Android version, on the **Anbernic RG353V** as a **PortMaster
port**. The game's own code from your APK runs on the handheld, with the handheld's buttons, button prompts instead
of touch hints, the cut-scenes, at 60 fps.

![Prince of Persia Classic on the RG353V](images/preview.png)

**No game files are or will be included.** You need your own copy of **Prince of Persia Classic for Android**
(version 2.1): its **APK** and its **OBB** file. The game is no longer sold, so the copy has to come from a phone it
is still installed on, or a backup of it (see [Getting the game files](#getting-the-game-files)). On the first start
the port finds your files, checks them and sets them up on the handheld (about half a minute, once).

## What's new in v1.0.0 (2026-12-17)
- First release, tested on the RG353V (ArkOS 2.0, PortMaster 2026.11).

## What the port changes

| | The Android game | This port |
|---|---|---|
| Controls | touch buttons on screen (or an Xperia Play's keys) | the RG353V's buttons: **B** jump, **Y** attack, **X** parry and climb, **A** held to walk carefully; menus **A** confirm, **B** back |
| Prompts | "tap ..." hints | the tutorial and tips name the buttons; the big "press to continue" label is gone |
| Moving | the prince starts with a walk, small steps in a fight | the prince runs at once; full steps toward a guard |
| Shop | buy lives, earn lives, lives counter | removed: **REVIVE** brings the prince back for free |
| Online | Facebook, leaderboards, mail, "more games" and news icons, analytics | switched off (no buttons, no network calls); achievements stay, saved on the handheld |
| Achievements | an "Achievements unlocked" banner | the banner names the achievement |
| Menus | QUICK START, an exit button | START GAME; no exit button (**Select + Start** quits) |
| Cut-scenes | H.264 films | converted on the first start, shown whole with thin bars (4:3 screen) |
| Sound | | a level's sounds wait until its picture is on screen |
| Extra | | the Xbox 360 version's sound effects if you own that game (optional, [below](#optional-the-xbox-360-sound-effects)), with three jump sounds at random |

The game itself is unchanged: its levels, saves, pictures, music and difficulty. Every change is in the port's own
program (`tools/pophost/src`): `pophooks.c` (the game's calls the port answers differently, one comment each),
`popinput.c` (the buttons) and `popaudio.c` (sound).

## Requirements
- **Prince of Persia Classic for Android 2.1** (`org.ubisoft.premium.POPClassic`, the last version on Google Play):
  the APK (about 48 MB) and the OBB `main.1.org.ubisoft.premium.POPClassic.obb` (about 186 MB). The port checks the
  game code in the APK (`install/game.md5`); another version is refused with a message.
- **ArkOS** with PortMaster. The game is 32-bit ARM code: the port uses ArkOS's 32-bit libraries (SDL2, OpenGL ES 1.1).
- About **270 MB free** in the ports folder.

| | |
|---|---|
| **Tested** | Anbernic **RG353V**: ArkOS 2.0, PortMaster 2026.11 (the level runs at 58-60 fps) |
| **Should work** | ArkOS on other RK3566 devices with a 640x480 screen (RG353P/M/VS, RG503). Other systems would need the same 32-bit libraries (untested) |

## Getting the game files
You need two files: the **APK** and the **OBB**. Any file names are fine: the port tells them apart by what is
inside them. Copy them from wherever you have them:

- **From a phone or tablet where the game is installed:**
  - the **OBB** is in `Android/obb/org.ubisoft.premium.POPClassic/`. Connect the phone to a PC by USB (file
    transfer) and copy it from there (newer Android versions hide that folder from file-manager apps, but not over USB);
  - the **APK**: export it with an app such as **SAI** (Split APKs Installer: *Installed apps > Prince of Persia
    Classic > Export*) or any "APK extractor" app, or with `adb shell pm path org.ubisoft.premium.POPClassic` and
    `adb pull`.
- **From a backup:** an APK + OBB you kept, an `.xapk` or `.apkm` file, or a `.zip` that holds both: put it in
  as it is; the port unpacks it.
- **If you still see the game in your Google Play library**, installing it again on a phone and copying it as above works too.

Copies from APK sites may be modified (some carry ads or mod menus): the port accepts only the original game code.

## Installing
1. **Download** `PoPClassicAndroid-RG353V-<version>.zip` from [Releases](../../releases).
2. **Unzip it into your ports folder** (on ArkOS `roms/ports/` or `roms2/ports/`): you get `Prince of Persia Classic
   Android.sh`, the `popclassicandroid` folder, and `images/Prince of Persia Classic Android.png` for the Ports menu.
3. **Copy your APK and OBB** into **`ports/popclassicandroid/gamedata/`**.
4. **Start Prince of Persia Classic** from Ports. The first start shows the setup on screen: it finds your files,
   moves them to `popclassicandroid/game/`, and converts the cut-scenes and three music clips for the port's players
   (about half a minute on the RG353V). Then the game starts. Later starts go straight into the game.

If something is wrong (no APK, no OBB, another version) the screen says so; `ports/popclassicandroid/setup.log` has
the details. Your saves are in `popclassicandroid/data/`; a new port version runs the setup again and keeps them.

## Playing
| | |
|---|---|
| Move | **D-pad** or left stick (the prince runs; hold **A** to walk carefully, one step at a time) |
| Jump | **B** (with a direction: a running jump) |
| Climb, grab a ledge | **X** or **Up** (hold to climb up) |
| Pick up, crouch | **Y** or **Down** |
| Fight | **Y** attack, **X** parry, **D-pad** steps |
| Menus | **D-pad**, **A** confirm, **B** back |
| Pause | **Start** |
| Quit | **Select + Start** |

The right stick moves a pointer and clicking it taps the screen, for anything the buttons don't reach.

**Settings in `ports/popclassicandroid/port.env`** (create it, one `export` per line): `export POP_FPS_OSD=1` shows a
frame counter; `export POP_ANDROID_SOUNDS=1` plays the Android sounds even when the 360 set is there;
`export POP_PERF=1` runs the CPU and GPU at full clock (the normal clocks already hold 60 fps).

## Optional: the Xbox 360 sound effects
Both versions use the same sound effects; the Android ones are re-encoded at a lower quality. If you own the
**Xbox 360 version** (Xbox Live Arcade, 2007), `tools/x360-sounds/make_360_sounds.py` makes the port's `audio360`
folder from your copy on a PC (Python 3 and ffmpeg). It also makes two more jump sounds from the 360 jump, so the
prince's jumps vary:
```
python make_360_sounds.py "<folder of the 360 game's extracted files: info.bar, filenames.dbg, data000.bar...>"
```
Copy the `audio360` folder it makes into `ports/popclassicandroid/`. Remove it to go back to the Android sounds.

## How it works
The Android game is cocos2d-x C++ code (`libcocos2d.so`, `libcocosdenshion.so`, `libgame_logic.so`, 32-bit ARM)
with a thin Java side. The port's program, `pophost`, is a 32-bit Linux program that:
- loads the game's three libraries with [portmaster-unity](https://github.com/wild1walker/portmaster-unity)'s Android
  library loader (its `last-armhf` 32-bit version: bionic stand-ins from libhybris, soft-float call wrappers);
- answers the game's Java calls in C (`popjava.c`: text drawn with stb_truetype and the game's own fonts, sound and
  music with dr_mp3 on SDL2, the cut-scenes with pl_mpeg, the file paths, the device questions);
- gives the game an OpenGL ES 1.1 screen (SDL2 on the Mali GPU) and the pad as an Xperia Play's keys, the game's
  own pad support;
- changes a few of the game's calls as they happen (`pophooks.c`): the online switches answer "off", the shop's
  buttons are left out, the lives never run out, the touch hints get button names, the logo is centred.

The game reads its pictures and data straight from your APK and OBB. The setup only converts what the port's
players can't read (H.264 films, three AAC clips) with a small ffmpeg (`install/ffmpeg`).

## Building from source
- `tools/pophost/build-pophost.sh` (Linux, Docker): gets portmaster-unity at `last-armhf`, builds the Debian 10
  armhf cross-compiler image and `pophost` (needs at most glibc 2.27; ArkOS has 2.30).
- `tools/ffmpeg/build-ffmpeg.sh` (Linux, `gcc-aarch64-linux-gnu`): the setup's converter.
- `make-release.sh` packs the release zip from `port/`.

## Credits
- **Prince of Persia Classic** by Ubisoft (original Prince of Persia by Jordan Mechner): the game.
- **portmaster-unity** by wild1walker (MIT); **libhybris** (Apache 2.0); **dr_mp3** by David Reid (public domain /
  MIT-0); **pl_mpeg** by Dominic Szablewski (MIT); **stb_truetype** by Sean Barrett (MIT / public domain);
  **FFmpeg** (LGPL 2.1); **PortMaster**. Licences and sources: `popclassicandroid/licenses/`.
- The port: **retrogameworld** (Reddit u/evillurkz).

The port's own files (pophost's code, scripts, tools) are MIT (`LICENSE`). The game is Ubisoft's; this port contains
none of it.
