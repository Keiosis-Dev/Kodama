#!/usr/bin/env python3
"""Check actual staged UI guards and native launch wiring; exercise the Java policy."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(sys.argv[1]); java=root/'src/android/banana/src/main/java/dev/nxnative/android'
bridge=(java/'HokkaidoBridge.java').read_text()
assert 'KodamaGraphicsPolicy.windowToWrite(window, autoGraphics,' in bridge
assert 'Prefs.defaultWindow(c, id));\n            if (chosen != null)' in bridge
quick=(root/'src/android/app/src/main/java/io/github/zortos293/eden/dialogs/QuickSettings.kt').read_text()
assert 'names.getOrNull(currentIndex) ?: setting.getInt().toString()' in quick
assert 'radioButton.isAttachedToWindow &&\n                    emulationFragment.canEditQuickSettings() && index in values.indices' in quick
assert 'if (!switchView.isAttachedToWindow || !emulationFragment.canEditQuickSettings()) return@setOnCheckedChangeListener\n            setting.setBoolean(isChecked)' in quick
with tempfile.TemporaryDirectory() as d:
    subprocess.run(['javac','-d',d,str(java/'KodamaGraphicsPolicy.java'),str(Path(__file__).with_name('KodamaGraphicsPolicyTest.java'))],check=True)
    subprocess.run(['java','-cp',d,'dev.nxnative.android.KodamaGraphicsPolicyTest'],check=True)
print('UI and bridge structural checks passed')
