"""Independent, full-render diagnosis for buy_shop28. Run hd40_shop.sh."""
from pathlib import Path
import collections
import os
import sys
import tempfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tests'))
from mouse_pad import exe,inst,PAD,SOUND,STAGE_BUSY,wram_diff,mouse,pad,run,army_route

COUNT=3200
END=1350
DIFF=(0xfd9,0xfda,0xfdb,0xfde,0xfdf)
IGNORE=SOUND+PAD+(0xab,)+STAGE_BUSY+tuple(range(0x20))+(0x6f,0x73,0x106,0x11a,0x11b,0x11e,0x11f,0x165f)
def step(t,k,x,y,hover=False):
    return t,k,[(t,x,y,'h')] if hover else [(t-20,x,y,'h'),(t,x,y,'')]
steps=[step(50,'A',128,112),step(150,'A',118,121),step(250,'RIGHT',119,118,True),
       step(350,'RIGHT',135,118,True),step(450,'A',135,118)]
steps.extend(step(700-40*(5-i),'DOWN',128,24+16*(i+1),True) for i in range(1,5))
steps.extend([step(700,'A',128,104),step(850,'A',66,176),step(1000,'A',64,190),step(1200,'A',128,100)])
shots=[t-10 for t,_,_ in steps]+[END-1]
# Then close the list, reopen Buy, buy one HEAL, and return to play.
follow=[f'{t} {t+2} {k}' for t,k in zip((1450,1549,1799,1949,2099,2299,2450,2550),'BAAAAABB')]
pokes=[f'5:{0x1c25+2*i:04X}=28' for i in range(5)]
def receipt(w,money,contents):
    assert int.from_bytes(w[0x1578:0x157b],'little')==money
    assert w[0x157e:0x157e+126]==bytes(contents).ljust(126,bytes(1))

def play(tag,mode='mouse',buy=450,swap=None):
    path=Path(out)/tag
    clicks=mouse(steps) if mode=='mouse' else []
    script=pad(steps) if mode=='pad' else []
    if clicks:clicks[clicks.index("450:135,118")]=f'{buy}:135,118'
    if script:assert buy==449 and script[4]=='449 451 A'
    os.environ['SHOP_PROBE']=str(path)
    if swap is None:os.environ.pop('SHOP_ALTERNATE',None)
    else:
        change=path.with_suffix('.alternate')
        change.write_bytes(bytes(swap[i] for i in DIFF))
        os.environ['SHOP_ALTERNATE']=str(change)
    w,srm,png=run(out,COUNT,state=start,pokes=pokes,clicks=clicks,script=script+follow)
    log=[x.split() for x in path.with_suffix('.frames').read_text().splitlines()]
    original=path.with_suffix('.dump').read_bytes()
    assert len(log)==COUNT and len(original)==len(w)==0x20000 and png
    assert all(int(v[0])==j for j,v in enumerate(log))
    receipt(original,264000,[1,2,2,2,182,1])
    receipt(w,263300,[1,2,2,2,182,1,166,1])
    assert log[-1][2]=='0'  # GUIDE_PLAY
    print('PASS',tag,'two receipts, 63 bag entries per receipt, return to map',flush=True)
    return log,original,w,srm,png

def transfers(tag):
    writes=collections.defaultdict(list)
    touched=[]
    refreshed=set()
    for line in (Path(out)/(tag+'.access')).read_text().splitlines():
        f,write,addr,val,bank,pc=map(int,line.split())
        if addr>=0xfd9:
            touched.append((f,write))
            if f>457:
                if write:refreshed.add(addr)
                else:assert addr in refreshed,(tag,f,addr,"stale read")
        if write and 455<=f<=457:
            assert bank==0 and pc in (0xa059,0xa05f,0xa063,0xa067,0xa09e)
            writes[f].append((addr,val))
    commands=[]
    lengths=[]
    for tick in (455,456,457):
        block=writes[tick]
        packed=dict(block)
        assert len(packed)==len(block) and len(block)%8==0
        data=bytes(packed[0xf99+i] for i in range(len(block)))
        lengths.append(len(data)//8)
        commands.extend(data[i:i+8] for i in range(0,len(data),8))
    print('Graphics queue',tag,'transfer counts',lengths,'last access to slot 9',max(touched) if touched else 'unused',flush=True)
    return lengths,commands,touched

def same_without_slot(a,b):
    return all(a[i]==b[i] or i in DIFF for i in range(len(a))) and len(a)==len(b)

with tempfile.TemporaryDirectory() as out:
    start=army_route.build_start(exe,inst,out)
    m=play('mouse')
    p=play('pad','pad',449)
    s=play('synchronized','mouse',449)
    assert wram_diff(m[1],p[1],IGNORE)==[f'{i:X}' for i in DIFF]
    assert not wram_diff(s[1],p[1],IGNORE)
    assert all(m[0][i][4]==p[0][i][4]==s[0][i][4] for i in shots)
    print('PASS original five-byte distinction reproduced. Synchronized buy passes strict WRAM. All 14 requested pictures match.',flush=True)
    for i in range(COUNT):
        # Currency, battery memory and all 63 bag slots at every tick.
        for k in (1,6,7):
            assert m[0][i][k]==p[0][i][k]==s[0][i][k],(i,k)
    print('PASS money, SRAM and inventory match across all',COUNT,'frames',flush=True)
    ml,mc,mt=transfers('mouse')
    pl,pc,pt=transfers('pad')
    assert ml==[8,8,8] and pl==[8,9,7] and mc==pc and len(mc)==24
    assert not mt and pt.count((456,1))==8 and pt.count((457,0))==10
    assert pt[:18]==[(456,1)]*8+[(457,0)]*10
    assert all(f>END for f,w in pt[18:])
    assert pt[18:]==[(1556,1)]*8+[(1557,0)]*10
    print('PASS next pad purchase replaced all eight bytes at tick 1556 before reading slot 9 at 1557.',flush=True)
    assert pc[16]==bytes.fromhex('0080117fc0488000')
    assert m[0][457][5]!=p[0][457][5] and m[0][458][5]==p[0][458][5]
    assert m[0][458][4]!=p[0][458][4] and m[0][459][4]==p[0][459][4]
    print('PASS identical ordered 24 graphics commands. One 128-byte command moved across ticks. VRAM reunited by 458, display by 459.',flush=True)
    for tag,mode,when,original,other in [('mouse-control','mouse',450,m,p),('pad-control','pad',449,p,m)]:
        control=play(tag,mode,when,other[1])
        a,b=original[0],control[0]
        # Direct memory control against observation wrappers. Everything
        # matches before the change. Afterward compare clock and checksums
        # of every tracked field, including all remaining WRAM positions.
        assert a[:END+1]==b[:END+1] and control[1]==original[1]
        assert all(x[:11]==y[:11] for x,y in zip(a[END+1:],b[END+1:]))
        assert same_without_slot(original[2],control[2]) and original[3:]==control[3:]
        # A subsequent purchase may use the ninth queue entry. Require
        # exact full WRAM and slot signatures from the first rewrite on.
        boundary=1556 if mode=='pad' else COUNT
        assert all(a[i][12]!=b[i][12] for i in range(END+1,boundary))
        assert a[boundary:]==b[boundary:]
        if mode=='pad':assert original[2]==control[2]
    print('PASS only the five bytes were changed after the original endpoint. Both controls preserved every monitored post-buy display, clock, VRAM, SRAM and remaining WRAM checksum across 1,849 more ticks each.')
