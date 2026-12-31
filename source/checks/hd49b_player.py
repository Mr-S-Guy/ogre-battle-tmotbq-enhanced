"""Production setup and game smoke checks. Use isolated profile directories."""
import os,sys,subprocess,hashlib,shutil,tempfile,fcntl
from pathlib import Path
dist=Path(sys.argv[1]).resolve()
rom=Path(sys.argv[2]).absolute()
assert rom.stat().st_size in (1572864,1573376)
original=rom.read_bytes()
raw=original[-1572864:]
assert hashlib.sha256(raw).hexdigest()=='b766c26498d0afd63f44aefdef42642d2483b54f18d2b81a4f1d67a57f641044' 
def run(ok,exe,*args):
 global count
 p=subprocess.run([exe,*args],cwd=empty,env=env,capture_output=True,timeout=15)
 assert p.returncode==(0 if ok else 1),(p.returncode,exe.name,args,p.stderr[-500:])
 count+=1
 return p.stdout+p.stderr
count=0
with tempfile.TemporaryDirectory() as tmp:
 root=Path(tmp)
 install=root/'Ogre Battle Ω  49b';shutil.copytree(dist,install)
 empty=root/'outside';empty.mkdir()
 game=install/'ogre-hd50d'; setup=install/'ogre-install'
 env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',SDL_RENDER_DRIVER='software',
          HOME=str(empty),OGRE_INSTALL_DEST=str(empty),OGRE_INSTALL_DROP=str(rom),
          OGRE_INSTALL_SHOT=str(empty/'shot'),OGRE_INSTALL_PLAY='1')
 def ls():return sorted(f.name for f in install.iterdir())
 orig=ls()
 for app,opts in [(game,['--headless','--data','--user','--trace-call','--dump-wram','--poke16','--cov','--wav','--shot','--force-class','--load-state']), (setup,['--dest','--prepare','--no-gui'])]:
    for op in opts:run(False,app,op)
 assert ls()==orig and not list(empty.iterdir())
 print('PASS developer switches rejected with no new files')
 for name,payload in [('empty',b''),('small',bytes(1234)),('short',raw[:-1]),('extra',raw+b'!'),('wrong',raw[:-1]+bytes([raw[-1]^1])),('other',bytes(len(raw)))]:
    f=root/(name+'.sfc');f.write_bytes(payload)
    run(False,setup,'--no-gui',f);assert f.read_bytes()==payload and ls()==orig
 run(False,setup,'--no-gui',empty)
 print('PASS invalid file, size, directory and wrong game checks')
 for name in ['user','mods','data','data/base']:
    l=install/name;l.parent.mkdir(exist_ok=True);l.symlink_to(empty, target_is_directory=True)
    run(False,setup,'--no-gui',rom)
    if name=='user':run(False,game,'--verify-install')
    assert not list(empty.iterdir()) and l.is_symlink()
    l.unlink()
 if (install/'data').exists():(install/'data').rmdir()
 print('PASS links in setup destinations and game profile blocked')
 f=root/'My game header.smc';f.write_bytes(bytes(512)+raw)
 run(True,setup,'--no-gui',f)
 assert f.read_bytes()==bytes(512)+raw
 assert b'verified' in run(True,game,'--verify-install')
 assert not list(empty.iterdir())
 user=install/'user'
 base=install/'data/base'
 with (user/'.hd49.lock').open('r+') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
    run(False,setup,'--no-gui',rom)
    run(False,game,'--verify-install')
    assert not (install/'data/base.previous').exists()
 print('PASS header, profile verification and concurrent access checks')
 for name in ['ogre.state','ogre.srm','hd-settings.ini']:
    f=user/name
    assert not f.exists()
    f.symlink_to(empty/'other')
    run(False,game,'--verify-install')
    assert f.is_symlink();f.unlink()
 for name in ['data','data/base','data/base/manifest.ini','data/base/code','data/base/tables','data/base/code/000000.bin','data/base/tables/classes.tsv']:
    f=install/name; orig=f.with_name('real');f.rename(orig);f.symlink_to(orig)
    run(False,game,'--verify-install'); f.unlink();orig.rename(f)
 f=base/'manifest.ini';info=f.read_bytes()
 f.write_bytes(info.replace(b'code/000000.bin',b'code/008000.bin',1))
 run(False,game,'--verify-install'); f.write_bytes(info)
 f=base/'code/000000.bin';data=f.read_bytes();f.write_bytes(data[:-1]+bytes([data[-1]^1]))
 run(False,game,'--verify-install');f.write_bytes(data)
 assert b'verified' in run(True,game,'--verify-install')
 print('PASS layered file, manifest and installed data checks. Restoration verified.')
 f=user/'existing';f.write_text('kept')
 unheadered=root/'standard.sfc';unheadered.write_bytes(raw)
 run(True,setup,'--no-gui',unheadered)
 assert (install/'data/base.previous/manifest.ini').read_bytes()==info and f.read_text()=='kept'
 assert b'verified' in run(True,game,'--verify-install')
 assert not any((x.stat().st_mode&0o077) for x in (install/'data').rglob('*'))
 assert not list(empty.iterdir()) and rom.read_bytes()==original
 print('PASS headerless reinstall, prior data preserved, private permissions, no environment redirection')
 print('Total successful process checks',count)
