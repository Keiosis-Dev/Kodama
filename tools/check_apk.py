#!/usr/bin/env python3
"""Check the APK's bundled fixtures and ARM64 ELF load-segment alignment."""
import pathlib, struct, sys, zipfile

def check(apk):
    with zipfile.ZipFile(apk) as z:
        assert z.testzip() is None, "APK ZIP checksum failure"
        names=z.namelist()
        assert len(names)==len(set(names)), "Duplicate ZIP entries"
        assert z.read("AndroidManifest.xml")[:4]==b"\x03\x00\x08\x00", "Missing binary Android manifest"
        assert z.read("classes.dex")[:4]==b"dex\n", "Missing Android DEX"
        libs=[n for n in z.namelist() if n.startswith('lib/') and n.endswith('.so')]
        assert 'lib/arm64-v8a/libtwinswitch.so' in libs, 'Missing native core'
        for n in libs:
            assert n.startswith('lib/arm64-v8a/'), f'Unexpected ABI: {n}'
            b=z.read(n)
            assert b[:6]==b'\x7fELF\x02\x01' and struct.unpack_from('<H',b,18)[0]==183, f'Not AArch64 ELF64: {n}'
            off=struct.unpack_from('<Q',b,32)[0]
            size,count=struct.unpack_from('<HH',b,54)
            assert size>=56 and off+size*count<=len(b), f'Invalid program headers: {n}'
            loads=0
            for i in range(count):
                p=off+i*size
                kind,flags,offset,vaddr,paddr,filesz,memsz,align=struct.unpack_from('<IIQQQQQQ',b,p)
                if kind==1:
                    loads+=1
                    assert align>=16384 and (offset-vaddr)%16384==0, f'Unaligned LOAD segment: {n}'
            assert loads, f'No load segments: {n}'
        for name in ('kodama_compiled_test.nro','kodama_package_test.nsp','kodama_save_test.nro'):
            assert z.read('assets/diagnostics/'+name)==pathlib.Path('samples',name).read_bytes(), f'Wrong fixture: {name}'
    print('PASS APK ARM64 ELF alignment and original bundled fixtures')
if __name__=='__main__':
    check(sys.argv[1])
