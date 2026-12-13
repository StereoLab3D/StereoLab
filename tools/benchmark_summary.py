#!/usr/bin/env python3
"""Summarize on-device wallpaper benchmark CSV (standard library only).
Timings are inclusive CPU wall times; don't add parent/child durations together.
"""
import argparse
import csv
from collections import defaultdict


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('csv_file')
    ap.add_argument('--warmup',type=float,default=0,help='Exclude the first N seconds of each combination (default 0).')
    args=ap.parse_args()
    groups=defaultdict(list)
    with open(args.csv_file,encoding='utf-8-sig') as f:
        for row in csv.DictReader(line for line in f if not line.startswith('#')):
            try:
                if float(row['segment_ms']) <= args.warmup*1000: continue
                if float(row['window_ms'])<=0: continue
                groups[row['wallpaper'],row['battery'],row['stereo']].append(row)
            except (TypeError, ValueError, KeyError):
                print('Ignored incomplete or invalid row.')
    for (wall,mode,stereo),rows in groups.items():
        def weighted(field):
            return sum(float(r[field])*float(r['window_ms']) for r in rows)/sum(float(r['window_ms']) for r in rows)
        seconds=sum(float(r['window_ms']) for r in rows)/1000
        top=weighted('top_submitted_fps');bottom=weighted('bottom_submitted_fps')
        peak=max(float(r['max_frame_ms']) for r in rows)
        print(f'{wall:12} {mode:7} {"3D" if stereo=="1" else "2D"}  {seconds:5.1f}s  bottom {bottom:5.1f}  top submits {top:5.1f}  engine {weighted("reported_top_fps"):5.1f}  max frame {peak:.0f}ms')
        free_samples=[int(r['linear_free_bytes']) for r in rows if r.get('linear_free_bytes','').isdigit()]
        if free_samples:
            print(f'    linear free min {min(free_samples)/1048576:.2f} MiB, change {(free_samples[-1]-free_samples[0])/1048576:+.2f} MiB')
        times=[]
        for key in rows[0]:
            if key and key.endswith('_total_ms'):
                total=sum(float(r[key]) for r in rows)
                if total: times.append((total/seconds,key[:-9]))
        for ms,stage in sorted(times,reverse=True)[:5]:
            print(f'    {stage:24} {ms:7.1f} ms/s (inclusive)')

if __name__=='__main__':
    main()
