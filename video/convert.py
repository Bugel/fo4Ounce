#!/usr/bin/env python3
"""convert.py <game folder> <output folder> [video name ...]: the game's Bink 2 videos (Data/Video/*.bk2) to .f4v files, which src/f4_bink.c plays on the Switch.
Without names all videos are converted; one that is already in the output folder is left as it is, so a stopped run can go on.
A video is decoded by your own copy of the game's bink2w64.dll (under wine) and packed as H.264 (bk2raw.c, pack.c). Nothing in the game folder is changed.
Options: --track N   number of the sound track (1: English)
         --frames N  only the first N pictures, for a try"""
import argparse, os, shutil, struct, subprocess, sys, tempfile
from pathlib import Path
HERE = Path(__file__).resolve().parent


def run(cmd, what):
    p = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
    if p.returncode: sys.exit('%s failed:\n%s' % (what, p.stderr[-2000:]))
    return p.stdout


def convert(src, dst, tmp, env, a):
    with open(src, 'rb') as f: head = f.read(44)
    if len(head) < 44 or head[:3] != b'KB2': raise RuntimeError('this is not a Bink 2 video')
    w = struct.unpack('<11I', head); width, height, rate, div, tracks = w[5], w[6], w[7], w[8], w[10]; frames = min(a.frames or w[2], w[2])
    video = 'Z:' + str(src).replace('/', '\\'); exe = ['wine', 'bk2raw.exe', video]; sound = '-'; part = dst.with_suffix('.part')
    if tracks:   # the sound is decoded first: it is read while the picture is packed
        sound = str(tmp / 'sound.pcm'); Path(sound).write_bytes(b'')
        p = subprocess.run(exe + ['sound.pcm', str(a.track), str(frames)], cwd=tmp, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        if p.returncode: raise RuntimeError('the sound could not be decoded: ' + p.stderr.decode(errors='replace').strip()[-500:])
        if not os.path.getsize(sound): raise RuntimeError('there is no sound track %d' % a.track)
    d = subprocess.Popen(exe + ['-', '0', str(frames)], cwd=tmp, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    p = subprocess.run([str(tmp / 'pack'), '/dev/stdin', sound, str(width), str(height), str(frames), str(rate), str(div), str(part)], stdin=d.stdout, capture_output=True, text=True)
    d.stdout.close(); d.wait()
    if p.returncode or d.returncode:
        part.unlink(missing_ok=True); raise RuntimeError('the picture could not be converted: ' + p.stderr.strip()[-500:])
    part.rename(dst); print('  ' + p.stdout.strip().split(': ', 1)[-1], flush=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('game', type=Path); p.add_argument('out', type=Path); p.add_argument('names', nargs='*'); p.add_argument('--track', type=int, default=1); p.add_argument('--frames', type=int, default=0)
    a = p.parse_args(); game = a.game.resolve(); videos = game / 'Data/Video'; dll = game / 'bink2w64.dll'
    for t in ('wine', 'x86_64-w64-mingw32-gcc', 'gcc', 'pkg-config'):
        if not shutil.which(t): sys.exit('%s is missing; the README says what to install' % t)
    if not dll.is_file(): sys.exit('%s is not there: give the folder that has Fallout4.exe in it' % dll)
    todo = sorted(videos.glob('*.bk2'), key=lambda f: f.name.lower())
    if a.names:
        have = {f.stem.lower(): f for f in todo}; names = [n[:-4] if n.lower().endswith('.bk2') else n for n in a.names]
        for n in names:
            if n.lower() not in have: sys.exit('%s has no %s.bk2' % (videos, n))
        todo = [have[n.lower()] for n in names]
    if not todo: sys.exit('no .bk2 files in %s' % videos)
    a.out.mkdir(parents=True, exist_ok=True); out = a.out.resolve(); bad = []
    with tempfile.TemporaryDirectory(prefix='fo4_videos_') as t:
        tmp = Path(t); shutil.copyfile(dll, tmp / 'bink2w64.dll'); env = dict(os.environ, WINEDEBUG='-all', WINEDLLOVERRIDES='mscoree,mshtml=')   # no questions about Mono and Gecko
        run(['x86_64-w64-mingw32-gcc', '-O2', '-o', str(tmp / 'bk2raw.exe'), str(HERE / 'bk2raw.c')], 'compiling bk2raw.c')
        libs = run(['pkg-config', '--cflags', '--libs', 'libavcodec', 'libavutil'], 'looking for FFmpeg (libavcodec-dev)').split()
        run(['gcc', '-O2', '-o', str(tmp / 'pack'), str(HERE / 'pack.c')] + libs, 'compiling pack.c')
        for i, f in enumerate(todo, 1):
            dst = out / (f.stem + '.f4v'); print('%d of %d: %s' % (i, len(todo), dst.name), flush=True)
            if dst.exists(): print('  is there already'); continue
            try: convert(f, dst, tmp, env, a)
            except RuntimeError as e: print('  ' + str(e), flush=True); bad.append(f.name)
    if bad: sys.exit('not converted: ' + ', '.join(bad))
    print('Done. Copy the .f4v files to switch/fo4/Data/Video/ on the SD card.')


main()
