import pathlib,tempfile,unittest,xml.etree.ElementTree as ET
from prepare_nx2 import stage,ROOT,APP_ID,ANDROID
class PortTest(unittest.TestCase):
    def fixture(self,root,gradle='android { defaultConfig { applicationId = "com.eden.eden_nx2" } }'):
        app=root/'src/android/app'; main=app/'src/main'; main.mkdir(parents=True)
        (app/'build.gradle.kts').write_text(gradle)
        (main/'AndroidManifest.xml').write_text('<manifest xmlns:android="http://schemas.android.com/apk/res/android"><application android:label="@string/app_name" android:icon="@mipmap/old"><provider android:authorities="${applicationId}.files" /></application></manifest>')
        return app,main
    def test_stage(self):
        with tempfile.TemporaryDirectory() as d:
            root=pathlib.Path(d); app,main=self.fixture(root)
            stage(root,ROOT/'app/src/main/res')
            self.assertIn(APP_ID,(app/'build.gradle.kts').read_text())
            a=ET.parse(main/'AndroidManifest.xml').getroot().find('application')
            self.assertEqual(a.get('{'+ANDROID+'}label'),'@string/kodama_brand_name')
            self.assertTrue((main/'res/mipmap-anydpi-v26/kodama_launcher.xml').is_file())
            self.assertTrue((main/'res/drawable-nodpi/kodama_startup.png').is_file())
    def test_unknown_gradle_refused(self):
        with tempfile.TemporaryDirectory() as d:
            root=pathlib.Path(d); app,main=self.fixture(root,'applicationId = unknown')
            with self.assertRaises(ValueError): stage(root,ROOT/'app/src/main/res')
            self.assertFalse((main/'res').exists())
if __name__=='__main__':unittest.main()
