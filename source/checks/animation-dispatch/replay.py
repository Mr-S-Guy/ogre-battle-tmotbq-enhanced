#!/usr/bin/env python3
"""Build and replay a native combat animation dispatch probe using private local fixtures."""
import argparse
import csv
import os
from pathlib import Path
import shlex
import subprocess
import sys

HERE = Path(__file__).resolve().parent
CODES = """00 04 08 0C 0D 10 13 14 20 21 24 25 26 28 29 2C 2D 30 34 35 41 42 45 49 4D 51
60 61 62 64 65 66 68 69 6C 6D 6E 70 71 74 75 76 77 90 91 A0 A1 A2 A3 A4 A6 A7 A8 A9 AA AB AC AD AE AF B0""".split()
MELEE = set('00 04 08 0C 0D 10 13 14 35 77 A9 AB'.split())
HEADER = 'label action targets available_mask effect_row kind handler frames combat_frames edge_frames result'.split()


def run():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path, help='game source root')
    p.add_argument('build', type=Path, help='completed native Linux CMake build')
    p.add_argument('game', type=Path, help='local install root containing data/base')
    p.add_argument('work', type=Path, help='private QA scratch directory containing fixtures')
    p.add_argument('--make', nargs=3, metavar=('ROLE', 'SEED', 'FRAMES'),
                   help='prepare one pre-dispatch fixture, or use scan as ROLE to find frames')
    p.add_argument('--deck', action='store_true', help='seed a practice Tarot hand and press A every 16 frames')
    p.add_argument('--all', action='store_true', help='exercise remaining eligible single targets')
    p.add_argument('--reuse', action='store_true', help='reuse the previously compiled QA executable')
    p.add_argument('--case', help='one request, for example E20:1, P66 or C08')
    args = p.parse_args()
    work = args.work.resolve()
    work.mkdir(exist_ok=True, parents=True)
    exe = work / 'animation-qa'
    if not args.reuse:
        src = args.source.resolve() / 'src'
        build = args.build.resolve()
        objects = sorted((build / 'CMakeFiles/ogre.dir/src/platform').glob('*.o'))
        if not objects:
            p.error('build the native ogre target first')
        sdl = lambda option: shlex.split(subprocess.check_output(['sdl2-config', option], text=True))
        subprocess.run([os.environ.get('CC', 'cc'), '-O2', '-I'+str(src), '-I'+str(src/'core'),
                        *sdl('--cflags'), HERE/'dispatch.c', *objects,
                        build/'libogre_engine.a', build/'libogre_res.a', *sdl('--libs'),
                        '-lm', '-Wl,--wrap=headless_run', '-o', exe], check=True)
    env = dict(os.environ, SDL_AUDIODRIVER='dummy', SDL_VIDEODRIVER='dummy')
    for key in ('QA_PREPARE', 'QA_DECK', 'QA_SEED', 'QA_FRAMES', 'OBJ'):
        env.pop(key, None)
    cmd = [exe, '--data', args.game.resolve(), '--user', work/'user', '--no-mods',
           '--no-sram', '--headless', '1']
    if args.make:
        role, seed, frames = args.make
        if role not in ('P', 'E', 'Px', 'Es', 'C', 'scan') or not frames.isdigit():
            p.error('use P, E, Px, Es, C, or scan and a nonnegative frame count')
        if role != 'scan' and (work/(role+'.state')).exists():
            p.error('the destination fixture exists, choose a fresh working directory')
        env.update(QA_SEED=str(Path(seed).resolve()), QA_PREPARE=role, QA_FRAMES=frames)
        if args.deck:
            env['QA_DECK'] = '1'
        return subprocess.call(cmd, env=env, cwd=work)

    def request(label, target=-1):
        side, code = label[0], label[1:3]
        if side == 'C':
            if not code.isdigit() or not 0 <= int(code) < 22 or target >= 0:
                p.error('cards use labels C00 through C21')
            return f'C.state {label} 00 -1 1450'
        if side not in 'PE' or code not in CODES or not -1 <= target < 10:
            p.error('invalid side, class action, or slot')
        role = ('Px' if side=='P' else 'Es') if code in MELEE else side
        tag = label + (f's{target}' if target >= 0 else '')
        return f'{role}.state {tag} {code} {target} 800'

    def batch(rows, name):
        cases = '\n'.join(rows)+'\n'
        (work/(name+'.txt')).write_text(cases)
        env['OBJ'] = str(work/(name+'-objects.tsv'))
        result = subprocess.run(cmd, env=env, cwd=work, text=True, input=cases, stdout=subprocess.PIPE)
        raw = result.stdout.splitlines()
        data = list(csv.reader(raw, delimiter='\t'))
        with (work/(name+'.tsv')).open('w', newline='') as file:
            writer = csv.writer(file, delimiter='\t',lineterminator='\n')
            writer.writerow(HEADER)
            writer.writerows(data)
        if result.returncode or len(data)!=len(rows) or any(len(r)!=len(HEADER) or r[-1]!='ok' for r in data):
            raise SystemExit(f'Incomplete or failing batch. See {work/(name+".tsv")}')
        print(f'{name} passed {len(data)} dispatches over {sum(int(r[7]) for r in data)} frames')
        return data

    if args.case:
        label, _, target = args.case.upper().partition(':')
        batch([request(label, int(target or -1))], 'single')
        return 0
    rows = [request(s+c) for s in ('P','E') for c in CODES]
    rows.extend(request(f'C{i:02d}') for i in range(22))
    data = batch(rows,'natural')
    if args.all:
        extra = [request(r[0], i) for r in data if r[0][0]!='C' and len(r[2])==1
                 for i in range(10) if int(r[3],16)&(1<<i) and str(i)!=r[2]]
        if extra:
            batch(extra,'targets')
    return 0


if __name__ == '__main__':
    sys.exit(run())
