Third-party parts of the Prince of Persia Classic (Android) port, and their licences

pophost (the port's program) is built from the port's own code (MIT, see LICENSE in the repository) and contains:
- portmaster-unity's last-armhf loader and JNI stand-in (so_loader, fakejni) by wild1walker - MIT
  (LICENSE.portmaster-unity.txt). Source: https://github.com/wild1walker/portmaster-unity (tag last-armhf).
- parts of libhybris (hybris/common, via portmaster-unity) - Apache License 2.0 (LICENSE.libhybris.txt).
  Source: https://github.com/libhybris/libhybris (commit 7079712a42ea2754adf747e70c6cc75764c8596e).
- dr_mp3 v0.7.5 (David Reid; based on minimp3 by lieff) - public domain (Unlicense) or MIT No Attribution
  (dr_mp3-LICENSE.txt).
- pl_mpeg (Dominic Szablewski) - MIT (pl_mpeg-LICENSE.txt).
- stb_truetype v1.28 (Sean Barrett) - MIT or public domain (stb_truetype-LICENSE.txt).
It links to the system's SDL2, zlib and the GPU's OpenGL ES library at run time (not bundled).

install/ffmpeg (the setup's converter) is FFmpeg 7.1 (https://ffmpeg.org), built static for 64-bit ARM Linux with
only the parts the setup needs (H.264 and AAC decoders, MPEG-1 video and MP2 audio encoders). It is licensed under
the GNU Lesser General Public License 2.1 or later (ffmpeg-LGPL-2.1.txt); no GPL parts are enabled. Source:
https://ffmpeg.org/releases/ffmpeg-7.1.tar.xz, unchanged; the exact build is tools/ffmpeg/build-ffmpeg.sh in the
port's repository (https://github.com/retrogameworld/PoPClassicAndroid-RG353V).

The game (its code, pictures, music, sounds and films) is Ubisoft's and is not part of this port: it comes from
the player's own APK and OBB.
