#!/usr/bin/env python3
"""Summarize candidate failure classes without copying raw log lines."""
import argparse
import re
from pathlib import Path
import unittest

RULES = (
    ("dependency_transport", r"(?:received status code|HTTP(?: error| status)?|status code)\s*[:=]?\s*(?:429|502|503|504)\b|(?:read|connect|connection) timed out|connection reset(?: by peer)?|temporary failure in name resolution"),
    ("dependency_resolution", r"could not resolve|could not download|could not get resource|could not find .*\.(?:jar|pom|aar)"),
    ("kotlin_compilation", r"^\s*e: .*|unresolved reference|kotlin compilation error"),
    ("native_compilation", r"fatal error:|CMake Error|ninja: build stopped"),
    ("storage", r"no space left on device|disk quota exceeded"),
)

def classify(lines):
    patterns = [(name, re.compile(pattern, re.I)) for name, pattern in RULES]
    found = {}
    for number, line in enumerate(lines, 1):
        for name, pattern in patterns:
            if name not in found and pattern.search(line):
                found[name] = number
    return found

class Tests(unittest.TestCase):
    def test_transport(self):
        self.assertEqual(classify(["normal", "Received status code 429 from server", "Could not resolve foo"]), {"dependency_transport":2,"dependency_resolution":3})
    def test_compile(self):
        self.assertEqual(classify(["e: file.kt: Unresolved reference: R", "fatal error: missing.h"]), {"kotlin_compilation":1,"native_compilation":2})
    def test_empty(self):
        self.assertEqual(classify(["BUILD FAILED", "status code 404"]), {})
    def test_disk(self):
        self.assertEqual(classify(["No space left on device"]), {"storage":1})

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("logs", nargs="*", type=Path)
    p.add_argument("--test", action="store_true")
    a=p.parse_args()
    if a.test:
        return 0 if unittest.TextTestRunner().run(unittest.defaultTestLoader.loadTestsFromTestCase(Tests)).wasSuccessful() else 1
    print("Candidate failure classes (not a confirmed diagnosis):")
    for path in a.logs:
        if not path.is_file(): continue
        with path.open(encoding="utf-8", errors="replace") as lines:
            matches=classify(lines)
        print(path.name + ": " + (", ".join(f"{k} at line {v}" for k,v in matches.items()) or "no recognized signature"))
    return 0
if __name__ == "__main__": raise SystemExit(main())
