#!/usr/bin/env python3
"""Summarize Kodama audio underrun windows from an exported log.
Optional event CSV: manually matched visible/audio event times from a single recording.
This measures recorded offsets, not internal audio hardware latency.
SPDX-License-Identifier: GPL-3.0-or-later
"""
import argparse
import csv
import json
import math
from pathlib import Path
import re
import statistics
import unittest

PATTERN = re.compile(r'Audio sink (.*?): callbacks=(\d+) requested_frames=(\d+) rendered_frames=(\d+) missing_frames=(\d+) underrun_callbacks=(\d+) max_missing_frames=(\d+)')

def summarize(lines):
    totals = {}
    for line in lines:
        match = PATTERN.search(line)
        if not match:
            continue
        name, *nums = match.groups()
        callbacks, requested, rendered, missing, underruns, worst = map(int, nums)
        if not callbacks or not requested or rendered + missing != requested or underruns > callbacks or worst > missing:
            continue
        row = totals.setdefault(name, dict(windows=0, callbacks=0, requested_frames=0, missing_frames=0,
                                           underrun_callbacks=0, max_missing_frames=0))
        row['windows'] += 1
        for key, n in zip(('callbacks','requested_frames','missing_frames','underrun_callbacks'),
                          (callbacks,requested,missing,underruns)):
            row[key] += n
        row['max_missing_frames'] = max(row['max_missing_frames'], worst)
    for row in totals.values():
        row['missing_pcm_percent'] = round(100 * row['missing_frames'] / row['requested_frames'], 4)
    return totals

def event_summary(rows):
    events = []
    for r in rows:
        v, a = float(r['video_ms']), float(r['audio_ms'])
        if not all(math.isfinite(x) and x >= 0 for x in (v,a)):
            raise ValueError('Event times must be finite and nonnegative')
        events.append((v,a-v))
    if len(events) < 2 or any(y[0] <= x[0] for x,y in zip(events,events[1:])):
        raise ValueError('Provide at least two events ordered by increasing video timestamp')
    offsets = [a for _,a in events]
    return dict(events=len(events), median_audio_minus_video_ms=statistics.median(offsets),
                min_offset_ms=min(offsets), max_offset_ms=max(offsets),
                first_to_last_offset_change_ms=offsets[-1]-offsets[0])

class Tests(unittest.TestCase):
    def test_audio(self):
        row='Audio sink game: callbacks=10 requested_frames=100 rendered_frames=95 missing_frames=5 underrun_callbacks=1 max_missing_frames=5'
        self.assertEqual(summarize([row,row])['game']['missing_pcm_percent'],5)
        self.assertEqual(summarize([row.replace('rendered_frames=95','rendered_frames=99')]),{})
        self.assertEqual(summarize(['unrelated']),{})
    def test_events(self):
        self.assertEqual(event_summary([dict(video_ms='100',audio_ms='130'),dict(video_ms='1000',audio_ms='1050')])['first_to_last_offset_change_ms'],20)
        with self.assertRaises(ValueError):event_summary([dict(video_ms='0',audio_ms='0')])

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('log',nargs='?',type=Path)
    p.add_argument('--events',type=Path,help='CSV with video_ms,audio_ms columns; positive offsets mean recorded audio lags video')
    p.add_argument('--test',action='store_true')
    a=p.parse_args()
    if a.test:
        suite=unittest.defaultTestLoader.loadTestsFromTestCase(Tests)
        return 0 if unittest.TextTestRunner().run(suite).wasSuccessful() else 1
    if not a.log and not a.events:p.error('Supply log and/or --events')
    result={}
    if a.log:
        with a.log.open(encoding='utf-8',errors='replace') as f:result['audio_streams']=summarize(f)
        if not result['audio_streams']:result['audio_note']='No usable audio windows found; not evidence of zero underruns.'
    if a.events:
        with a.events.open(newline='',encoding='utf-8') as f:result['recorded_event_offsets']=event_summary(csv.DictReader(f))
    print(json.dumps(result,indent=2))
    return 0

if __name__=='__main__':raise SystemExit(main())
