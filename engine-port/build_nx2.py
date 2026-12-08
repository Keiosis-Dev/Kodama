#!/usr/bin/env python3
"""Build staged upstream source with its own Gradle wrapper, fail closed on ambiguity."""
import argparse, hashlib, json, os, pathlib, re, shutil, subprocess, sys, zipfile, struct
from prepare_nx2 import APP_ID, COMMIT


def find_project(root):
    candidates = [p for p in root.rglob('AndroidManifest.xml') if p.as_posix().endswith('/app/src/main/AndroidManifest.xml')]
    if len(candidates) != 1:
        raise ValueError('Expected exactly one Android app manifest')
    app = candidates[0].parents[2]
    project = app.parent
    if not (project / 'gradlew').is_file() or not any((project / x).is_file() for x in ('settings.gradle', 'settings.gradle.kts')):
        raise ValueError('Upstream Gradle project layout unknown; inspect upstream Android workflow')
    return project, app


def validate_elf(z, name):
    # Read only the ELF header and program headers, not the entire native library.
    info = z.getinfo(name)
    with z.open(name) as f:
        head = f.read(64)
        if len(head) != 64 or head[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<H',head,18)[0] != 183:
            raise ValueError('Invalid ARM64 ELF: '+name)
        offset = struct.unpack_from('<Q',head,32)[0]
        size,count = struct.unpack_from('<HH',head,54)
        if size != 56 or not 0 < count <= 4096 or offset < 64 or offset + size*count > info.file_size:
            raise ValueError('Invalid ELF program headers: '+name)
        f.seek(offset)
        loads = 0
        for _ in range(count):
            data = f.read(size)
            if len(data) != size: raise ValueError('Truncated ELF program header: '+name)
            kind,flags,off,addr,_,filesz,memsz,align = struct.unpack('<IIQQQQQQ',data)
            if kind != 1: continue
            loads += 1
            if (align < 16384 or align & (align-1) or (off-addr)%16384 or filesz > memsz
                    or off+filesz > info.file_size):
                raise ValueError('Invalid or non-16KiB-aligned ELF LOAD segment: '+name)
        if not loads: raise ValueError('No ELF LOAD segments: '+name)


def validate_zip(apk):
    with zipfile.ZipFile(apk) as z:
        names = z.namelist()
        if len(set(names)) != len(names) or z.testzip() is not None:
            raise ValueError('Invalid APK ZIP')
        if z.read('AndroidManifest.xml')[:4] != b'\x03\x00\x08\x00' or z.read('classes.dex')[:4] != b'dex\n':
            raise ValueError('Missing binary manifest or DEX')
        libs = [n for n in names if n.startswith('lib/arm64-v8a/') and n.endswith('.so')]
        if 'lib/arm64-v8a/libeden-android.so' not in libs or any('libtwinswitch.so' in n for n in names):
            raise ValueError('Missing ARM64 Eden engine or old diagnostic core present')
        for n in libs: validate_elf(z,n)
        return libs


def validate_badging(output):
    ids = re.findall(r"^package: name='([^']+)'", output, re.M)
    if ids not in ([APP_ID], [APP_ID + '.debug']):
        raise ValueError(f'Unexpected package identity: {ids}; inspect upstream flavor suffixes')
    if "'arm64-v8a'" not in next((s for s in output.splitlines() if s.startswith('native-code:')), ''):
        raise ValueError('APK badging does not advertise arm64-v8a')


def run(*args, cwd=None):
    return subprocess.check_output(args,cwd=cwd,text=True)


def validate_revision(revision, notice):
    if revision != COMMIT or not notice.is_file():
        raise ValueError('Not a staged exact pinned upstream checkout')


def main():
    p=argparse.ArgumentParser(); p.add_argument('checkout',type=pathlib.Path); p.add_argument('output',type=pathlib.Path)
    p.add_argument('--task',default='assembleMainlineDebug'); p.add_argument('--aapt',required=True); p.add_argument('--apksigner',required=True); p.add_argument('--zipalign',required=True)
    args=p.parse_args(); root=args.checkout.resolve(); out=args.output.resolve()
    if out.exists() or root==out or root in out.parents: raise ValueError('Output must be a fresh directory outside upstream source')
    if args.task != 'assembleMainlineDebug': raise ValueError('Use assembleMainlineDebug for this test build')
    revision=run('git','rev-parse','HEAD',cwd=root).strip()
    validate_revision(revision, root/'KODAMA_PORT_NOTICE.md')
    project,app=find_project(root)
    output_dir=app/'build/outputs/apk'
    if output_dir.exists(): raise ValueError('Existing APK output; use a fresh staged checkout')
    subprocess.run(['bash','./gradlew','--no-daemon','--stacktrace',':app:'+args.task],cwd=project,check=True)
    apks=sorted(output_dir.rglob('*.apk'))
    if len(apks)!=1: raise ValueError(f'Expected one APK, found {len(apks)}; select a more specific build variant')
    apk=apks[0]; libs=validate_zip(apk)
    badging=run(args.aapt,'dump','badging',str(apk)); validate_badging(badging)
    run(args.zipalign,'-c','-P','16','-v','4',str(apk))
    signature=run(args.apksigner,'verify','--verbose','--print-certs',str(apk))
    expected=os.environ.get('KODAMA_EXPECTED_CERT_SHA256','').lower()
    if not re.fullmatch(r'[0-9a-f]{64}', expected):
        raise ValueError('Missing expected test signing certificate digest')
    if expected:
        actual=re.findall(r'^Signer #\d+ certificate SHA-256 digest: ([a-fA-F0-9]+)',signature,re.M)
        if [x.lower() for x in actual] != [expected]: raise ValueError('APK signing certificate differs from configured persistent test key')
    out.mkdir(parents=True)
    target=out/'Kodama-NX2-experimental.apk'; shutil.copy2(apk,target)
    with target.open('rb') as f: digest=hashlib.file_digest(f,'sha256').hexdigest()
    (out/'BUILD_INFO.json').write_text(json.dumps({'kodama_version':'1.17','kodama_repository_commit':os.environ.get('GITHUB_SHA'),'upstream_revision':revision,'task':args.task,'sha256':digest,'native_libraries':libs,'gameplay_verified':False,'16k_alignment_checked':True,'signing_mode':os.environ.get('KODAMA_SIGNING_MODE','unspecified'),'signing_cert_sha256':expected},indent=2)+'\n')
    (out/'SIGNING.txt').write_text(signature)
    (out/'BADGING.txt').write_text(badging)
    print('APK package, signature and ARM64 structure verified; gameplay NOT verified')

if __name__=='__main__':
    try: main()
    except (ValueError,OSError,KeyError,zipfile.BadZipFile,subprocess.CalledProcessError) as e: sys.exit(str(e))
