import hashlib
from pathlib import Path
import subprocess
import tempfile
import unittest
import zipfile
from capture_nx2_source import capture, git


class CaptureTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)/'repo'
        self.root.mkdir()
        subprocess.run(['git','init','-q',str(self.root)],check=True)
        (self.root/'engine.cpp').write_text('original')
        git(self.root,'add','engine.cpp')
        git(self.root,'-c','user.name=Fixture','-c','user.email=fixture@example.invalid','commit','-qm','fixture')
        self.revision = git(self.root,'rev-parse','HEAD')
        self.out = Path(self.tmp.name)/'source.zip'

    def test_committed_only(self):
        (self.root/'engine.cpp').write_text('modified')
        (self.root/'prod.keys').write_text('fixture secret')
        checksum=capture(self.root,self.out,self.revision)
        with zipfile.ZipFile(self.out) as z:
            self.assertEqual(z.namelist(),['engine.cpp'])
            self.assertEqual(z.read('engine.cpp'),b'original')
        self.assertEqual(checksum,hashlib.sha256(self.out.read_bytes()).hexdigest())

    def test_wrong_revision(self):
        with self.assertRaises(ValueError): capture(self.root,self.out,'0'*40)
        self.assertFalse(self.out.exists())

    def test_no_overwrite(self):
        self.out.write_bytes(b'keep')
        with self.assertRaises(FileExistsError): capture(self.root,self.out,self.revision)
        self.assertEqual(self.out.read_bytes(),b'keep')

    def test_dangling_symlink(self):
        self.out.symlink_to(self.out.parent/'missing')
        with self.assertRaises(FileExistsError): capture(self.root,self.out,self.revision)
        self.assertTrue(self.out.is_symlink())


if __name__=='__main__': unittest.main()
