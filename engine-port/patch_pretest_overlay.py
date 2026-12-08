#!/usr/bin/env python3
"""Guard performance overlay reads on the exact staged engine; GPL-3.0-or-later."""
from pathlib import Path
import subprocess
import sys
from prepare_nx2 import COMMIT

FRAGMENT = 'src/android/app/src/main/java/io/github/zortos293/eden/fragments/EmulationFragment.kt'
HELPER = 'src/android/app/src/main/java/io/github/zortos293/eden/utils/KodamaOverlayMetrics.kt'
HELPER_TEXT = '''// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.zortos293.eden.utils

internal object KodamaOverlayMetrics {
    // statm field 2 is resident pages, not bytes. Keep the real OS page size.
    fun residentMb(statm: String?, pageSize: Long): Long? {
        if (statm == null || pageSize <= 0) return null
        val pages = statm.trim().split(Regex("\\\\s+"), limit = 3).getOrNull(1)?.toLongOrNull() ?: return null
        if (pages < 0 || pages > Long.MAX_VALUE / pageSize) return null
        return pages * pageSize / 1_000_000L
    }
}
'''

REPLACEMENTS = (
    ('val actualFps = perfStats[FPS]', 'val actualFps = perfStats.getOrNull(FPS) ?: Double.NaN'),
    ('if (BooleanSetting.SHOW_FPS.getBoolean(needsGlobal)) {\n                        sb.append', 'if (BooleanSetting.SHOW_FPS.getBoolean(needsGlobal) &&\n                        actualFps.isFinite() && actualFps >= 0 &&\n                        perfStats.getOrNull(SPEED)?.let { it.isFinite() && it >= 0 } == true) {\n                        sb.append'),
    ('if (BooleanSetting.SHOW_FRAMETIME.getBoolean(needsGlobal)) {\n                        if (sb.isNotEmpty())', 'if (BooleanSetting.SHOW_FRAMETIME.getBoolean(needsGlobal) &&\n                        perfStats.getOrNull(FRAMETIME)?.let { it.isFinite() && it >= 0 } == true) {\n                        if (sb.isNotEmpty())'),
    ('if (perfStats.size > 4) {\n                            sb.append(String.format(" | Max system gap:', 'if (perfStats.getOrNull(4)?.let { it.isFinite() && it >= 0 } == true) {\n                            sb.append(String.format(" | Max system gap:'),
    ('''                        if (sb.isNotEmpty()) sb.append(" | ")
                        val appRamUsage =
                            File("/proc/self/statm").bufferedReader().use { it.readLine() }.split(' ')[1].toLong() * android.system.Os.sysconf(android.system.OsConstants._SC_PAGESIZE) / 1000000
                        sb.append(getString(R.string.process_ram, appRamUsage))''', '''                        val appRamUsage = runCatching {
                            io.github.zortos293.eden.utils.KodamaOverlayMetrics.residentMb(
                                File("/proc/self/statm").bufferedReader().use { it.readLine() },
                                android.system.Os.sysconf(android.system.OsConstants._SC_PAGESIZE))
                        }.getOrNull()
                        if (appRamUsage != null) {
                            if (sb.isNotEmpty()) sb.append(" | ")
                            sb.append(getString(R.string.process_ram, appRamUsage))
                        }'''),
    ('''                    val shadersBuilding = NativeLibrary.getShadersBuilding()

                    if (BooleanSetting.SHOW_SHADERS_BUILDING.getBoolean(needsGlobal) && shadersBuilding != 0) {''', '''                    val shadersBuilding = if (BooleanSetting.SHOW_SHADERS_BUILDING.getBoolean(needsGlobal))
                        NativeLibrary.getShadersBuilding() else 0

                    if (shadersBuilding != 0) {'''),
)

def transform(text):
    if all(new in text for _, new in REPLACEMENTS): return text
    for old, new in REPLACEMENTS:
        if text.count(old) != 1 or new in text:
            raise ValueError('Unexpected/partially modified overlay anchor: ' + old[:80])
        text = text.replace(old, new, 1)
    return text

def apply(root, expected=COMMIT):
    revision = subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD'], text=True).strip()
    if revision != expected: raise ValueError('Wrong upstream revision for pretest overlay fix')
    frag, helper = root / FRAGMENT, root / HELPER
    if helper.exists() and helper.read_text() != HELPER_TEXT: raise ValueError('Unexpected existing metrics helper')
    modified = transform(frag.read_text())
    frag.write_text(modified)
    helper.write_text(HELPER_TEXT)
    print('Verified v1.17 overlay guards')

if __name__ == '__main__':
    try: apply(Path(sys.argv[1]).resolve())
    except (OSError, ValueError, subprocess.CalledProcessError) as e: sys.exit(str(e))
