#!/usr/bin/env python3
from pathlib import Path
import os,sys
root=Path(sys.argv[1])
frames=0;runs=0;failed=[]
def report(ok,*info):
    if not ok:failed.append(info)
for scene in os.getenv('SCENES','Field World Edit Combat Intro Ending Credits').split():
    for guide in os.getenv('GUIDES','0 1').split():
        paths=[]
        for reference in range(2):
            log=root/f"{scene}-{reference}-{guide}.log"
            if not log.exists(): failed.append((scene,reference,guide,'missing'));continue
            lines=[a.split() for a in log.read_text().splitlines() if a.startswith("T ")]
            if len(lines)<19: failed.append((scene,reference,guide,'incomplete'));continue
            stamp=f"{scene} {'Space' if int(guide) else 'Esc'} {'always-wide' if reference else 'F8-off-first'}"
            t0=int(lines[0][6]);paths.append(lines);runs+=1
            for t,f in enumerate(lines[:19]):
                ff,tick,w,h,lw,lh,m=map(int,f[5:12])
                expected=0 if t in (8,12,13) or t in (1,2) and not reference else max(0,min(128,(w*224+h)//(2*h)-128))
                report(ff==int(t in (4,13,14)),stamp,t,'F11',ff)
                report((m,lw,lh)==(expected,256+2*expected,224),stamp,t,'layout',m,lw,lh,expected)
                report(tick==t0+min(1,t)+max(0,t-9),stamp,t,'simulation count',tick)
                report(int(f[17])==int(m>0),stamp,t,'side texture upload',f[17])
                if t==18 and scene in ('Combat','Field','World','Edit'):
                    report(tuple(map(int,f[20:23]))==(1,115,96),stamp,t,'click',f[20:23])
                if t==1:
                    if scene=='World':report(int(f[18])==1,stamp,'world fixture')
                    if scene=='Edit':report(int(f[19])==1,stamp,'edit fixture')
                    if scene=='Field':report(int(f[13])==1,stamp,'field fixture')
                frames+=1
        if len(paths)<2:continue
        a,b=paths
        for t in range(3,19):
            report(a[t][14:17]==b[t][14:17],scene,guide,t,'pair differs',a[t][14:17],b[t][14:17])
        for branch in paths:
            for t in (3,5,7,9):
                report(branch[t][14:17]==b[1][14:17],scene,guide,t,'wide frame differs')
            report(branch[8][14]==a[1][14],scene,guide,'narrow frame differs')
print(f'{runs} paths, {frames} presented frames checked, {len(failed)} failures')
for f in failed[:30]: print(*f)
sys.exit(bool(failed))
