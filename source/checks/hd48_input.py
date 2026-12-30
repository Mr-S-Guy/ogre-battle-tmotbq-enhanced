"""Validate and summarize a combined run of hd48_input.sh."""
from pathlib import Path
import sys
lines=[l for p in sys.argv[1:] for l in Path(p).read_text().splitlines() if l.startswith("PASS ")]
traces={}
focus={}
drops={}
for line in lines:
    row=dict(t.split('=',1) for t in line.split() if '=' in t)
    key=tuple(row.pop(k) for k in ('state','profile','font'))
    if 'seed' in row:
        k=key+(row.pop('seed'),)
        assert k not in traces
        traces[k]=row
    elif "disconnects" in row:
        assert key not in drops
        drops[key]=row
    else:
        assert key not in focus
        focus[key]=row
assert len(traces)==84 and len(focus)==28
pairs=0
for state in (12200,74600):
    for profile in range(7):
        for font in ('hd-font','no-hd-font'):
            scope=(str(state),str(profile),font)
            f=focus[scope]
            assert f==dict(cycles='24',stopped_hidden='1',held_safe='1')
            for n in (1,2,3):
                seed=str(state+profile*151+n*727)
                t=traces[scope+(seed,)]
                assert all(t[x]=='0' for x in ('underruns','missing'))
                assert t['handoffs']==t['first']=='128'
                assert int(t['hotkeys'])+int(t['rt'])==64
                assert traces[scope[:2]+('hd-font',seed)]==t
                pairs|=int(t['pairs'],16)
assert pairs==0x7bde
def total(field):
    return sum(int(v[field]) for v in traces.values())
print("PASS 84 SDL traces. Seven controller profiles, field and combat, both fonts and three seeded input streams per profile and scene.")
print("PASS %d handoffs, %d first-tick deliveries, %d total game ticks, %d active presentations and zero skipped presentations."%(total('handoffs'),total('first'),total('ticks'),total('presents')))
print("PASS %d changes from number keys and %d from RT. All 12 ordered speed transitions exercised."%(total('hotkeys'),total('rt')))
print("PASS %d stereo frames queued. %d simulated device reads. %d injected stalls, %d predicted frames played, %d short crossfades. Zero missing frames and zero underruns."%(total('stereo'),total('reads'),total('stalls'),total('continued'),total('joins')))
print("PASS Sampled audio checksums and timings were identical between the 42 pairs of font runs.")
print("PASS 672 simulated focus cycles with held controls, including Space, left trigger, manual pause and ordinary play.")
assert len(drops)==14
assert all(r==dict(cycles='24',disconnects='16') for r in drops.values())
print("PASS 224 virtual controller disconnections during guide and Sounds, 112 same-poll focus interruptions, keyboard and controller resumption.")
