"""Check center and simulation hashes per tick. Keep edge candidates available for review."""
import sys
import csv
from collections import defaultdict
from itertools import zip_longest

def compare(ref, trial, out):
    cases = defaultdict(lambda: [0]*9)
    widths = {}
    for a,b in zip_longest(ref,trial):
        if not a or not b or a.split()[:4]!=b.split()[:4]:
            raise SystemExit(f'Frame mismatch {a!r} {b!r}')
        old = a.split()
        label,i,center,ram,sides,w,left,right,rows,cl,cr,fl,fr,kind=b.split()
        if rows!='224' or old[8]!=rows:
            raise SystemExit(f'Incomplete desk in {label} tick {i}')
        r=cases[label]
        if int(i)!=r[0]+1:
            raise SystemExit(f'Tick order in {label} at tick {i}')
        r[0]+=1
        r[1]+=widths.get(label,w)!=w
        widths[label]=w
        r[2]+=int(w)>0
        r[3]+=int(old[4]!=sides)
        r[4]+=int(left)>0
        r[5]+=int(right)>0
        r[6]+=int(cl)+int(cr)
        r[7]+=int(fl)+int(fr)
        r[8]+=int((int(fl)+int(fr))>0)
    writer=csv.writer(out)
    writer.writerow(['Case','Frames','Width switches','Wide frames','Different side buffers',
        'Left effect frames','Right effect frames','Joined rows','Review rows','Review frames'])
    writer.writerows([k,*v] for k,v in sorted(cases.items()))
    if not cases or any(v[1]==0 for v in cases.values()):
        raise SystemExit('No width changes')
    totals=list(map(sum,zip(*cases.values())))
    print('PASS',len(cases),'cases,',totals[0],'frames matched in center and WRAM,',totals[1],'width changes.')
    print(totals[2],'wide frames,',totals[0]-totals[2],'original-width frames,',totals[3],'side buffers changed.')
    print(totals[6],'joined rows,',totals[7],'additional candidate rows on',totals[8],'frames for visual review.')

if __name__=='__main__':
    with open(sys.argv[1]) as ref, open(sys.argv[2]) as trial, open(sys.argv[3],'w',newline='') as out:
        compare(ref,trial,out)
