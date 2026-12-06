from check_badging import check
from pathlib import Path
import re
gradle=Path('app/build.gradle').read_text()
code=re.search(r"versionCode\s+(\d+)",gradle).group(1)
version=re.search(r"versionName\s+'([^']+)'",gradle).group(1)
valid=f"""package: name='org.twinswitch' versionCode='{code}' versionName='{version}'
sdkVersion:'26'
targetSdkVersion:'35'
application-label:'Kodama'
launchable-activity: name='org.twinswitch.MainActivity' label='Kodama' icon=''
"""
check(valid,gradle)
for old,new in [(f"versionCode='{code}'",f"versionCode='{int(code)+1}'"),('MainActivity','OtherActivity'),('label:\'Kodama\'','label:\'Other\''),('targetSdkVersion:\'35\'','targetSdkVersion:\'34\'')]:
    try: check(valid.replace(old,new),gradle)
    except AssertionError: continue
    raise AssertionError('accepted incorrect badging')
print('PASS badging negative cases')
