#!/bin/bash
# Build gk first (Ninja and clang), then: build_test.sh <repo> <workdir>, with absolute paths.
# Run: SDL_VIDEO_DRIVER=offscreen <workdir>/stereo_test <repo>
#      SDL_VIDEO_DRIVER=offscreen <workdir>/render_test <repo> <workdir>
#      SDL_VIDEO_DRIVER=offscreen <workdir>/lens_test
#      SDL_VIDEO_DRIVER=offscreen <workdir>/menu_test <repo> <workdir>
set -e
cd "$1/build"
build() {
  C=$(ninja -t commands gk | grep "game/CMakeFiles/gk.dir/main.cpp.o -c" | sed -E "s#-o [^ ]+#-o $2/$3.o#; s#-c [^ ]+#-fno-access-control -c $1/test/stereo/$3.cpp#; s#-M[DTF]+ ?[^ ]*\.o(\.d)?##g; s#-MD##")
  eval "$C"
  L=$(ninja -t commands gk | tail -1 | sed -E "s#^.*(/usr/bin/clang\+\+ .*-o game/gk .*)#\1#; s#game/CMakeFiles/gk.dir/main.cpp.o#$2/$3.o#; s#-o game/gk#-o $2/$3#; s# && .*##")
  eval "$L"
}
build "$1" "$2" stereo_test &
build "$1" "$2" lens_test &
build "$1" "$2" menu_test &
build "$1" "$2" render_test
wait
