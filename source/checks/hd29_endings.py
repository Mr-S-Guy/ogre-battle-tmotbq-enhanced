#!/usr/bin/env python3
"""Exercise the original ending selector. Uses temporary in-memory inputs, no saved changes."""
import re, subprocess, sys, tempfile
exe,install,state=sys.argv[1:]
# Expected ending, stage, alignment, reputation, charisma, sprite, items, classes.
key=[186,187,7]
cases=[
 (0,24,60,65,50,0,list(range(186,200))+[7],[103,99]),
 (1,24,60,65,50,0,key,[]),
 (2,24,60,65,50,1,key,[]),
 (3,24,60,65,50,0,[],[103]),
 (4,24,60,65,50,1,[],[99]),
 (5,24,60,65,50,0,[],[]),
 (6,24,60,65,50,1,[],[]),
 (7,24,60,64,50,1,[],[99]),
 (8,24,0,50,50,1,[],[]),
 (9,24,0,49,50,1,[],[125]),
 (10,24,0,49,50,0,[],[]),
 (11,24,0,49,49,0,[],[]),
 (12,29,60,65,50,1,[],[])]
with tempfile.TemporaryDirectory() as user:
    for n,stage,ali,rep,cha,sprite,items,classes in cases:
        cmd=[exe,'--data',install,'--user',user,'--no-sram','--no-mods','--interp',
             '--headless','12','--load-state',state,'--call','2:05:B932']
        pokes=[(0x15fc,stage),(0xc1a,ali),(0x157c,rep),(0xf42c,cha),(0xf620,sprite)]
        pokes+=[(0x157e+2*k,256+i) for k,i in enumerate(items)]
        pokes+=[(0x7ba+90+k,0x7f00+i) for k,i in enumerate(classes)]
        for address,value in pokes:
            cmd+=['--poke16',f'1:{address:X}={value}']
        result=subprocess.run(cmd,check=True,capture_output=True,text=True,timeout=120)
        m=re.search(r'call-ret A=([0-9A-F]+)',result.stderr)
        assert m and int(m[1],16)&255==n,(n,result.stderr[-250:])
        print('PASS ending selector',n)
