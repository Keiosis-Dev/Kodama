#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
clang --target=aarch64-none-elf -c samples/guest_save_range_test.S -o "$tmp/save.o"
ld.lld -Ttext=0x80 --entry=guest_main --oformat=binary "$tmp/save.o" -o "$tmp/save.bin"
python3 - "$tmp/save.bin" <<'PY'
import struct,sys,pathlib
code=pathlib.Path(sys.argv[1]).read_bytes()
assert len(code)<0xf80 and len(code)%4==0
f=bytearray(0x3000)
f[0x80:0x80+len(code)]=code
for p,v in [(0,0x14000020),(0x10,0x304f524e),(0x18,len(f)),(0x24,0x1000),(0x28,0x1000),(0x30,0x1000),(0x34,0x2000)]:struct.pack_into('<I',f,p,v)
pathlib.Path('samples/kodama_save_range_test.nro').write_bytes(f)
PY
