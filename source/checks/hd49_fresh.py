"""Launch a fresh copy of a Linux release with an explicit personal game file."""
from pathlib import Path
import tempfile,signal,time,os,shutil,subprocess,sys,hashlib
dist=Path(sys.argv[1]).resolve()
rom=Path(sys.argv[2] if len(sys.argv)>2 else os.environ['INSTALL_TEST_ROM'])
orig=hashlib.sha256(rom.read_bytes()).digest()
env=dict(os.environ,SDL_VIDEODRIVER="dummy",SDL_AUDIODRIVER="dummy",SDL_RENDER_DRIVER="software")
for key in list(env):
 if key.startswith("OGRE_INSTALL_"):del env[key]
def read(p):
 return p.read_text() if p.exists() else ''
def play(cmd,home,expected,setup=False):
 runtime=dict(env)
 if setup:
    runtime.update(OGRE_INSTALL_DROP=str(rom),OGRE_INSTALL_PLAY="1",OGRE_INSTALL_SHOT=str(home/'screen'))
 log=home/'user/hd-session.log'
 with open(home/'runlog','wb') as output:
    p=subprocess.Popen([str(home/cmd)],env=runtime,cwd=home.parent,stdout=output,stderr=output,start_new_session=True)
    try:
        deadline=time.monotonic()+75
        while time.monotonic()<deadline:
            if 'Hardware check passed' in read(log) and 'END status' not in read(log):break
            time.sleep(.05)
        else:raise RuntimeError((read(log),read(home/'runlog')[-320:]))
        assert expected in read(log)
        time.sleep(1)
        os.killpg(p.pid,signal.SIGTERM)
        p.wait(30)
        for _ in range(400):
            if 'END status=0' in read(log):break
            time.sleep(.05)
        assert 'END status=0' in read(log) and not (home/'user/hd-crash.log').exists(),read(log)
    finally:
        try:os.killpg(p.pid,signal.SIGKILL)
        except ProcessLookupError:pass
        p.wait()
with tempfile.TemporaryDirectory() as temp:
 home=Path(temp)/"HD49 game ü 100%"
 shutil.copytree(dist,home)
 assert not (home/'data').exists() and not (home/'user').exists()
 play('start.sh',home,'First launch',True)
 assert (home/'screen-done.png').exists() and (home/'data/base/manifest.ini').exists()
 assert (home/'user/ogre.srm').stat().st_size==8192
 assert not list(home.rglob('*.sfc')) and not list(home.rglob('*.smc'))
 assert orig==hashlib.sha256(rom.read_bytes()).digest()
 print('PASS extracted Linux launcher to actual setup, simulated drop, Play, hardware probe and regular quit. Original source untouched.',flush=True)
 first=(home/'data/base/manifest.ini').stat().st_mtime_ns
 old=(home/'user/ogre.srm').read_bytes()
 play('start.sh',home,'Startup check')
 play('ogre-hd50d',home,'Startup check')
 assert (home/'data/base/manifest.ini').stat().st_mtime_ns==first and old==(home/'user/ogre.srm').read_bytes()
 assert len(list((home/'data').glob('base*')))==1
 assert not list((home/'user').glob('.check-*'))
 print('PASS two later launches without any ROM input, unchanged installation, same native save, separate working directory.')
