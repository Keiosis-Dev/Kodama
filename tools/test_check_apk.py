#!/usr/bin/env python3
"""Exercise APK checks with synthetic ELF headers; no actual APK generated."""
import pathlib, struct, tempfile, zipfile
from check_apk import check

def fixture(align=16384, machine=183):
    b=bytearray(120)
    b[:6]=b'\x7fELF\x02\x01'
    struct.pack_into('<H',b,18,machine)
    struct.pack_into('<Q',b,32,64)
    struct.pack_into('<HH',b,54,56,1)
    struct.pack_into('<IIQQQQQQ',b,64,1,5,0,0,0,len(b),len(b),align)
    return b

def write(path, elf, bad_asset=False):
    with zipfile.ZipFile(path,'w') as z:
        z.writestr("AndroidManifest.xml",b"\x03\x00\x08\x00")
        z.writestr("classes.dex",b"dex\n035\x00")
        z.writestr('lib/arm64-v8a/libtwinswitch.so',elf)
        for name in ('kodama_compiled_test.nro','kodama_package_test.nsp','kodama_save_test.nro'):
            z.writestr('assets/diagnostics/'+name,b'bad' if bad_asset else pathlib.Path('samples',name).read_bytes())

def reject(path):
    try: check(path)
    except AssertionError: return
    raise AssertionError('Accepted incorrect archive')

with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d,'synthetic.zip')
    write(p,fixture());check(p)
    write(p,fixture(4096));reject(p)
    write(p,fixture(machine=62));reject(p)
    write(p,fixture(),True);reject(p)
print('PASS APK check rejects misaligned, wrong-ABI and altered-fixture archives')
