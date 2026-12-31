"""Sensitivity only. Derive the baseline from an existing frame stats trace."""
import re
import sys
from statistics import median

def windows(path):
    for block in open(path, errors='replace').read().split('Frame stats: ')[1:]:
        def value(pattern):
            m = re.search(pattern, block)
            return float(m[1]) if m else -1
        fps = value(r'^([\d.]+)')
        draws = value(r'(\d+) draws/frame')
        cpu = value(r'DrawRec cpu=([\d.]+)')
        presents = value(r'vk_presenter.cpp:\d+; (\d+) calls')
        if 0 < fps < 45 and draws > 3000 and cpu > 0 and presents > 0:
            yield draws, cpu / presents

def estimate(path, bench):
    rows = [list(map(float, line.split())) for line in open(bench) if line[:1].isdigit()]
    data = list(windows(path))
    if len(rows) != 18 or [r[1] for r in rows] != [d for d, _ in data]:
        raise ValueError('Expected 18 matching profiles in the original order')
    for minimum in (3000, 6000):
        group = [(cpu, r[8]/r[6]) for (draws, cpu), r in zip(data, rows) if draws > minimum]
        def project(share):
            return median(cpu*(1-share*gain) for cpu, gain in group)
        print(len(group), 'windows, assumed CPU share and conditional median (ms)')
        for s in (0, .2, .5, .75, 1):
            print(f'{s:.0%} {project(s):.3f}')
        if project(1) > 16.67:
            print('Target outside modeled range')
        else:
            lo, hi = 0., 1.
            for _ in range(40):
                mid = (lo+hi)/2
                if project(mid) > 16.67:
                    lo = mid
                else:
                    hi = mid
            print(f'Required share for 16.67 ms assuming identical relative gains: {hi:.2%}')

if __name__ == '__main__':
    estimate(*sys.argv[1:])
