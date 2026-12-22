#!/bin/bash
# Builds the embedded engine for the current machine and runs its regression tests.
# Usage: port/tests/run_tests.sh [fuzz steps per seed]
cd "$(dirname "$0")/../.." || exit 1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
D="$PWD/Colditz Escape"
STEPS=${1:-20000}
${CC:-cc} -std=gnu11 -g -O1 ${SANITIZE--fsanitize=address,undefined} -DCOLDITZ_EMBEDDED -Iport -w \
    conf.c dictionary.c game.c graphics.c getopt.c iniparser.c low-level.c main.c md5.c soundplayer.c \
    port/softgl.c port/embed.c port/audio_mixer.c port/tests/driver.c -o "$T/drv" -lm -lpthread || exit 1
fail=0; n=0
t() {   # name, then the script(s) on stdin, separate processes are split by a line with ---
    n=$((n+1)); local out="" part="" ok=1
    while IFS= read -r l || [ -n "$l" ]; do
        if [ "$l" = "---" ]; then
            out+=$(printf '%s' "$part" | "$T/drv" "$D" "$T/user" 2>&1) || ok=0; part=""
        else part+="$l"$'\n'; fi
    done
    out+=$(printf '%s' "$part" | "$T/drv" "$D" "$T/user" 2>&1) || ok=0
    if grep -qE "runtime error|AddressSanitizer|ENGINE ERROR|Integrity|Too many|FAIL" <<<"$out"; then ok=0; fi
    if [ $ok = 1 ]; then echo "ok   $1"; else echo "FAIL $1"; echo "$out" | tail -15; fail=1; fi
}
fresh() { rm -rf "$T/user"; mkdir "$T/user"; }

fresh; t "title, new game, menu, options" <<'S'
run 60
expect phase 0
expect canContinue 0
new
run 200
expect phase 1
expect sleep 1
press menu
run 90
expect phase 4
tap 200 161
tap 150 123
expect haptics 0
tap 150 142
expect scale 0
tap 150 85
tap 200 85
run 90
expect phase 1
S
t "options are kept" <<'S'
run 5
expect haptics 0
expect scale 0
S
fresh; t "pick a prisoner from the panel and the split view" <<'S'
new
run 200
tap 119 252
expect prisoner 2
press pause
run 150
expect phase 3
tap 400 200
run 200
expect phase 1
expect prisoner 3
S
fresh; t "reset needs two taps, exit goes to the title" <<'S'
new
run 200
press p2
press menu
run 90
tap 200 104
run 90
expect phase 4
expect prisoner 1
tap 200 104
run 90
expect phase 1
expect prisoner 0
press p3
press menu
run 90
tap 200 199
run 90
expect phase 0
expect canContinue 1
continue
run 200
expect phase 1
expect prisoner 2
S
fresh; t "save while kneeling, load after a restart" <<'S'
new
run 200
press drop
expect kneeling 1
save colditz_01.sav
---
new
run 200
load colditz_01.sav
expect kneeling 1
run 120
expect kneeling 0
S
printf 'new\nrun 200\npress drop\nlegacysave %s/user/colditz_02.sav\n' "$T" > "$T/s"; t "write a v1.3 savegame" < "$T/s"
t "load a v1.3 savegame after a restart" <<'S'
new
run 200
press p4
load colditz_02.sav
run 120
expect kneeling 0
expect prisoner 0
S
fresh; echo junk > "$T/user/autosave.sav"; t "damaged autosave starts a new game" <<'S'
expect canContinue 1
continue
run 200
expect phase 1
expect canContinue 0
S
fresh; t "switch to a prisoner by a fireplace" <<'S'
new
run 200
press p2
warp 38
press p1
warp 1
run 20
press p2
run 30
S
fresh; t "switching prisoners while a door opens" <<'S'
new
run 200
opendoor
expect keys 0
press p3
expect keys 1
run 60
expect prisoner 2
S
fresh; t "loading a game saved while a door opens" <<'S'
new
run 200
opendoor
save colditz_01.sav
opendoor
load colditz_01.sav
expect keys 1
S
fresh; t "pausing while shot still counts the death" <<'S'
new
run 200
shoot
run 10
press pause
run 150
press action
run 1200
expect killed 1
S
fresh; t "killed prisoners end the game" <<'S'
new
run 200
autosave
expect canContinue 1
shoot
run 1500
press p2
shoot
run 1500
press p3
shoot
run 1500
press p4
shoot
run 1200
expect phase 5
expect canContinue 0
run 300
press action
run 300
expect phase 0
new
run 200
expect phase 1
expect killed 0
S
for s in 1 2 3 4; do fresh; t "random play $s" <<<"wild $s $STEPS"; done
[ $fail = 0 ] && echo "All $n tests passed" || echo "Some tests failed"
exit $fail
