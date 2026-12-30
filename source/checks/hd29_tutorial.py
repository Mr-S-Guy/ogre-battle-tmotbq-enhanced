#!/usr/bin/env python3
"""From startup through the first boss, slot 1 and the second battlefield, with clicks only."""
import re, subprocess, sys, tempfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import stage_route
exe, install=sys.argv[1:]
with tempfile.TemporaryDirectory() as d:
    out=Path(d)
    cmd=[exe,'--data',install,'--user',str(out/'u'),'--headless','84001','--no-mods','--no-sram',
         '--dump-wram',str(out/'wram'),'--save-state','84000:'+str(out/'next.state')]
    for click in stage_route.hd_tutorial():
        cmd+=['--click',click]
    for _,address,_ in stage_route.CHECKPOINTS:
        cmd+=['--trace-call',address]
    ret=subprocess.run(cmd,text=True,capture_output=True,check=True,timeout=1800)
    for (_,address,_),required in zip(stage_route.CHECKPOINTS,[3,4,1,1]):
        events=re.findall('call '+address+r' frame (\d+)',ret.stderr)
        print(address,'frames',*events)
        assert len(events)>=required
    wram=(out/'wram').read_bytes()
    state=(out/'next.state').read_bytes()
    sram=state.index(wram)+len(wram)
    assert state[sram+2:sram+4]==bytes.fromhex('a7 0a')
    assert wram[0x1723] and wram[0x15fc]==1
    assert all(wram[0x8f15:0x8f1e])
    print('PASS 84001 continuous frames from startup. Tutorial events, fight, stage clear, slot 1 and next battlefield.')
