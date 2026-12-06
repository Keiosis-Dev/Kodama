#!/usr/bin/env python3
"""Kodama 0.62: capture exact pinned engine integration sources, without building.
SPDX-License-Identifier: GPL-3.0-or-later
"""
import argparse
import pathlib
import shutil
import subprocess
import tempfile
import unittest
import zipfile

WORKFLOW = '''name: Kodama engine integration source
on:
  workflow_dispatch:
permissions:
  contents: read
jobs:
  source:
    runs-on: ubuntu-24.04
    timeout-minutes: 15
    steps:
      - uses: actions/checkout@v4
      - name: Fetch pinned engine source
        run: |
          git clone --depth 1 --branch v1.0.0 https://github.com/eden-nx2/eden-nx2.git "$RUNNER_TEMP/kodama-audit"
          git -C "$RUNNER_TEMP/kodama-audit" rev-parse HEAD
      - name: Export Android and graphics integration sources
        run: |
          python3 engine-port/kodama_source_audit.py --export "$RUNNER_TEMP/kodama-audit" "$GITHUB_WORKSPACE/kodama-source-evidence"
      - uses: actions/upload-artifact@v4
        with:
          name: Kodama-engine-integration-source
          path: kodama-source-evidence/
          if-no-files-found: error
          retention-days: 7
'''
PIN='54f8579'
# Archive only tracked upstream code and build metadata. Never read device data,
# environment variables, credentials, game content, logs or private keys.
PATHS=('src/android','src/common','src/video_core','src/core','src/input_common','src/frontend_common','CMakeLists.txt','LICENSE.txt','.gitmodules','.github/workflows/android.yml')
LOCAL_FILES=('.github/workflows/nx2-build.yml','engine-port/prepare_nx2.py','engine-port/build_nx2.py','engine-port/kodama_ui_update.py','engine-port/kodama_performance_update.py')

def git(root,*args):
    return subprocess.check_output(['git','-C',str(root),*args],text=True).strip()

def export(root,out,repo,pin=PIN):
    revision=git(root,'rev-parse','HEAD')
    if not revision.startswith(pin) or git(root,'rev-parse','v1.0.0^{commit}')!=revision:
        raise ValueError('Unexpected upstream revision')
    # git archive uses committed files, even if the checkout has local modifications.
    tracked=set(git(root,'ls-tree','-r','--name-only','HEAD').splitlines())
    selected=[p for p in PATHS if p in tracked or any(t.startswith(p+'/') for t in tracked)]
    if 'src/android' not in selected or 'src/common' not in selected or 'src/video_core' not in selected:
        raise ValueError('Missing required engine source trees')
    if out.exists(): raise ValueError('Choose a fresh output directory')
    out.mkdir(parents=True)
    subprocess.run(['git','-C',str(root),'archive','--format=zip','--output='+str((out/'upstream-source.zip').resolve()),revision,*selected],check=True)
    (out/'REVISION.txt').write_text(revision+'\n')
    (out/'README.txt').write_text('Pinned upstream source for Kodama integration review. No APK was built. Archive contains public upstream source and selected Kodama build scripts only.\n')
    # Only explicitly listed, version-controlled files from the current project.
    with zipfile.ZipFile(out/'kodama-build-integration.zip','w',zipfile.ZIP_DEFLATED) as z:
        for p in LOCAL_FILES:
            result=subprocess.run(['git','-C',str(repo),'show','HEAD:'+p],capture_output=True)
            if result.returncode==0: z.writestr(p,result.stdout)
    print('Export complete: '+revision)

def install(repo):
    port=repo/'engine-port'; workflow=repo/'.github/workflows/nx2-build.yml'
    if not workflow.is_file() or not (port/'kodama_ui_update.py').is_file(): raise ValueError('Run from Kodama root after v0.60')
    target=repo/'.github/workflows/kodama-source-audit.yml'
    if target.exists() and target.read_text()!=WORKFLOW: raise ValueError('Existing audit workflow differs; not overwriting')
    script=port/'kodama_source_audit.py'
    if pathlib.Path(__file__).resolve()!=script.resolve(): shutil.copy2(__file__,script)
    target.write_text(WORKFLOW)
    print('Installed source audit workflow; existing APK build unchanged by audit installer.')

class Tests(unittest.TestCase):
    def test_export(self):
        with tempfile.TemporaryDirectory() as d:
            base=pathlib.Path(d); root=base/'up'; root.mkdir()
            subprocess.run(['git','init','-q',str(root)],check=True)
            for p in ('src/android/app/src/main/java/Example.kt','src/common/settings.h','src/video_core/driver.cpp','unrelated.txt'):
                f=root/p; f.parent.mkdir(parents=True,exist_ok=True); f.write_text('committed '+p)
            subprocess.run(['git','-C',str(root),'add','.'],check=True)
            subprocess.run(['git','-C',str(root),'-c','user.name=Test','-c','user.email=test@example.invalid','commit','-qm','fixture'],check=True)
            subprocess.run(['git','-C',str(root),'tag','v1.0.0'],check=True)
            rev=git(root,'rev-parse','HEAD'); (root/'src/common/settings.h').write_text('local changes')
            (root/'prod.keys').write_text('fixture private data')
            with self.assertRaises(ValueError): export(root,base/'wrong',root,pin='badrevision')
            export(root,base/'out',root,pin=rev)
            with zipfile.ZipFile(base/'out/upstream-source.zip') as z:
                self.assertEqual(z.read('src/common/settings.h'),b'committed src/common/settings.h')
                self.assertNotIn('prod.keys',z.namelist()); self.assertNotIn('unrelated.txt',z.namelist())
            with self.assertRaises(ValueError): export(root,base/'out',root,pin=rev)
    def test_install(self):
        with tempfile.TemporaryDirectory() as d:
            r=pathlib.Path(d); (r/'engine-port').mkdir(); (r/'engine-port/kodama_ui_update.py').touch()
            w=r/'.github/workflows'; w.mkdir(parents=True); (w/'nx2-build.yml').write_text('existing workflow')
            install(r); install(r)
            self.assertEqual((w/'nx2-build.yml').read_text(),'existing workflow')
            self.assertEqual((w/'kodama-source-audit.yml').read_text(),WORKFLOW)
            (w/'kodama-source-audit.yml').write_text('custom')
            with self.assertRaises(ValueError): install(r)

if __name__=='__main__':
    p=argparse.ArgumentParser(); p.add_argument('--test',action='store_true'); p.add_argument('--export',nargs=2,type=pathlib.Path); a=p.parse_args()
    if a.test: unittest.main(argv=[__file__])
    elif a.export: export(a.export[0].resolve(),a.export[1].resolve(),pathlib.Path.cwd())
    else: install(pathlib.Path.cwd())
