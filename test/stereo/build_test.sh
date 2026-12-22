#!/bin/bash
# usage: build_test.sh <repo> <workdir>
set -e
cd $1/build
C=$(ninja -t commands gk | grep "game/CMakeFiles/gk.dir/main.cpp.o -c" | sed -E "s#-o [^ ]+#-o $2/stereo_test.o#; s#-c [^ ]+#-c $2/stereo_test.cpp#; s#-M[DTF]+ ?[^ ]*\.o(\.d)?##g; s#-MD##")
eval "$C"
L=$(ninja -t commands gk | tail -1 | sed -E "s#^.*(/usr/bin/clang\+\+ .*-o game/gk .*)#\1#; s#game/CMakeFiles/gk.dir/main.cpp.o#$2/stereo_test.o#; s#-o game/gk#-o $2/stereo_test#; s# && .*##")
eval "$L"
