"""Drive the SDL test program with disposable states from the supplied installation."""
import os
from pathlib import Path
import re
import subprocess
import sys

src, exe, install, tmp, tester = map(Path, sys.argv[1:])
sys.path.insert(0, str(src / 'tools'))
import army_route as ar

pages = re.findall(r'GUIDE_([A-Z_]+)', (src / 'src/game/guide_page.h').read_text()
                   .split('typedef enum {')[1].split('}')[0])
states = Path(os.getenv('HD25_TEST_STATES', tmp))
common = ['--data', str(install), '--user', str(tmp / 'session'), '--no-sram', '--no-mods']


def scene(base, out, num, clicks=(), buttons='', extra=(), saves=None):
    args = [str(exe), *common, '--headless', str(num+1)]
    if base:
        args += ['--load-state', str(states / (base+'.state')), '--no-hd-font']
    else:
        args += ['--hd-font', '--scale', '2']
    if buttons:
        script = tmp / 'play.txt'
        script.write_text(('5 8 '+buttons if ' ' not in buttons else buttons)+'\n')
        args += ['--script', str(script)]
    for click in clicks:
        args += ['--click', click]
    for frame, key in {**(saves or {}), num:out}.items():
        args += ['--save-state', f'{frame}:{states}/{key}.state']
    subprocess.run(args + list(extra), check=True)


def setup():
    (states / '24').mkdir()
    scene(None, '24/12200', 12200, [c for c in ar.start_clicks() if int(c.split(':')[0]) < 12200],
          saves={1200:'24/1200', 4350:'24/4350', 9450:'24/9450', 10999:'24/10999'})
    steps={85:'trader',290:'shop',400:'amount',950:'items',2440:'sell',3059:'viewmember',3459:'remove',3537:'removeyn',3918:'add',4387:'place',4412:'drop',4959:'class',5037:'classes',5614:'leader',6097:'erase'}
    extra=[]
    for _,a,v in ar.start_pokes():extra+=['--poke16',f'0:{a:X}={v}']
    scene('24/12200','army',6420,clicks=ar.build_route().clicks,extra=extra,saves=steps)
    scene('24/10999','edit',190,['10:109,105'])
    scene('edit','picker',93,['10:71,117'])
    scene('24/10999','world',67,['4:128,100,r'])
    scene('24/10999','wopt',99,['9:128,105'])
    scene('24/10999','wsave',96,['9:145,105'])
    scene('wsave','wslots',80,['10:119,103'])
    scene('24/12200','fmenu',110,['10:128,100,r'])
    scene('24/12200','funit',105,['10:126,108','60:118,120'],saves={43:'fchoice'})
    scene('funit','infounit',80,['10:104,66'])
    scene('24/12200','fdep',125,buttons='L')
    scene('fmenu','deploy',86,['5:86,118,h','25:86,118'])
    scene('fmenu','mopt',70,['5:166,118,h','24:166,118'])
    scene('fmenu','cards',70,['5:136,118,h','24:136,118'])
    scene('funit','move',89,buttons='A')
    scene('move','target',89,buttons='A')
    scene('target','going',96,['15:68,164'])
    scene('going','walking',78,['4:121,119'])
    scene('walking','squad',89,buttons='A')
    scene('squad','submenu',75,buttons='A')
    scene('submenu','view',165,buttons='5 9 RIGHT\n27 31 A')
    scene('24/12200','afk',1180)
    scene('afk','story',810,extra=['--poke16','0:18C5=3860','--poke16','0:18EF=6950'])
    scene('story','battle',330,['5:123,121'])
    scene('battle','command',234,buttons='132 154 A',saves={130:'fight'})
    scene('command','deck',84,buttons='A')
    scene('deck','tarot',104,buttons='A')
    scene('command','plans',90,buttons='5 7 RIGHT\n24 26 A')
    scene('command','retreat',90,buttons='5 7 RIGHT\n22 25 RIGHT\n40 43 A')
    scene('24/4350','opening',2530,[str(int(a)-4351)+':'+b for a,b in (k.split(':',1) for k in ar.start_clicks()) if 4350<int(a)<6880],saves={499:'sex',2260:'qstart'})
    scene('qstart','question',221,buttons='115 121 A')
    scene('24/9450','fan',45)
    scene('24/1200','title',2146)
    scene('question','waitq',90,buttons='A')
    scene('24/12200','after',43,buttons='5 8 START')
    scene('submenu','sqselect',45,buttons='RIGHT')
    scene('trader','buy',32,buttons='RIGHT')
    scene('sell','sellamount',80)
    scene('shop','shopamount',130,buttons='A')
    scene('funit','ftactics',90,buttons='5 8 RIGHT\n20 22 A')


def check(name, state, profile, wide=True, hd=True, page='WAIT'):
    args = [str(tester), *common, '--hd-font' if hd else '--no-hd-font']
    if state:
        args += ['--load-state', str(states / (state + '.state'))]
    env = dict(os.environ, HD25_CASE=name, HD25_PAGE=str(pages.index(page)),
               SCENE='5' if wide else '8', PROFILE=str(profile))
    subprocess.run(args, check=True, env=env)


if 'HD25_TEST_STATES' not in os.environ:
    setup()
if os.getenv('HD27_PREPARE_ONLY'):
    sys.exit(0)
check('title-space','title',1)
check('title-space','title',4,wide=False)
check('title-space','title',5)
check('guard','shopamount',1)
for hd in (True, False):
    check('name-space','24/4350',1,hd=hd,wide=hd)
    check('rename-space','viewmember',4,hd=hd,wide=hd)
check('boot', None, 1)
for profile in range(7):
    check('title', 'title', profile, wide=False)
check('title', 'title', 4)
check('switch-pads', 'title', 1)
check('view-ok', 'sqselect', 1)
check('view-back', 'sqselect', 5, wide=False)
cases = {'sex': 'SEX',
 'waitq': 'QUESTION',
 'fan': 'FAN',
 'world': 'WORLD',
 'wopt': 'OPTION',
 'wsave': 'SAVE_MENU',
 'wslots': 'SAVE',
 '24/10999': 'WORLD_MENU',
 'edit': 'EDITOR',
 'picker': 'PICKER',
 'viewmember': 'EDIT',
 'remove': 'REMOVE',
 'removeyn': 'REVIEW',
 'add': 'ADD',
 'place': 'FORMATION',
 'drop': 'PLACE',
 'class': 'CLASS',
 'classes': 'CLASSES',
 'leader': 'LEADER',
 'erase': 'ERASE',
 '24/12200': 'PLAY',
 'after': 'PLAY',
 'fmenu': 'MAP_MENU',
 'funit': 'COMMAND',
 'walking': 'UNIT_TOWN',
 'submenu': 'SUBCOMMAND',
 'sqselect': 'SUBCOMMAND',
 'target': 'TARGET',
 'going': 'PLAY',
 'view': 'VIEW',
 'trader': 'SUBCOMMAND',
 'buy': 'SUBCOMMAND',
 'shop': 'SHOP',
 'shopamount': 'AMOUNT',
 'sellamount': 'AMOUNT',
 'items': 'ITEMS',
 'fdep': 'DEPLOYED',
 'deploy': 'DEPLOY',
 'cards': 'MAP_CARDS',
 'mopt': 'MAP_OPTION',
 'ftactics': 'TACTICS',
 'infounit': 'DETAIL',
 'deck': 'DECK',
 'tarot': 'TAROT',
 'plans': 'PLAN',
 'command': 'BAR',
 'battle': 'OPEN_BAR'}
for i, (name, page) in enumerate(cases.items()):
    check(name, name, (1,4,5)[i%3], wide=i%2==0, hd=i%2!=0, page=page)

os.environ['HD26_SPACE']='1'
for i, (name, page) in enumerate(cases.items()):
    check(name, name, (4,5,1)[i%3], wide=i%2!=0, hd=i%2==0, page=page)
