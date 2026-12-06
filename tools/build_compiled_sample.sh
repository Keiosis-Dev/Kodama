#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
clang --target=aarch64-none-elf -O1 -ffreestanding -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -c samples/compiled_cpu_test.c -o "$tmp/program.o"
ld.lld -Ttext=0x80 --entry=guest_main --oformat=binary "$tmp/program.o" -o "$tmp/program.bin"
python3 - "$tmp/program.bin" <<'PY'
import struct,sys,pathlib
code=pathlib.Path(sys.argv[1]).read_bytes()
assert code and len(code)%4==0 and len(code)<4096
size=0x80+len(code)
header=bytearray(0x80)
for p,v in [(0,0x14000020),(0x10,0x304f524e),(0x18,size),(0x24,size),(0x28,size),(0x30,size)]:
    struct.pack_into('<I',header,p,v)
pathlib.Path('samples/kodama_compiled_test.nro').write_bytes(header+code)
PY
