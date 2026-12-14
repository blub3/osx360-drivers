#!/bin/sh
# Builds and runs the two tests of XenosAccel on this computer, with sanitizers.   test-client.sh [OUTPUT_DIR]
set -e
cd "$(dirname "$0")"
out=${1:-$(mktemp -d)}
gcc -std=c99 -Wall -Wextra -Wconversion -fsanitize=address,undefined -fno-sanitize-recover -o "$out/test-surface" test-surface.c
g++ -std=gnu++11 -Wall -Wextra -Wno-unused-local-typedefs -Wno-class-memaccess -fsanitize=address,undefined -fno-sanitize-recover \
  -Ifake -o "$out/test-client" test-client.cpp
"$out/test-surface"
"$out/test-client"
