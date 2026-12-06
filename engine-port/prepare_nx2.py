#!/usr/bin/env python3
"""Stage a separately maintained upstream fork; never modify the existing Kodama tree."""
import argparse, pathlib, re, shutil, subprocess, sys
import xml.etree.ElementTree as ET
ROOT=pathlib.Path(__file__).resolve().parents[1]
URL='https://github.com/eden-nx2/eden-nx2.git'
TAG='v1.0.0'
COMMIT_PREFIX='54f8579'  # published release commit; check resolved commit before patching
APP_ID='org.kodama.emulator'
OLD_ID='com.eden.eden_nx2'
ANDROID='http://schemas.android.com/apk/res/android'
ET.register_namespace('android', ANDROID)

def run(*args, cwd=None):
    return subprocess.check_output(args,cwd=cwd,text=True).strip()

def stage(root, assets):
    # Do not guess a package namespace or replace JNI/Kotlin package names.
    candidates=[p for p in root.rglob('AndroidManifest.xml') if p.as_posix().endswith('/app/src/main/AndroidManifest.xml')]
    if len(candidates)!=1: raise ValueError('Expected exactly one main Android app manifest; inspect upstream layout.')
    manifest=candidates[0]; app=manifest.parents[2]; res=manifest.parent/'res'
    gradles=[p for p in (app/'build.gradle.kts',app/'build.gradle') if p.is_file()]
    if len(gradles)!=1: raise ValueError('Cannot uniquely locate Android application build configuration.')
    gradle=gradles[0]; original=gradle.read_text()
    pattern=r'(\bapplicationId\s*(?:=\s*)?[\"\'])'+re.escape(OLD_ID)+r'([\"\'])'
    changed,n=re.subn(pattern,lambda m:m[1]+APP_ID+m[2],original)
    if n!=1: raise ValueError('Upstream applicationId is not a single expected literal; manual integration required.')
    tree=ET.parse(manifest); application=tree.getroot().find('application')
    if application is None: raise ValueError('Missing application element.')
    for element in tree.iter():
        for key,value in element.attrib.items():
            if key.endswith('}authorities') and OLD_ID in value:
                raise ValueError('Hard-coded provider authority requires manual review.')
    # Keep native namespace and source packages unchanged. Introduce unique launcher resources.
    application.set('{'+ANDROID+'}label','@string/kodama_brand_name')
    application.set('{'+ANDROID+'}icon','@mipmap/kodama_launcher')
    application.set('{'+ANDROID+'}roundIcon','@mipmap/kodama_launcher')
    files=[p for p in assets.rglob('*') if p.is_file() and p.name.startswith('kodama_')]
    if not any(p.name=='kodama_launcher.xml' for p in files): raise ValueError('Missing adaptive launcher artwork.')
    for p in files:
        target=res/p.relative_to(assets)
        if target.exists(): raise ValueError(f'Resource already exists: {target}')
    strings=res/'values/kodama_brand.xml'
    if strings.exists(): raise ValueError('Branding strings already exist.')
    for p in files:
        target=res/p.relative_to(assets); target.parent.mkdir(parents=True,exist_ok=True); shutil.copy2(p,target)
    strings.parent.mkdir(parents=True,exist_ok=True)
    strings.write_text('<?xml version="1.0" encoding="utf-8"?>\n<resources><string name="kodama_brand_name">Kodama</string></resources>\n')
    # Preserve formatting, comments and unused namespace declarations in upstream manifest.
    from xml.sax.saxutils import quoteattr
    content=manifest.read_text()
    def replace_application(m):
        tag=m.group(0)
        for attr,value in [('label','@string/kodama_brand_name'),('icon','@mipmap/kodama_launcher'),('roundIcon','@mipmap/kodama_launcher')]:
            pat=r'\bandroid:'+attr+r'\s*=\s*([\"\']).*?\1'
            tag,count=re.subn(pat,lambda _: 'android:'+attr+'='+quoteattr(value),tag,flags=re.S)
            if count==0: tag=tag[:-1]+' android:'+attr+'='+quoteattr(value)+'>'
            if count>1: raise ValueError('Duplicate manifest attribute.')
        return tag
    content,count=re.subn(r'<application\b[^>]*>',replace_application,content,count=1,flags=re.S)
    if count!=1: raise ValueError('Cannot patch application tag.')
    ET.fromstring(content)
    gradle.write_text(changed); manifest.write_text(content)
    return app.relative_to(root)

def main():
    parser=argparse.ArgumentParser(); parser.add_argument('destination',type=pathlib.Path)
    parser.add_argument('--existing-checkout',action='store_true',help='Use a pristine local checkout of the pinned release instead of cloning.')
    args=parser.parse_args(); dest=args.destination.resolve()
    if dest==ROOT or ROOT in dest.parents: parser.error('Choose a separate directory outside the original Kodama tree.')
    if not args.existing_checkout:
        if dest.exists(): parser.error('Destination already exists; refusing to overwrite.')
        subprocess.run(['git','clone','--branch',TAG,'--depth','1',URL,str(dest)],check=True)
    if run('git','status','--porcelain',cwd=dest): raise ValueError('Upstream checkout must be clean.')
    revision=run('git','rev-parse','HEAD',cwd=dest)
    if not revision.startswith(COMMIT_PREFIX) or run('git','rev-parse',TAG+'^{commit}',cwd=dest)!=revision: raise ValueError('Unexpected upstream commit; refusing to patch.')
    if not (dest/'LICENSE.txt').is_file(): raise ValueError('Upstream license missing.')
    if not (dest/'.github/workflows/android.yml').is_file(): raise ValueError('Upstream Android CI missing.')
    subprocess.run(['git','submodule','update','--init','--recursive'],cwd=dest,check=True)
    module=stage(dest,ROOT/'app/src/main/res')
    (dest/'KODAMA_PORT_NOTICE.md').write_text(f'''# Kodama experimental integration\n\nBased on Eden NX2 {TAG}, commit `{revision}` ({URL}). Preserve upstream copyright and GPLv3-or-later obligations; provide corresponding source for distributed binaries, including modifications and required build material. Upstream license notices remain in place.\n\nAndroid module: `{module}`. Launcher name and artwork staged; intended application ID: `{APP_ID}`. Check all flavors, providers, data paths, signing, updates and native bindings in the built artifact. The gold interface and existing Kodama features have not been merged. This is not a verified playable release.\n''')
    print('Staged upstream source. Review git diff and upstream Android CI; build and device-test before distribution.')
if __name__=='__main__':
    try: main()
    except (ValueError,OSError,subprocess.CalledProcessError) as e: sys.exit(str(e))
