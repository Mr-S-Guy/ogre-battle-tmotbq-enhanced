#!/bin/bash
# Linux SDL 2.24+. Arguments: source build game field_07.state bc4.state
# Uses separate game processes for F5 and F7, no real profile.
set -eu
s=$(realpath "$1");b=$(realpath "$2");g=$(realpath "$3")
field=$(realpath "$4");combat=$(realpath "$5")
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
cc -O1 -DTEST_REPAINT -I"$s/src" -I"$s/src/core" $(sdl2-config --cflags) "$s/checks/hd48_interrupt.c" \
 "$b"/CMakeFiles/ogre.dir/src/platform/*.o "$b"/libogre_{engine,res}.a $(sdl2-config --libs) -lm \
 -Wl,--wrap=SDL_CreateRenderer,--wrap=SDL_GetMouseFocus,--wrap=SDL_GetKeyboardFocus,--wrap=SDL_RenderPresent,--wrap=SDL_UpdateTexture,--wrap=run_frame,--wrap=ui_mouse_click,--wrap=osd_status -o "$d/toggle"
cd "$d"
export CONTROL=0 SPACE=0 WARM=3
for TEST in 0 1 9 10 11 2 3 4 5 6 7 8 12 13 14;do
 export TEST NAME=probe$TEST PROFILE=$((TEST==4?1:TEST==5?4:5))
 state="$field";WARM=3
 if [[ $TEST == 1 || ( $TEST -ge 9 && $TEST -le 11 ) ]];then state="$combat";WARM=35;fi
 if [[ $TEST == 10 ]];then printf 'HD48VIEW' >user/hd-view.cache;fi
 if [[ $TEST == 11 ]];then rm user/hd-view.cache;fi
 if [[ $TEST == 12 ]];then mv user/ogre.state archived;fi
 if [[ $TEST == 13 ]];then mkdir user/ogre.state.tmp;fi
 if [[ $TEST == 14 ]];then rmdir user/ogre.state.tmp;fi
 if [[ $TEST == 1 && -n ${PROOF:-} ]];then export PICTURES=1;else unset PICTURES;fi
 ./toggle --data "$g" --no-mods --no-sram --hd-font --user "$d/user" --load-state "$state" 2>"$TEST.log" || { tail "$TEST.log";exit 1; }
done
if [[ -n ${PROOF:-} ]];then cp probe1-0-0-03.png "$PROOF";fi
echo "PASS paused success and failure badges for F5 and F7."
python3 - <<'PY'
runs={}
for i in range(12):
    runs[i]={int(line.split()[4]):line.split() for line in open(f"{i}.log") if line.startswith("T ")}
ref=runs[0][0]
for i in (1,9,10,11):
    r=runs[i]
    assert r[1][14]!=ref[14] and r[1][15]!=ref[15]
    assert r[4][11]=='0' and r[5][11]==ref[11]
    assert len({r[j][6] for j in range(7)})==1 and r[7][6]!=r[6][6]
    for j in (2,3,5,6):
        assert r[j][14]==ref[14] and r[j][15]!=r[1][15],(i,j,r[j])
        if i in (1,9):assert r[j][14:17]==ref[14:17] and r[j][12:14]==ref[12:14],(i,j,r[j])
    print('PASS', {1:'paused F7',9:'paused Esc history',10:'torn cache',11:'absent cache'}[i], 'across process restart, width changes and resume.')
for i in range(2,9):
    r=runs[i]
    count=lambda k:int(r[k][6])
    assert all(count(k)==count(3) for k in range(4,14)),i
    if i==7:assert count(14)==count(3)+4
    elif i==3:assert count(14)==count(3) and count(15)==count(3)+4
    else:assert count(15)==count(3) and count(16)==count(3)+4
    print('PASS', ('Space','Esc','Xbox','PlayStation','Switch Pro','active','manual')[i-2],'at 4x. No background ticks. Correct resume.')
PY
