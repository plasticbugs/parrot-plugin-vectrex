#!/bin/sh
# The big cartridges' test (128K to 256K, with a flash), on this computer:
# test/big.c with the plugin's own code and test/mkbig.py's cartridge. On a
# Mac it also runs the saves on an exFAT card's image.
set -e
here=$(cd "$(dirname "$0")" && pwd)
src=$here/../src/vectrex
sdk=$here/../sdk/firmware/revc
out=${TMPDIR:-/tmp}/vectrex-big-test
rm -rf "$out"
mkdir -p "$out/sdk"
# (vxcard.h includes "../sdplayer/fsro.h", which is the SDK's)
ln -s "$sdk/sdplayer" "$out/sdplayer"
for n in 128 192 256; do python3 "$here/mkbig.py" "$out/$n.vec" $n; done
${CC:-cc} -O2 -Wall -Wextra -Wno-unused-variable -Wno-string-plus-int -I "$src" -I "$out/sdk" -I "$sdk/midihello" -o "$out/big" \
    "$here/big.c" "$src/vx.c" "$src/vxsave.c" "$src/vxcard.c" "$src/vxcolor.c" "$src/vxcv.c" "$sdk/sdplayer/fsro.c"
cards=
if command -v hdiutil >/dev/null; then
    hdiutil create -quiet -size 40m -fs ExFAT -volname TEST -layout MBRSPUD -type UDIF "$out/exfat"
    hdiutil convert -quiet "$out/exfat.dmg" -format UDTO -o "$out/exfat"
    cards=$out/exfat.cdr
fi
"$out/big" "$out/128.vec" "$out/192.vec" "$out/256.vec" $cards
