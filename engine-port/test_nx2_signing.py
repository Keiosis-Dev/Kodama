"""Signing path regression using disposable keys, never actual user secrets."""
import base64, hashlib, os, pathlib, subprocess, tempfile, unittest
ROOT=pathlib.Path(__file__).resolve().parents[1]
SCRIPT=ROOT/'tools/prepare_nx2_signing.sh'
class SigningTest(unittest.TestCase):
    def test_signing_modes_and_rejection(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=pathlib.Path(tmp); app=root/'app'; app.mkdir()
            key=app/'debug.keystore'; key.write_bytes(b'public upstream placeholder')
            (app/'build.gradle.kts').write_text('storeFile = file("$projectDir/debug.keystore")\n')
            envfile=root/'env'; env=dict(os.environ,GITHUB_ENV=str(envfile),KODAMA_DEBUG_KEYSTORE_B64='')
            def call(secret=''):
                envfile.write_text('')
                env['KODAMA_DEBUG_KEYSTORE_B64']=secret
                return subprocess.run(['bash',str(SCRIPT),str(app)],env=env,capture_output=True,text=True)
            def fp():
                return hashlib.sha256(subprocess.check_output(['keytool','-exportcert','-keystore',str(key),'-storepass','android','-alias','androiddebugkey'])).hexdigest()
            result=call(); self.assertEqual(result.returncode,0,result.stderr)
            first=key.read_bytes(); first_fp=fp()
            self.assertIn('KODAMA_SIGNING_MODE=ephemeral-ci-debug-key',envfile.read_text())
            self.assertIn('KODAMA_EXPECTED_CERT_SHA256='+first_fp,envfile.read_text())
            secret=base64.b64encode(first).decode()
            result=call(secret); self.assertEqual(result.returncode,0,result.stderr)
            self.assertEqual(key.read_bytes(),first)
            self.assertIn('KODAMA_SIGNING_MODE=persistent-test-key',envfile.read_text())
            self.assertNotIn(secret,result.stdout+result.stderr+envfile.read_text())
            result=call('not a valid key'); self.assertNotEqual(result.returncode,0)
            self.assertEqual(key.read_bytes(),first); self.assertEqual(envfile.read_text(),'')
            result=call(); self.assertEqual(result.returncode,0,result.stderr)
            self.assertNotEqual(fp(),first_fp)
if __name__=='__main__': unittest.main()
