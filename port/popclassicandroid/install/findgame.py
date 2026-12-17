#!/usr/bin/env python3
"""Prince of Persia Classic (Android) port, first-start setup step 1 (run by setup.sh on the handheld).

Finds your APK and OBB in gamedata/ by what is inside them: any file names, any sub-folders, also inside an
.xapk / .apkm / .zip that holds them. Checks that the APK's game code is the version this port is made for
(install/game.md5), then puts the files where the port reads them:
  game/base.apk, game/obb/main.1.org.ubisoft.premium.POPClassic.obb   (moved there from gamedata/, not copied)
  game/lib/*.so                                                        (the game's three libraries, from the APK)
and extracts the clips setup.sh converts (the 3 AAC sound clips and the 6 cut-scenes) to install/tmp/.
On a problem the last line printed starts with "FAIL: " and the exit code is 1.
usage: findgame.py <port folder>"""
import hashlib, os, shutil, sys, zipfile

G = sys.argv[1]
GD = os.path.join(G, 'gamedata')
GAME = os.path.join(G, 'game')
TMP = os.path.join(G, 'install', 'tmp')
UNPACK = os.path.join(GD, '.unpacked')
OBB = 'main.1.org.ubisoft.premium.POPClassic.obb'
LIBS = ('libcocos2d.so', 'libcocosdenshion.so', 'libgame_logic.so')

known = {}
for line in open(os.path.join(G, 'install', 'game.md5')):
    if line.strip() and not line.startswith('#'):
        s, n = line.split(None, 1)
        known[n.strip()] = s


def fail(msg):
    print('FAIL: ' + msg)
    sys.exit(1)


def md5_file(path):
    h = hashlib.md5()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def kind(path):
    """'apk', 'obb', 'bundle' (a zip holding an .apk / .obb) or None."""
    try:
        if not zipfile.is_zipfile(path):
            return None, None
        z = zipfile.ZipFile(path)
        names = z.namelist()
    except Exception:
        return None, None
    if 'lib/armeabi/libgame_logic.so' in names:
        return 'apk', z
    if any(n.startswith('Data_640_384/') for n in names):
        return 'obb', z
    if any(n.lower().endswith(('.apk', '.obb')) for n in names):
        return 'bundle', z
    return None, z


def files_under(top):
    out = []
    for dp, dn, fn in os.walk(top):
        dn[:] = sorted(d for d in dn if d != '.unpacked')
        out += [os.path.join(dp, f) for f in sorted(fn) if not f.startswith('.') and not f.endswith('.txt')]
    return out


# what is there: an earlier setup's files in game/ first, then everything in gamedata/
cands = [p for p in (os.path.join(GAME, 'base.apk'), os.path.join(GAME, 'obb', OBB)) if os.path.isfile(p)]
cands += files_under(GD)
apk = obb = None
wrong = []
i = 0
while i < len(cands):
    p = cands[i]
    i += 1
    k, z = kind(p)
    if k == 'bundle':
        print('bundle: %s' % os.path.relpath(p, G))
        os.makedirs(UNPACK, exist_ok=True)
        for n in z.namelist():
            if n.lower().endswith(('.apk', '.obb')):
                dst = os.path.join(UNPACK, '%d_%s' % (i, os.path.basename(n)))
                with z.open(n) as src, open(dst, 'wb') as out:
                    shutil.copyfileobj(src, out, 1 << 20)
                print('  unpacked %s' % n)
                cands.append(dst)
    elif k == 'apk' and not apk:
        sums = {n: hashlib.md5(z.read('lib/armeabi/' + n)).hexdigest() for n in LIBS if 'lib/armeabi/' + n in z.namelist()}
        bad = [n for n in LIBS if sums.get(n) != known.get('lib/armeabi/' + n)]
        if bad:
            print('APK %s: another version (%s md5 %s)' % (os.path.relpath(p, G), bad[0], sums.get(bad[0])))
            wrong.append(p)
        else:
            print('APK: %s (game code checked)' % os.path.relpath(p, G))
            apk = p
    elif k == 'obb' and not obb:
        print('OBB: %s' % os.path.relpath(p, G))
        obb = p

if not apk:
    if wrong:
        fail('the APK in gamedata/ is another version of the game. This port needs Prince of Persia Classic 2.1 '
             '(org.ubisoft.premium.POPClassic, the last version on Google Play).')
    fail('no Prince of Persia Classic APK found. Copy your APK and OBB into ports/popclassicandroid/gamedata/ (see the README).')
if not obb:
    fail('the OBB file is missing (%s, about 186 MB). Copy it into ports/popclassicandroid/gamedata/ next to the APK.' % OBB)

s = md5_file(obb)
if s != known.get(OBB):
    print('note: the OBB differs from the known one (md5 %s); going on' % s)

# into place (a move on the same card: instant, no extra space)
os.makedirs(os.path.join(GAME, 'obb'), exist_ok=True)
for src, dst in ((apk, os.path.join(GAME, 'base.apk')), (obb, os.path.join(GAME, 'obb', OBB))):
    if os.path.abspath(src) != os.path.abspath(dst):
        if os.path.exists(dst):
            os.remove(dst)
        shutil.move(src, dst)
        print('moved %s -> %s' % (os.path.relpath(src, G), os.path.relpath(dst, G)))
shutil.rmtree(UNPACK, ignore_errors=True)

z = zipfile.ZipFile(os.path.join(GAME, 'base.apk'))
os.makedirs(os.path.join(GAME, 'lib'), exist_ok=True)
for n in LIBS:
    with open(os.path.join(GAME, 'lib', n), 'wb') as out:
        out.write(z.read('lib/armeabi/' + n))
print('libraries: game/lib/ (%d)' % len(LIBS))

shutil.rmtree(TMP, ignore_errors=True)
clips = [n for n in z.namelist()
         if (n.startswith('assets/Extra/Audio/') and n.lower().endswith(('.mp4', '.m4a')))
         or (n.startswith('assets/Extra/Video/Mid/') and n.lower().endswith('.mp4'))]
for n in clips:
    dst = os.path.join(TMP, n[len('assets/'):])
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with z.open(n) as src, open(dst, 'wb') as out:
        shutil.copyfileobj(src, out, 1 << 20)
print('clips to convert: %d' % len(clips))
print('OK')
