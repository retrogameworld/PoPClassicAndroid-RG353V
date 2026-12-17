Prince of Persia Classic (Android) for the RG353V - PortMaster port by retrogameworld
https://github.com/retrogameworld/PoPClassicAndroid-RG353V

1. Copy your Prince of Persia Classic APK and OBB (Android version 2.1) into popclassicandroid/gamedata/
   (any names; an .xapk / .apkm / .zip holding both works too).
2. Start "Prince of Persia Classic" from Ports. The first start sets the game up (about half a minute, once):
   your files move to popclassicandroid/game/, the cut-scenes and three music clips are converted.

Controls: D-pad move (runs), B jump, X / Up climb and grab, Y / Down pick up, A held careful walk;
fights: Y attack, X parry. Menus: A confirm, B back. Start pause. Select + Start quits.

Folders: game/ your APK and OBB (after the setup), data/ your saves, audio/ video/ converted clips,
audio360/ the optional Xbox 360 sounds (see the README on GitHub), setup.log and log.txt for problems.
Settings: port.env (export POP_FPS_OSD=1 for a frame counter).
The game is Ubisoft's; this port contains none of it. Licences: licenses/.
