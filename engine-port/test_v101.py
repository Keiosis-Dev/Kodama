import tempfile
import unittest
from pathlib import Path
from gradle_preflight import retryable, run
from patch_kodama_labels import patch

class Tests(unittest.TestCase):
    def test_classification(self):
        for msg in ('Received status code 429 from server', 'HTTP status 503', 'Read timed out', 'Connection reset by peer'):
            self.assertTrue(retryable(msg))
        for msg in ('Received status code 404', 'Received status code 401', 'Unresolved reference: R', 'Could not resolve all files'):
            self.assertFalse(retryable(msg))
    def check_run(self, first, expected, attempts):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d)
            (p/'gradlew').write_text('if [ ! -f tried ]; then touch tried; echo "'+first+'"; exit 1; fi\necho success\n')
            log=p/'log.txt'
            self.assertEqual(run(p, log, ':app:test', 0), expected)
            self.assertEqual(log.read_text().count('=== :app:test: attempt'), attempts)
    def test_retry(self): self.check_run('Received status code 429', 0, 2)
    def test_no_retry(self): self.check_run('Unresolved reference', 1, 1)
    def test_labels(self):
        s='<resources><string name="open_user_folder">Open Eden NX2 folder</string><string name="share_log_description">Share Eden NX2\\\'s log</string><string name="contributors_description">Eden NX2 credits</string><string name="app_notification_channel_id">Eden</string></resources>'
        result=patch(s)
        self.assertIn('Open Kodama folder',result)
        self.assertIn("Share Kodama\\'s log",result)
        self.assertIn('Eden NX2 credits',result)
        self.assertIn('>Eden</string>',result)
        self.assertEqual(patch(result),result)

if __name__ == '__main__': unittest.main()
