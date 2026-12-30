"""Compare HD41 input logs after running hd41_input.sh on each build.

The virtual clock measures frontend pacing only. It excludes CPU execution,
GPU timing, OS scheduling, physical controller polling and display latency.
"""
import sys
from pathlib import Path
from statistics import mean

first,second=map(Path,sys.argv[1:])
files=[f'{f}-{font}.txt' for f in ('12200','74600') for font in ('hd-font','no-hd-font')]
def read(file):
    lines=file.read_text().splitlines()
    assert any('first_tick_hits=160' in line and 'extra_input_batches=0' in line and 'poll_to_tick_sleeps=0' in line for line in lines)
    assert any('presents=161 ticks=395' in line for line in lines)
    rows=[line.split()[1:] for line in lines if line.startswith('TRACE ')]
    assert len(rows)==160 and [int(x[0]) for x in rows]==list(range(160))
    return rows

def p95(samples):
    return sorted(samples)[(len(samples)*95-1)//100]
all_wait,all_later=[],[]
for name in files:
    left,right=read(first/name),read(second/name)
    wait,later=[],[]
    for a,b in zip(left,right):
        assert a[:3]==b[:3], f'{name} at marker {a[0]} changed batch or tick'
        assert a[4:]==b[4:], f'{name} at marker {a[0]} changed sampled game memory or center pixels'
        wait.append(int(a[3]))
        later.append(int(b[3]))
    all_wait+=wait
    all_later+=later
    delta=[b-a for a,b in zip(wait,later)]
    print(f'{name} 160 dispatches, identical batch sequence and sample hashes. '
          f'Planned wait in us, baseline -> candidate, '
          f'mean {mean(wait):.2f} -> {mean(later):.2f}, '
          f'p95 {p95(wait)} -> {p95(later)}, peak {max(wait)} -> {max(later)}, '
          f'(+/=/-) {sum(d>0 for d in delta)}/{delta.count(0)}/{sum(d<0 for d in delta)}.')
    assert p95(later)<=p95(wait) and max(later)<=max(wait)
print(f'PASS {len(all_wait)} input markers. Mean scheduled wait (us): {mean(all_wait):.2f} -> {mean(all_later):.2f}.')
print('Simulated pacing time excludes CPU work, driver, display and device latency.')
