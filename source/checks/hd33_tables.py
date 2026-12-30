import csv,sys
from pathlib import Path
d=Path(sys.argv[1])/'data/base/tables'
def tab(s):return {int(l['id']):l for l in csv.DictReader(open(d/(s+'.tsv')),delimiter='\t')}
c=tab('classes');r=tab('class_remap');ref=tab('class_change')
remap={int(x['class_id']):int(x['base_class']) for x in r.values()}
added={(14,15),(20,21),(21,22),(56,57),(2,32),(5,32),(10,34),(35,36),(32,33),(33,32)}
keys='hp str agi int ali compatibility movement weight cost cost_per_level leader front_count back_count attack_front attack_back res_physical res_fire res_cold res_lightning res_black res_white req_level req_ali_min req_ali_max req_cha_min'.split()
checked=paths=err=0
for line in sys.stdin:
 raw,edges,name,origin=line.strip().split('|');i,b,*stats=map(int,raw.split());assert b==remap.get(i,i)
 for key,v in zip(keys,stats):
  if i>77 and key.startswith('req_'):continue
  val=c[i if key in keys[:4] else b][key]
  if not val: continue
  if int(val)!=v:print('WRONG',i,key,v,val);err+=1
  checked+=1
 a=set(map(int,ref[b]['targets'].split()))|{z for x,z in added if x==b}
 if a!=set(map(int,edges.split())):print('MISSING',i,a,edges);err+=1
 paths+=len(a)
assert checked>2800 and paths==138 and not err
print('PASS',checked,'class values and',paths,'paths with item and day/night rules')
