#!/usr/bin/env python3
"""Check real aapt2 badging against this project's declared package and version."""
import re, sys
from pathlib import Path

def check(badging, gradle):
    for field, pattern in [('name',r"applicationId\s+'([^']+)'"),('versionCode',r'versionCode\s+(\d+)'),('versionName',r"versionName\s+'([^']+)'")]:
        expected=re.search(pattern,gradle).group(1)
        package=next((l for l in badging.splitlines() if l.startswith('package: ')), '')
        assert re.search(r'\b'+field+r"='"+re.escape(expected)+r"'",package), f'Incorrect APK {field}'
    assert re.search(r"^launchable-activity: name='org\.twinswitch\.MainActivity'",badging,re.M), 'Missing launchable activity'
    assert re.search(r"^application-label:'Kodama'$",badging,re.M), 'Incorrect application label'
    assert re.search(r"^sdkVersion:'26'$",badging,re.M), 'Incorrect min SDK'
    assert re.search(r"^targetSdkVersion:'35'$",badging,re.M), 'Incorrect target SDK'
    print('PASS APK identity, launcher, version and SDK')
if __name__=='__main__':
    check(Path(sys.argv[1]).read_text(),Path(sys.argv[2]).read_text())
