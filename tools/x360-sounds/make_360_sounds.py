#!/usr/bin/env python3
"""Optional extra for the Prince of Persia Classic (Android) port: the Xbox 360 version's own sound effects.

Both versions use the same sounds, the Android ones re-encoded at a lower quality. If you own the Xbox 360 game
(Prince of Persia Classic, Xbox Live Arcade, 2007), this makes the port's "audio360" folder from your copy: every
Android sound that the 360 game also has, taken from the 360 game's sound bank (xactsounds.xwb), plus two more jump
sounds made from the 360 jump (one lower, one higher with the 360's woosh under it; the port picks one of the
three at random for each jump). The port plays these instead of the Android sounds when the folder is there.

Needs: Python 3.8+, ffmpeg on the PATH (a full build: it needs the xma2 decoder and libmp3lame, as the usual Windows,
macOS and Linux builds have), and the 360 game's extracted files: the folder with info.bar, filenames.dbg and
data000.bar ... (extract your XBLA package with a tool such as Velocity or Horizon).

usage:  python make_360_sounds.py <360 game folder> [output folder, default ./audio360]
Then copy the output folder into ports/popclassicandroid/ on the handheld (ports/popclassicandroid/audio360/).
Remove that folder (or put POP_ANDROID_SOUNDS=1 in ports/popclassicandroid/port.env) to go back to the Android sounds.
"""
import lzma, os, shutil, struct, subprocess, sys, tempfile

# Android sound (the port's name, from the APK's assets/) -> the 360 sound bank's wave of the same sound
SOUNDS = [
    ('Extra/Audio/Ambiance/NonInteractive/106_sfx_mouse.mp3', '106_sfx_mouse'),
    ('Extra/Audio/Ambiance/NonInteractive/ambiance_humid.mp3', 'ambiance_humid'),
    ('Extra/Audio/Ambiance/NonInteractive/env_ambiance_level_3.mp3', 'env_ambiance_level_3'),
    ('Extra/Audio/Ambiance/NonInteractive/env_birds.mp3', 'env_birds'),
    ('Extra/Audio/Ambiance/NonInteractive/env_chain.mp3', 'env_chain'),
    ('Extra/Audio/Ambiance/NonInteractive/env_torch.mp3', 'env_torch'),
    ('Extra/Audio/Ambiance/NonInteractive/env_water.mp3', 'env_water'),
    ('Extra/Audio/Ambiance/NonInteractive/env_wind_gust.mp3', 'env_wind_gust'),
    ('Extra/Audio/Ambiance/NonInteractive/env_wind_soft_ambiance.mp3', 'env_wind_soft_ambiance'),
    ('Extra/Audio/Ambiance/NonInteractive/env_wind_strong.mp3', 'env_wind_strong'),
    ('Extra/Audio/Ambiance/NonInteractive/env_window_wind.mp3', 'env_window_wind'),
    ('Extra/Audio/Music/28_Heroic.mp3', '28_Heroic'),
    ('Extra/Audio/Music/41_Prince2.mp3', '41_Prince2'),
    ('Extra/Audio/Music/43_Victory2.mp3', '43_Victory2'),
    ('Extra/Audio/Music/45_mirror.mp3', '45_mirror'),
    ('Extra/Audio/Music/95_boss_fight_2.m4a', '95_boss_fight_2'),
    ('Extra/Audio/Music/Short/24_Accident.mp3', '24_Accident'),
    ('Extra/Audio/Music/Short/Potion/Potion.mp3', '30_Potion'),
    ('Extra/Audio/Music/Short/Potion/ShortPotion.mp3', '33_ShortPotion'),
    ('Extra/Audio/Music/Short/Sword/Found_sword.mp3', '71_Found_sword'),
    ('Extra/Audio/SFX/Action/18_drink.mp3', '18_drink'),
    ('Extra/Audio/SFX/Action/1_scream.mp3', '1_scream'),
    ('Extra/Audio/SFX/Action/32_Shadow2.mp3', '32_Shadow2'),
    ('Extra/Audio/SFX/Action/39_Float.mp3', '39_Float'),
    ('Extra/Audio/SFX/Action/Hit/hit_guard3.mp3', '12_hit_guard3'),
    ('Extra/Audio/SFX/Action/Hit/hit_guard_killed.mp3', '61_hit_guard_killed'),
    ('Extra/Audio/SFX/Action/Hit/hit_skeleton.mp3', '77_hit_skeleton'),
    ('Extra/Audio/SFX/Action/Hurt/62_hit_prince_killed.mp3', '62_hit_prince_killed'),
    ('Extra/Audio/SFX/Action/Hurt/hit kid.mp3', '13_hit kid'),
    ('Extra/Audio/SFX/Action/Sword/100_sword_3.mp3', '100_sword_3'),
    ('Extra/Audio/SFX/Action/Sword/10_sword.mp3', '10_sword'),
    ('Extra/Audio/SFX/Action/Sword/draw.mp3', '19_draw'),
    ('Extra/Audio/SFX/Action/Sword/sheatIN.mp3', '67_sheatIN'),
    ('Extra/Audio/SFX/Action/Sword/sword_4.mp3', '101_sword_4'),
    ('Extra/Audio/SFX/Action/Whoosh/11_whoosh 2.mp3', '11_whoosh 2'),
    ('Extra/Audio/SFX/Action/Whoosh/11_woosh3.mp3', '11_woosh3'),
    ('Extra/Audio/SFX/Crash/crash.mp3', '2_crash'),
    ('Extra/Audio/SFX/Enemies/Guard/hit_guard3.mp3', '12_hit_guard3'),
    ('Extra/Audio/SFX/Enemies/Guard/hit_guard_killed.mp3', '61_hit_guard_killed'),
    ('Extra/Audio/SFX/Enemies/Jaffar/102_cut_scene_boss.mp3', '102_cut_scene_boss'),
    ('Extra/Audio/SFX/Enemies/Jaffar/103_Jaffars_rod_block.mp3', '103_Jaffars_rod_block'),
    ('Extra/Audio/SFX/Enemies/Jaffar/29_Jaffar2.mp3', '29_Jaffar2'),
    ('Extra/Audio/SFX/Enemies/Jaffar/78_jaffar_rod.mp3', '78_jaffar_rod'),
    ('Extra/Audio/SFX/Enemies/Jaffar/92_sfx_jaffar_chock_wave.mp3', '92_sfx_jaffar_chock_wave'),
    ('Extra/Audio/SFX/Enemies/Jaffar/94_jaffar_fight.mp4', '94_jaffar_fight'),
    ('Extra/Audio/SFX/Enemies/Monster/81_sfx_monster_attack_1.mp3', '81_sfx_monster_attack_1'),
    ('Extra/Audio/SFX/Enemies/Monster/84_sfx_monster_hurt_2.mp3', '84_sfx_monster_hurt_2'),
    ('Extra/Audio/SFX/Enemies/Monster/85_sfx_monster_dies.mp3', '85_sfx_monster_dies'),
    ('Extra/Audio/SFX/Enemies/Monster/93_boss_prepa_fight.mp3', '93_boss_prepa_fight'),
    ('Extra/Audio/SFX/Enemies/Monster/95_boss_fight_2.mp3', '95_boss_fight_2'),
    ('Extra/Audio/SFX/Enemies/Monster/96_boss_step_1.mp3', '96_boss_step_1'),
    ('Extra/Audio/SFX/Enemies/Monster/97_boss_step_2.mp3', '97_boss_step_2'),
    ('Extra/Audio/SFX/Enemies/Skeleton/hit_skeleton.mp3', '77_hit_skeleton'),
    ('Extra/Audio/SFX/Floor/3_plate down.mp3', '3_plate down'),
    ('Extra/Audio/SFX/Floor/floor1.mp3', '20_floor1'),
    ('Extra/Audio/SFX/Floor/floor3.mp3', '22_floor3'),
    ('Extra/Audio/SFX/Footstep/step concrete_3.mp3', '23_step concrete_3'),
    ('Extra/Audio/SFX/Footstep/step concrete_4.mp3', '23_step concrete_4'),
    ('Extra/Audio/SFX/Footstep/step concrete_L.mp3', '23_step concrete_L'),
    ('Extra/Audio/SFX/Footstep/step concrete_R.mp3', '23_step concrete_R'),
    ('Extra/Audio/SFX/Gates/14_door slam.mp3', '14_door slam'),
    ('Extra/Audio/SFX/Gates/15_door slide.mp3', '15_door slide'),
    ('Extra/Audio/SFX/Gates/gate down.mp3', '4_gate down'),
    ('Extra/Audio/SFX/Gates/gate slam.mp3', '6_gate slam'),
    ('Extra/Audio/SFX/Gates/gate up.mp3', '5_gate up'),
    ('Extra/Audio/SFX/Land/land hard.mp3', '0_land hard'),
    ('Extra/Audio/SFX/Land/land med.mp3', '16_land med'),
    ('Extra/Audio/SFX/Land/land soft.mp3', '17_land soft'),
    ('Extra/Audio/SFX/Movement/64_unbalanced.mp3', '64_unbalanced'),
    ('Extra/Audio/SFX/Movement/70_land small.mp3', '70_land small'),
    ('Extra/Audio/SFX/Movement/98_dead_falls.mp3', '98_dead_falls'),
    ('Extra/Audio/SFX/Movement/Ledges/69_ledge2.mp3', '69_ledge2'),
    ('Extra/Audio/SFX/Movement/Ledges/9_ledge2.mp3', '9_ledge2'),
    ('Extra/Audio/SFX/Movement/Ledges/ledge.mp3', '9_ledge'),
    ('Extra/Audio/SFX/Movement/bump.mp3', '8_bump'),
    ('Extra/Audio/SFX/Movement/jump.mp3', '73_jump'),
    ('Extra/Audio/SFX/Movement/prince_roll.mp3', '80_prince_roll'),
    ('Extra/Audio/SFX/Obstacles/Slicer/sliced.mp3', '46_sliced'),
    ('Extra/Audio/SFX/Obstacles/Slicer/slicer.mp3', '47_slicer'),
    ('Extra/Audio/SFX/Obstacles/Spikes/48_impale.mp3', '48_impale'),
    ('Extra/Audio/SFX/Obstacles/Spikes/spikes.mp3', '49_spikes'),
    ('Extra/Audio/SFX/POP_MENU_SFX/POP_SFX_MENU_Back.mp3', '75_menu_back'),
    ('Extra/Audio/SFX/POP_MENU_SFX/POP_SFX_MENU_Select.mp3', '76_menu_validate'),
]
JUMP = 'Extra/Audio/SFX/Movement/jump'   # + _2 / _3: made from 73_jump (and 11_woosh3)


def read_names(game):
    d = open(os.path.join(game, 'filenames.dbg'), 'rb').read()
    names, i = [], 0
    while i < len(d):
        n = d[i]
        names.append(d[i + 1:i + 1 + n].decode('latin1'))
        i += 1 + n
    return names


def read_file(game, want):
    """One file from the game's archives: info.bar says which dataNNN.bar (an LZMA stream of entries) holds it."""
    names = read_names(game)
    info = open(os.path.join(game, 'info.bar'), 'rb').read()
    for k, name in enumerate(names):
        if name.lower() == want:
            e = info[4 + 4 * k:8 + 4 * k]
            arc, entry = e[0], e[1] | (e[2] << 8) | (e[3] << 16)
            d = lzma.decompress(open(os.path.join(game, 'data%03d.bar' % arc), 'rb').read(), format=lzma.FORMAT_ALONE)
            p = 4
            for _ in range(entry):
                p += 4 + struct.unpack_from('<I', d, p)[0]
            return d[p + 4:p + 4 + struct.unpack_from('<I', d, p)[0]]
    raise SystemExit('%s not found in the game\'s archives' % want)


def waves(xwb):
    """XACT3 wave bank (big-endian) -> {name: (channels, rate, samples, XMA2 data)}"""
    assert xwb[:4] == b'DNBW', 'not an XACT wave bank'
    segs = [struct.unpack_from('>II', xwb, 12 + 8 * i) for i in range(5)]   # bank, metadata, seek, names, data
    bo = segs[0][0]
    flags, count = struct.unpack_from('>II', xwb, bo)
    meta_size, name_size = struct.unpack_from('>II', xwb, bo + 72)
    out = {}
    for i in range(count):
        fd, fmt, off, length, _, _ = struct.unpack_from('>IIIIII', xwb, segs[1][0] + i * meta_size)
        tag, ch, rate = fmt & 3, (fmt >> 2) & 7, (fmt >> 5) & 0x3FFFF
        name = xwb[segs[3][0] + i * name_size:segs[3][0] + (i + 1) * name_size].split(b'\0')[0].decode('latin1')
        if tag == 1:   # XMA
            out[name] = (ch, rate, fd >> 4, xwb[segs[4][0] + off:segs[4][0] + off + length])
    return out


def xma2_wav(ch, rate, samples, data):
    fmt = struct.pack('<HHIIHHH', 0x166, ch, rate, rate * ch * 2, 4 * ch, 16, 34)
    fmt += struct.pack('<HIIIIIIIBBH', 1, 3 if ch == 2 else 4, samples, len(data), 0, samples, 0, 0, 0, 4, 1)
    body = b'WAVE' + b'fmt ' + struct.pack('<I', len(fmt)) + fmt + b'data' + struct.pack('<I', len(data)) + data
    return b'RIFF' + struct.pack('<I', len(body)) + body


def ffmpeg(*args):
    r = subprocess.run(['ffmpeg', '-hide_banner', '-loglevel', 'error', '-nostdin', '-y'] + list(args),
                       capture_output=True, text=True)
    if r.returncode:
        raise SystemExit('ffmpeg failed: ' + r.stderr[:400])


def main():
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    game = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else 'audio360'
    if not shutil.which('ffmpeg'):
        raise SystemExit('ffmpeg is not on the PATH')
    for f in ('info.bar', 'filenames.dbg'):
        if not os.path.isfile(os.path.join(game, f)):
            raise SystemExit('%s has no %s: give the folder of the 360 game\'s extracted files' % (game, f))
    bank = waves(read_file(game, 'xactsounds.xwb'))
    print('360 sound bank: %d sounds' % len(bank))
    tmp = tempfile.mkdtemp()
    wav = {}

    def get(name):
        if name not in wav:
            if name not in bank:
                return None
            src = os.path.join(tmp, '%d.xma.wav' % len(wav))
            open(src, 'wb').write(xma2_wav(*bank[name]))
            wav[name] = os.path.join(tmp, '%d.wav' % len(wav))
            ffmpeg('-i', src, wav[name])
        return wav[name]

    n = 0
    try:
        for rel, name in SOUNDS:
            src = get(name)
            if not src:
                print('  (the bank has no %s: %s keeps its Android sound)' % (name, rel))
                continue
            dst = os.path.join(out, os.path.splitext(rel)[0] + '.mp3')
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            ffmpeg('-i', src, '-c:a', 'libmp3lame', '-q:a', '2', dst)
            n += 1
        jump, woosh = get('73_jump'), get('11_woosh3')
        if jump and woosh:
            rate = bank['73_jump'][1]
            ffmpeg('-i', jump, '-af', 'asetrate=%d*0.88,aresample=44100,lowpass=f=5000,volume=1.15' % rate,
                   '-c:a', 'libmp3lame', '-q:a', '2', os.path.join(out, JUMP + '_2.mp3'))
            ffmpeg('-i', jump, '-i', woosh, '-filter_complex',
                   '[0:a]asetrate=%d*1.12,aresample=44100[a];[1:a]aresample=44100,volume=0.25,atrim=0:0.3[b];'
                   '[a][b]amix=inputs=2:duration=first:normalize=0' % rate,
                   '-c:a', 'libmp3lame', '-q:a', '2', os.path.join(out, JUMP + '_3.mp3'))
            n += 2
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print('%d sounds in %s: copy that folder into ports/popclassicandroid/ (as audio360)' % (n, out))


main()
