#!/bin/sh
# The colors' test, on this computer: test/colors.c with the plugin's own code.
set -e
here=$(cd "$(dirname "$0")" && pwd)
src=$here/../src/vectrex
out=${TMPDIR:-/tmp}/vectrex-colors-test
${CC:-cc} -O2 -Wall -Wextra -I "$src" -I "$here/../sdk/firmware/revc/midihello" -o "$out" "$here/colors.c" "$src/vxcolor.c" "$src/vxcv.c"
"$out"
