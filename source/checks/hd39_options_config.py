"""Run python3 checks/hd39_options_config.py SOURCE BUILD GAME."""
import itertools
from pathlib import Path
import shlex
from subprocess import run, check_output
import sys
import tempfile

source, build, game = (Path(p).resolve() for p in sys.argv[1:])
base = dict(music=100, effects=100, map=1, combat=1, fullscreen=0,
            widescreen=1, mouse_lock=1, maximized=0, window_width=0, window_height=0)
changed = dict(zip(base, (37, 42, 3, 2, 1, 0, 0, 1, 1536, 864)))
bounded = dict(base, effects=0, combat=4)
bom = b'\xef\xbb\xbf'
total = errors = 0


def encode(options, first=0, prefix=b'', spaced=False):
    pairs = list(options.items())
    delimiter = ' = ' if spaced else '='
    return prefix + ''.join(f'{k}{delimiter}{v}\r\n' for k, v in
                              pairs[first:] + pairs[:first]).encode('ascii')


def test(note, hd=1, scale=None, args=(), text=None, settings=None,
         legacy=None, expect=base):
    global total, errors
    total += 1
    with tempfile.TemporaryDirectory(dir=folder) as subdir:
        for path, contents in (('ogre.ini', text), ('hd-settings.ini', settings),
                               ('hd30.ini', legacy)):
            if contents is not None:
                (Path(subdir) / path).write_bytes(contents)
        cmd = [exe, '--data', game, '--user', subdir, '--no-sram', '--no-mods', *args]
        if scale:
            cmd += ['--scale', str(scale)]
        result = run(cmd, check=True, capture_output=True, text=True, timeout=240)
        vals = next(l.split()[1:] for l in result.stdout.splitlines() if l.startswith('CONFIG '))
        actual = tuple(map(int, vals))
        expected = (hd, int(bool(scale)), scale or 3, *expect.values(),
                    int(settings is None and legacy is not None))
        if actual != expected:
            fields = ('hd_font', 'explicit_scale', 'scale', *base, 'migrated')
            delta = ', '.join(f'{f}={a}, expected {b}' for f, a, b in
                              zip(fields, actual, expected) if a != b)
            print(f'FAIL {note}, {delta}', flush=True)
            errors += 1


def flags(arg):
    return shlex.split(check_output(['sdl2-config', arg], text=True))


with tempfile.TemporaryDirectory() as folder:
    exe = Path(folder) / 'config'
    run(['cc', '-O2', '-I' + str(source / 'src'), '-I' + str(source / 'src/core'),
         *flags('--cflags'), source / 'checks/hd39_options_config.c',
         *sorted((build / 'CMakeFiles/ogre.dir/src/platform').glob('*.o')),
         build / 'libogre_engine.a', build / 'libogre_res.a',
         *flags('--libs'), '-lm', '-Wl,--wrap=frontend_run', '-o', exe], check=True)
    test('default')
    test('old settings file', legacy=encode(changed), expect=changed)
    test('newer file takes precedence', legacy=encode(base), settings=encode(changed), expect=changed)
    invalid = dict(zip(base, (999, -109, -301, 99, 4, -2, 55, 44, 120, 90000)))
    test('values outside range', settings=encode(invalid), expect=bounded)
    for byte_mark, section, setting, flag in itertools.product(
            (b'', bom), (b'', b'[Display]\r\n'), (0, 1), (None, '--no-hd-font', '--hd-font')):
        text = byte_mark + section + f'hd_font = {setting} ; font style\r\n'.encode('ascii')
        test(f'font {setting}, {flag}, marker {bool(byte_mark)}, section {bool(section)}',
             hd=setting if flag is None else int(flag == '--hd-font'),
             text=text, args=() if flag is None else (flag,))
    for scale in range(1, 9):
        test(f'window scale {scale}', scale=scale, settings=encode(changed), expect=changed)
    for k, field in enumerate(base):
        test(f'UTF-8 marker before {field}', settings=encode(changed, k, bom), expect=changed)
    test('UTF-8 marker in legacy file', legacy=encode(changed, prefix=bom), expect=changed)
    test('manual settings, spaces around equals', settings=encode(changed, spaced=True), expect=changed)
print(f'{"FAIL" if errors else "PASS"} {total-errors} of {total} configuration launches. '
      'Both fonts, command-line overrides, legacy import, all ten user settings and eight scales.')
sys.exit(1 if errors else 0)
