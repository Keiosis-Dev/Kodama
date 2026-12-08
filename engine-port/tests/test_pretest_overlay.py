#!/usr/bin/env python3
"""Test the exact staged overlay and pure Kotlin RAM parser."""
import pathlib, subprocess, sys, tempfile, shutil
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import patch_pretest_overlay as p
root = pathlib.Path(sys.argv[1])
text = (root/p.FRAGMENT).read_text()
assert all(new in text for _,new in p.REPLACEMENTS)
assert p.transform(text) == text
assert (root/p.HELPER).read_text() == p.HELPER_TEXT
if shutil.which('kotlinc'):
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        test = tmp/'Test.kt'
        test.write_text('''package io.github.zortos293.eden.utils
fun main() {
    val m = KodamaOverlayMetrics
    for (size in listOf(4096L, 16384L, 65536L)) {
        for (pages in 0L..10000L) {
            check(m.residentMb("10000   $pages\\t0", size) == pages * size / 1000000)
        }
    }
    for (bad in listOf(null, "", "1", "1 -1", "1 abc", "1 99999999999999999999999999", "1 9223372036854775807")) check(m.residentMb(bad, 4096) == null)
    check(m.residentMb("1 1", 0) == null)
    check(m.residentMb("1 1", -1) == null)
    println("30,012 Kotlin RAM parser cases passed")
}
''')
        jar=tmp/'test.jar'
        subprocess.run(['kotlinc',str(root/p.HELPER),str(test),'-include-runtime','-d',str(jar)],check=True)
        subprocess.run(['java','-jar',str(jar)],check=True)
else:
    print('Kotlin compiler unavailable; structural checks only')
print('Overlay structural checks passed')
