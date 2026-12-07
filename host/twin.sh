#!/bin/sh
set -eu
for scenario in boot flash scheduler ui clips drum; do
  ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./build/twin "$scenario"
done
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./build/twin all
