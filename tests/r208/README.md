# DrawRec host comparisons

Run from the repository root on Linux x86-64 with Python 3, libarchive.so.13,
GCC with C++20 and libxxhash.so.0. Supply local copies of the game data.
Keep game files, generated manifests and logs outside version control.

```sh
cat /path/to/orbis_lefull.7z.0?? > /tmp/joined.7z
python tests/r208/wad_scan.py /tmp/joined.7z > /tmp/stages.txt
python tests/r208/layouts.py /tmp/stages.txt /path/to/cache.zip > /tmp/layouts.txt
R208_CHECK_ONLY=1 python tests/r208/compare.py /tmp/layouts.txt 3 4
python tests/r208/compare.py /tmp/layouts.txt 3 4
taskset -c 2 python tests/r208/compare.py
```

Choose two distinct allowed CPU numbers for producer and consumer. The final
command runs the separate descriptor, ring and texture tests without a pipe.
Their savings overlap with the threaded measurements.

The WAD scanner checks the stage header, size and terminator. It excludes
ambiguous IDs during matching. The layout reader maps SPIR-V permutations to
graphics keys using the renderer's HashCombine, collects descriptor variables
by binding and excludes unsupported types and arrays from the scalar replay.

The threaded comparison uses the two DrawPipe implementations and extracted
descriptor code. It models the resource inputs and scratch vectors. It samples
real scalar layouts with weights chosen to approximate the average slots per
call in each of 18 reports. Draw order, addresses, content changes, cache hits,
ring selections and periodic drains are synthetic. Both versions receive the
same sequence. Vulkan calls and Android scheduling are outside the measurement.
Each profile uses two warmups and 17 alternating pairs of eight frames. Times
are in milliseconds per synthetic frame. CPU is the consumer thread's CPU
clock. Saving, p10 and p90 are paired differences. Wait measures the producer's
elapsed time inside periodic drains, which overlaps consumer work. Wall measures
the whole producer/consumer test. Grouped is the fraction of write structures
removed after eliding identical descriptors. Memory and fence checks run
separately with modeled watcher callbacks and explicit completion positions.

## R209 split

To include the descriptor handoff, add an inventory path when producing the
layouts. Use the matched layout list and inventory together. Multiple caches
can be pooled by concatenating the corresponding files separately.

```sh
python tests/r208/layouts.py /tmp/stages.txt /path/to/cache.zip /tmp/inventory.txt > /tmp/plan.txt
R209_INCREMENTAL=1 python tests/r208/compare.py /tmp/plan.txt 3 4 /tmp/inventory.txt
python tests/r208/compare.py /tmp/plan.txt 3 4 /tmp/inventory.txt
```

The first comparison isolates the handoff from R208. The second uses the R207
baseline. All module headers and descriptors are parsed. Unsupported and
unmatched layouts and compute modules contribute to the inventory only.
The model uses SharpFetch from the renderer, synthetic resource words, measured
aggregate counts and a deterministic input order. Producer CPU includes spin
waits. The synthetic workload does not run GCN or SPIR-V on a GPU.

## R210 sampler batches and budget sensitivity

Use the inventory format above. The paired model includes uncontended mutex
acquisition and a synthetic hot sampler lookup using the two stage counts from
each layout. The texture probe has a separate correctness test. Its hit rate
and CPU saving are unknown and do not contribute to the timing comparison.

```sh
g++ -O2 -std=c++20 -I gpu/shadps4/video_core/renderer_vulkan tests/r208/views210.cpp -o /tmp/views210
/tmp/views210 < /tmp/plan.txt
R210_INCREMENTAL=1 python tests/r208/compare.py /tmp/plan.txt 3 4 /tmp/inventory.txt
python tests/r208/compare.py /tmp/plan.txt 3 4 /tmp/inventory.txt > /tmp/times.txt
python tests/r208/budget.py /path/to/android-game.log /tmp/times.txt
```

The incremental run compares R209 with sampler batching enabled and disabled.
Use the full comparison for budget.py. For each original window the script
multiplies CPU per present by one minus the assumed CPU share times the paired
relative saving. It then takes the median across matching windows. This assumes
the same relative speedup on the target CPU and no change in other costs.
The log cannot establish those assumptions. The output is a sensitivity
analysis, not an Android measurement or an FPS forecast.
