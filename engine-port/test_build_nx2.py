import pathlib, tempfile, unittest, zipfile, struct
from build_nx2 import find_project,validate_zip,validate_badging,validate_revision
from prepare_nx2 import APP_ID,COMMIT
class BuildTest(unittest.TestCase):
    def test_project(self):
        with tempfile.TemporaryDirectory() as d:
            root=pathlib.Path(d); project=root/'src/android'; app=project/'app'; main=app/'src/main'; main.mkdir(parents=True)
            (main/'AndroidManifest.xml').touch(); (project/'gradlew').touch(); (project/'settings.gradle.kts').touch()
            self.assertEqual(find_project(root),(project,app))
            (project/'gradlew').unlink()
            with self.assertRaises(ValueError): find_project(root)
    def make_apk(self,path,lib='lib/arm64-v8a/libeden-android.so',machine=183,alignment=16384,offset=0):
        elf=bytearray(120); elf[:6]=b'\x7fELF\x02\x01'; struct.pack_into('<H',elf,18,machine); struct.pack_into('<Q',elf,32,64); struct.pack_into('<HH',elf,54,56,1); struct.pack_into('<IIQQQQQQ',elf,64,1,5,offset,0,0,120-offset,120,alignment)
        with zipfile.ZipFile(path,'w') as z:
            z.writestr('AndroidManifest.xml',b'\x03\x00\x08\x00'); z.writestr('classes.dex',b'dex\n'); z.writestr(lib,elf)
    def test_arm64(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/'test.apk'; self.make_apk(p); self.assertEqual(len(validate_zip(p)),1)
            self.make_apk(p,machine=62)
            with self.assertRaises(ValueError): validate_zip(p)
            self.make_apk(p,'lib/arm64-v8a/libtwinswitch.so')
            with self.assertRaises(ValueError): validate_zip(p)
    def test_wrong_engine(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/'test.apk'; self.make_apk(p,lib='lib/arm64-v8a/libother.so')
            with self.assertRaises(ValueError): validate_zip(p)
    def test_revision(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/'notice'
            with self.assertRaises(ValueError): validate_revision(COMMIT,p)
            p.touch(); validate_revision(COMMIT,p)
            for rev in (COMMIT[:12], COMMIT[:-1]+'0', 'wrong'):
                with self.assertRaises(ValueError): validate_revision(rev,p)
    def test_alignment(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d)/'test.apk'
            for kwargs in ({'alignment':4096},{'alignment':24576},{'offset':1}):
                self.make_apk(p,**kwargs)
                with self.assertRaises(ValueError): validate_zip(p)
    def test_badging(self):
        validate_badging(f"package: name='{APP_ID}'\nnative-code: 'arm64-v8a'\n")
        for bad in ("package: name='org.twinswitch'\nnative-code: 'arm64-v8a'", f"package: name='{APP_ID}'\nnative-code: 'x86_64'"):
            with self.assertRaises(ValueError): validate_badging(bad)
if __name__=='__main__': unittest.main()
