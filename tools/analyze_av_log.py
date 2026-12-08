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
        row['underrun_callback_percent'] = round(100 * row['underrun_callbacks'] / row['callbacks'], 4)
    return totals

PERF_PATTERN = re.compile(r'Kodama AV: fps=([0-9.]+) speed_pct=([0-9.]+) work_ms=([0-9.]+) max_gap_ms=([0-9.]+)')

def perf_summary(lines):
    samples = []
    for line in lines:
        match = PERF_PATTERN.search(line)
        if not match:
            continue
        try:
            values = tuple(map(float, match.groups()))
        except ValueError:
            continue
        if all(math.isfinite(x) and x >= 0 for x in values):
            samples.append(values)
    if not samples:
        return {}
    return dict(samples=len(samples), median_fps=statistics.median(x[0] for x in samples),
                median_speed_percent=statistics.median(x[1] for x in samples),
                min_speed_percent=min(x[1] for x in samples),
                zero_speed_samples=sum(x[1] == 0 for x in samples),
                below_95_percent_samples=sum(x[1] < 95 for x in samples),
                below_95_percent_share=round(100 * sum(x[1] < 95 for x in samples) / len(samples), 2),
                median_work_ms=statistics.median(x[2] for x in samples),
                largest_sampled_gap_ms=max(x[3] for x in samples))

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
        self.assertEqual(summarize([row,row])['game']['underrun_callback_percent'],10)
        self.assertEqual(summarize([row.replace('rendered_frames=95','rendered_frames=99')]),{})
        self.assertEqual(summarize(['unrelated']),{})
    def test_perf(self):
        a = 'Kodama AV: fps=30.00 speed_pct=100.00 work_ms=10.00 max_gap_ms=35.00'
        b = 'Kodama AV: fps=20.00 speed_pct=70.00 work_ms=20.00 max_gap_ms=55.00'
        self.assertEqual(perf_summary([a,b])['median_speed_percent'],85)
        self.assertEqual(perf_summary([a,b])['largest_sampled_gap_ms'],55)
        self.assertEqual(perf_summary(['unrelated']),{})
        self.assertEqual(perf_summary([a.replace('100.00','0.00')])['zero_speed_samples'],1)
        self.assertEqual(perf_summary([a,b])['below_95_percent_share'],50)
        self.assertEqual(perf_summary([a,b])['below_95_percent_samples'],1)
        self.assertEqual(perf_summary([a.replace('100.00','NaN')]),{})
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
        with a.log.open(encoding='utf-8',errors='replace') as f:result['performance_samples']=perf_summary(f)
        if not result['performance_samples']:result['performance_note']='Enable the performance overlay during testing; no usable speed samples found.'
        else:result['performance_note']='Sample share is not elapsed-time share. Zero speed may indicate a stall, startup or pause. Below 95% is a diagnostic threshold, not proof of the cause of audio lag.'
        if not result['audio_streams']:result['audio_note']='No usable audio windows found; not evidence of zero underruns.'
        else:result['audio_note']='Missing PCM and underrun callbacks describe buffer starvation, not measured audio/video offset. Startup and pause windows can affect these counts.'
    if a.events:
        with a.events.open(newline='',encoding='utf-8') as f:result['recorded_event_offsets']=event_summary(csv.DictReader(f))
    print(json.dumps(result,indent=2))
    return 0

if __name__=='__main__':raise SystemExit(main())
