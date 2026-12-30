"""Check the field guide against native arithmetic from a tutorial save.
All test mutations stay inside a disposable headless run."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys,subprocess,re
exe, game, state=sys.argv[1:]
def call(routine,values):
    args=[exe,'--data',game,'--headless','1','--no-mods','--no-sram','--user',str(out/'user'),
          '--load-state',state,'--call','0:'+routine,'--dump-wram',str(out/'result')]
    for address,value in values:
        args+=['--poke16','0:%x=%d'%(address,value)]
    log=subprocess.run(args,text=True,capture_output=True,check=True,timeout=45).stderr
    return (out/'result').read_bytes(),log
with TemporaryDirectory() as path:
    out=Path(path)
    # Each of the five members is assigned an ALI. A Fighter leader
    # uses compatibility 50. The sum's high byte can redirect later reads.
    for ali in (1,5,15,25,45,50,64,65,75,85,96,100):
        r,_=call('05:8743:0',[(0x1bfd,45+50*256),(0x85a,1+24*256)]+
                 [(0xc1a+i,ali*257) for i in (0,2,4)])
        total=0
        for member in r[0xe81:0xe86]:
            total+=r[0xc1a+(total&0xff00)+member]
        assert r[0x157c]==50+int((total//5-45)/20)
    # Zeltenia (45 morale, 70 compatibility) and a Knight leader (55).
    for values,change in [((81,90,74),1),((81,50,49),0),((81,12,12),-1)]:
        a,b,c=values
        r,_=call('05:8743:0',[(0x1bfd,45+70*256),(0x85a,2+24*256),
                              (0xe81,256),(0xe83,0xff02),(0xe85,0xffff),(0xc1a,a+256*b),(0xc1c,c)])
        assert r[0x157c]==50+change
    assert call('05:8743:a',[])[0][0x157c]==45
    for day,bonus in [(0,5),(4,3),(9,5)]:
        _,log=call('05:a78a',[(0x1655,3),(0x1657,day)])
        assert int(re.search('call-ret A=([0-9A-F]{4})',log).group(1),16)%256==bonus
    for gap in (-50,-21,-20,-11,-10,-1,0,1,9,10,19,20,29,30,50):
        r,_=call('04:d61b:01',[(0xf936,0),(0xf977,255),(0x0e81,256),(0x085a,257),
                         (0xf148,8*257),(0x0c1a,50+gap),(0xcb,4)])
        assert r[0xc1a]==max(0,min(100,50+gap+max(-3,min(3,gap//10))))
    print('PASS 34 native scoring cases, including the three liberation examples and all ALI boundaries')
