#!/bin/bash
# run.sh - all tests that need no scanner, with checks for memory errors.
#
# Usage: tests/run.sh
#   Needs scripts/fetch-upstream.sh and scripts/build.sh --sanitize first.
. "$(dirname -- "$0")/../scripts/common.sh"

tree="$BUILD_DIR/sanitize" out="$BUILD_DIR/tests"
[ -e "$tree/backend/libcanon_dr.la" ] || fail "run scripts/build.sh --sanitize first"
rm -rf -- "$out"
mkdir -p -- "$out/config"
flags=(-std=gnu99 -Wall -Wextra -g -O1 "-fsanitize=address,undefined" -fno-sanitize-recover=undefined)

cd -- "$ROOT/tests"
gcc "${flags[@]}" -I../src -o "$out/test_calibration" ../src/canon_dr-p208.c sensor.c test_calibration.c -lm
# The driver as built, but with the fake scanner in place of sanei_usb and sanei_scsi.
gcc "${flags[@]}" -I../src -I"$tree/include" -o "$out/test_backend" test_backend.c fake_scanner.c sensor.c \
    "$tree"/backend/.libs/libcanon_dr_la-canon_dr{,-p208}.o "$tree/backend/.libs/sane_strstatus.o" \
    "$tree"/sanei/.libs/sanei_{init_debug,config,config2,constrain_value,magic}.o "$tree/lib/.libs/liblib.a" -lm

# An endless loop is one of the errors looked for, therefore the time limit.
timeout 300 "$out/test_calibration" & first=$!
timeout 300 "$out/test_backend" "$out/config" & second=$!
result=0
wait "$first" || { say "test_calibration: exit code $?"; result=1; }
wait "$second" || { say "test_backend: exit code $?"; result=1; }
exit "$result"
