"""Run in a Linux temp directory, with the newly built installer and a local USA ROM.
Usage: python3 hd49_install.py ./ogre-install /path/to/unheadered/game.sfc [./fault-test]
Setups, mock Play target and save files are private and removed on exit.
"""
from pathlib import Path
import fcntl
import hashlib
import os
import shutil
import subprocess as sp
import sys
import tempfile
import time

program = Path(sys.argv[1]).absolute()
source = Path(sys.argv[2]).absolute()
raw = source.read_bytes()
assert len(raw) == 0x180000
fault = Path(sys.argv[3]).absolute() if len(sys.argv)>3 else None
env = {k:v for k,v in os.environ.items() if not k.startswith("OGRE_INSTALL_")}
env["SDL_VIDEODRIVER"]="dummy"
env["SDL_AUDIODRIVER"]="dummy"

def run(*args, ok=True, hook=None, app=None):
    p=sp.run([app or exe,*args], cwd=other, env=dict(env,**(hook or {})),
             stdout=sp.PIPE, stderr=sp.STDOUT, timeout=90)
    assert p.returncode==(0 if ok else 1), (p.returncode,p.stdout[-256:])
    return p.stdout

def digest(path):
    return {str(x.relative_to(path)):hashlib.sha256(x.read_bytes()).digest()
            for x in path.rglob('*') if x.is_file()}

def verify_play(*args,hook=None):
    marker.unlink(missing_ok=True)
    run(*args,hook=dict(OGRE_INSTALL_PLAY='1',**(hook or {})))
    for _ in range(300):
        if marker.is_file() and marker.read_text().strip()==str(target): break
        time.sleep(.01)
    else:raise AssertionError('Play failed to launch the packaged HD50d game in the right folder')

with tempfile.TemporaryDirectory(prefix="hd49-setup-") as temp:
    root=Path(temp)
    target=root/"My Game β / folder's & spaces"
    target.mkdir(parents=True)
    exe=target/'ogre-install'
    shutil.copy2(program,exe)
    marker=target/'play-target'
    game=target/'ogre-hd50d'
    game.write_text('#!/bin/sh\n[ "$1" = "--data" ] || exit 2\nprintf "%s\\n" "$2" > "$2/play-target"\n')
    game.chmod(0o700)
    (target/'ogre').write_text('This older executable must not be started.')
    other=root/'other working directory'
    other.mkdir()
    rom=other/'My Backup Ü (USA).smc'
    rom.write_bytes(raw)
    case=other/'other.sfc'
    case.write_bytes(raw[:64])
    data=target/'data'
    base=data/'base'
    user=target/'user'
    stale=other/'ogre.sfc'
    stale.write_bytes(raw)
    assert b'window' in run('--setup',rom,ok=False,hook={'SDL_VIDEODRIVER':'missing-driver'})
    assert b'window' in run(ok=False,hook={'SDL_VIDEODRIVER':'missing-driver'})
    run('--dest',target,ok=False)
    run('--prepare','--dest',target,ok=False)
    assert not data.exists()
    for bad in (case,other,other/'missing',root/'zero'):
        if bad.name=='zero':bad.touch()
        run(bad,ok=False)
        assert not data.exists()
    for offset in (0x7fc0,10000):
        c=bytearray(raw)
        c[offset]^=1
        case.write_bytes(c)
        run(case,ok=False)
        assert not data.exists()
    print('PASS 10 refused inputs or indeterminate launches. No auto-install or directory writes.')
    hints={'OGRE_INSTALL_DROP':str(rom),'OGRE_INSTALL_SHOT':str(root/'gui')}
    verify_play('--setup',hook=hints)
    assert all((root/f'gui-{view}.png').is_file() for view in ['idle','busy','done'])
    assert (base/'manifest.ini').is_file()
    assert not (other/'data').exists() and (target/'mods').is_dir() and user.is_dir()
    assert b'Already built' in run('--prepare')
    orig=digest(base)
    assert len(orig)>100
    print('PASS GUI simulated drop, idle/progress/success screens, verified data, preferred HD50d Play target, spaces and Unicode, different working directory.')
    verify_play('--setup')
    (user/'ogre.srm').write_bytes(b'Keep existing saves')
    (user/'ogre.state').write_bytes(b'Keep states')
    (target/'mods'/'test').write_bytes(b'Keep mods')
    for folder in ['base.tmp','base.old','.hd49-stage-1']:
        x=data/folder
        x.mkdir()
        (x/'file').write_bytes(b'Keep this file')
    # Earlier interrupted installs and unrelated folders must remain untouched.
    keep={f:f.read_bytes() for f in (user/'ogre.srm',user/'ogre.state',target/'mods/test',
             data/'base.tmp/file',data/'base.old/file',data/'.hd49-stage-1/file')}
    old=base/'extra file'
    old.write_text('User additions')
    with_extra=digest(base)
    run(case,ok=False)
    assert digest(base)==with_extra
    for lock in (user/'.hd49.lock',data/'.hd49-install.lock'):
        with lock.open('a') as f:
            fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB)
            assert b'Close ' in run(rom,ok=False)
        assert digest(base)==with_extra
    print('PASS Already-installed Play. Invalid reinstall and two live lock conflicts preserved every file.')
    # Abort after writing and before swapping, then force a rename failure.
    if fault:
        for mode in ('verify','publish'):
            run(rom,target,mode,app=fault)
            assert digest(base)==with_extra
            assert not (data/'base.previous').exists()
        print('PASS Invalid staged pack and publish failure both kept the original pack accessible.')
    # Successful reinstall on explicit user action stores the complete old data.
    verify_play('--setup',rom,hook={'OGRE_INSTALL_DROP':str(case)})
    assert digest(data/'base.previous')==with_extra and digest(base)==orig
    bad=base/'manifest.ini'
    bad.write_text('incomplete')
    run('--prepare',ok=False)
    before=digest(base)
    run('--prepare',rom)
    assert digest(data/'base.previous.2')==before and digest(base)==orig
    assert all(x.read_bytes()==y for x,y in keep.items())
    assert source.read_bytes()==raw and rom.read_bytes()==raw and stale.read_bytes()==raw
    print('PASS Explicit GUI file, valid reinstall and damaged-pack repair. Both previous packs, saves, mods and original files preserved.')
    for blocker in ['user','mods','data','data/base']:
        here=root/f"blocked-{blocker.replace('/','_')}"
        x=here/blocker
        x.parent.mkdir(parents=True)
        x.write_text('block')
        run(rom,'--dest',here,ok=False)
        assert x.read_text()=='block' and not (here/'data/base/manifest.ini').exists()
    here=root/'readonly'
    here.mkdir()
    here.chmod(0o555)
    try:
        if os.getuid()!=0:
            run(rom,'--dest',here,ok=False)
            assert not list(here.iterdir())
            print('PASS Read-only installation refused with no files added.')
    finally: here.chmod(0o755)
    run(rom,'--dest','x'*1200,ok=False)
    print('PASS File collisions in all four target folders, excessive path length and no stray writes.')
    clean=root/'explicit console'
    run('--no-gui','--dest',clean)
    assert digest(clean/'data/base')==orig
    print('PASS Only explicit console mode searched the working directory for ogre.sfc.')
