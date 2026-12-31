"""Linux integration checks. Supply program, installer and local game dir. Never use a live profile."""
from pathlib import Path
import os,signal,shutil,subprocess,sys,tempfile,time
if os.getuid()==0:raise SystemExit("Run the read-only tests as a standard user.")
program,installer,game=map(lambda x:Path(x).resolve(),sys.argv[1:4])
env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',SDL_RENDER_DRIVER='software')
for key in list(env):
 if key.startswith('OGRE_INSTALL_'):del env[key]
def check(condition,comment):
 assert condition,comment
 print("PASS",comment,flush=True)
def run(args,expected,profile=None,data=None):
 cmd=[exe,'--data',data or game,'--user',profile or prof,*args]
 r=subprocess.run(cmd,cwd=root,capture_output=True,env=env,timeout=40)
 assert r.returncode==expected,(r.returncode,r.stderr[:250],cmd)
 return (r.stderr+r.stdout).decode('utf-8','replace')
def text(p):
 return p.read_text() if p.exists() else ''
def start(profile,*args):
 p=subprocess.Popen([exe,'--data',game,'--user',profile,'--no-mods',*args],cwd=root,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
 log=profile/'hd-session.log'
 t=time.monotonic()
 while time.monotonic()-t<40:
    s=text(log)
    if p.poll()!=None:raise AssertionError((p.returncode,p.stdout.read()))
    if 'Hardware check passed' in s and 'END ' not in s and 'FATAL' not in s:break
    time.sleep(.04)
 else:
    p.kill();raise AssertionError(text(log))
 time.sleep(.2)
 return p
def stop(p,sig=signal.SIGTERM):
 p.send_signal(sig)
 out=p.communicate(timeout=30)[0]
 assert p.returncode=={signal.SIGTERM:0,signal.SIGABRT:134,signal.SIGKILL:-9}[sig],(p.returncode,out[-450:])
def shot(prefix,args=(),drop=None):
 values=dict(env,OGRE_INSTALL_SHOT=str(root/prefix))
 if drop:values['OGRE_INSTALL_DROP']=str(drop)
 p=subprocess.Popen([exe,*args],env=values,cwd=root,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
 for i in range(400):
    if (root/(prefix+('-error.png' if drop or args else '-idle.png'))).exists() or p.poll()!=None:break
    time.sleep(.05)
 if p.poll()==None:p.terminate()
 out=p.communicate(timeout=15)[0]
 assert (root/(prefix+('-error.png' if drop or args else '-idle.png'))).exists(),out
with tempfile.TemporaryDirectory() as t:
 root=Path(t);base=root/'game & installation ñ';base.mkdir()
 exe=base/'ogre-hd50d';setup=base/'ogre-install'
 shutil.copy2(program,exe);shutil.copy2(installer,setup)
 prof=base/'user';log=prof/'hd-session.log';crash=prof/'hd-crash.log'
 wrong=root/'bad -" file.SmC';wrong.write_bytes(b'not a game')
 shot('first')
 shot('bad',drop=wrong)
 shot('forward',[wrong])
 check(not (base/'data/base').exists() and wrong.read_bytes()==b'not a game','First launch opens setup. Invalid input from drop and file association leaves original intact.')
 verify=['--verify-install']
 check('Setup required' in run(verify,1,data=base),'Missing game data has a recovery message.')
 check('verified' in run(verify,0),'Verified the original HD48 install with a clean profile under Unicode and spaces.')
 (base/'data').mkdir()
 local=base/'data/base';shutil.copytree(game/'data/base',local)
 manifest=local/'manifest.ini';source=manifest.read_bytes()
 for bad in [b'',source.replace(b'ACFDB7B8',b'01020304'),source.replace(b'1572864',b'4294967295')]:
    manifest.write_bytes(bad);assert 'Check game data' in run(verify,1,data=base)
 manifest.write_bytes(source)
 block=next(f for f in sorted((local/'code').glob('*.bin')) if f.stat().st_size>25)
 old=block.read_bytes();block.unlink()
 assert 'missing pack file' in run(verify,1,data=base)
 block.write_bytes(bytes([old[0]^32])+old[1:])
 assert 'checksum' in run(verify,1,data=base)
 block.write_bytes(old)
 check('verified' in run(verify,0,data=base),'Malformed manifest, wrong revision or size, missing chunk and same-length corruption all rejected. Repaired data accepted.')
 for item in [prof,base]:
    item.chmod(0o555)
    try:
       r=run([],1,profile=prof if item==prof else item/'other_user')
       assert 'Cannot open save folder' in r and 'writable' in r
    finally:item.chmod(0o755)
 check(not (prof/'ogre.srm').exists(),'Blocked startup on both existing read-only and uncreatable profiles before gameplay.')
 shadow=root/'sentinel';shadow.write_bytes(b'preserve')
 for leaf in ('ogre.srm','ogre.srm.mods','ogre.srm.names','ogre.state','ogre.state.1','ogre.state.4','hd-settings.ini'):
    f=prof/leaf
    f.write_bytes(b'keep');f.chmod(0o444)
    assert 'Cannot update' in run([],1) and f.read_bytes()==b'keep'
    f.unlink()
    f.symlink_to(shadow)
    assert 'Cannot update' in run([],1) and shadow.read_bytes()==b'preserve'
    f.unlink()
 check(True,'14 read-only and linked write targets rejected. Originals unchanged.')
 srm=prof/'ogre.srm';srm.write_bytes(b'bad')
 assert 'Cannot open campaign' in run([],1) and srm.read_bytes()==b'bad'
 srm.unlink()
 check('Choose one mode' in run(['--safe-mode','--reset-settings'],1),'Invalid campaign preserved. Conflicting startup options refused.')
 p=start(prof)
 try:
    check('First launch' in text(log) and 'verified' in text(log),'First successful hardware and data check recorded.')
    before=log.read_bytes()
    link=root/'same folder';link.symlink_to(prof,True)
    assert 'in use' in run([],1,profile=prof)
    assert 'must be a regular folder' in run([],1,profile=link)
    check(before==log.read_bytes(),'A second game was blocked by direct and alternate paths without replacing the active log.')
    q=start(root/'other');stop(q)
    check(p.poll()==None,'A different profile can play concurrently.')
 finally:stop(p)
 assert srm.stat().st_size==8192 and 'END status=0' in text(log)
 assert not crash.exists()
 p=start(prof);stop(p,signal.SIGABRT)
 assert 'FATAL frame=' in text(log)
 time.sleep(.05)
 p=start(prof);stop(p)
 check('FATAL frame=' in text(crash) and ' #6' in text(crash) and 'Startup check' in text(log),'Injected process abort. Lock released and fault record preserved on restart.')
 p=start(prof);stop(p,signal.SIGKILL)
 p=start(prof);stop(p)
 check('unexpectedly' in text(log) and 'Hardware check passed' in text(crash) and 'END ' not in text(crash),'Abrupt process termination detected and lock recovered with no manual cleanup.')
 saved=crash.read_bytes()
 p=start(prof);stop(p)
 check(crash.read_bytes()==saved and str(root) not in text(log)+text(crash),'Clean relaunch preserves the previous abnormal session. No test profile path in diagnostics.')
 check(not list(prof.glob('.check-*')),'No write probes left behind.')
 print('PASS HD49 startup suite')
