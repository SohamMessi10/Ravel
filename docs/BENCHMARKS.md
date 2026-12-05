# Benchmarks

Milestone 5 measures how fast Ravel processes a tape on named hardware. Each result keeps every raw repetition, the build, the workload size and its correctness checks. These are wall-clock processing times. Simulated outage durations (`summary.json`) are a separate measurement.

## Running

From the repository root, with the `release` preset built:

~~~sh
build/release/ravel-bench <scenario.json> <repetitions> <replay_repetitions> <output_dir> <git_commit>
~~~

The scenario selects the input tape, the fault rules and the policies, exactly as for `ravel-run`, and its input hash is checked the same way. Paths are relative to the current directory. Committed results use relative paths only, so they name no home directory.

Outputs in `<output_dir>`:

- `repetitions.csv`: `workload,rep,warmup,events,elapsed_ns`, one row per repetition. Rep 0 is the warm-up (`warmup` 1) and is excluded from every summary.
- `bench.json`: the build (commit, compiler, build type, flags), the scenario and input hash, workload sizes, per-workload minimum, median and maximum, events per second at the median, peak memory, and two latency distributions.

The script that runs a benchmark also writes `hardware.txt` with `sw_vers`, `sysctl -n machdep.cpu.brand_string`, `hw.ncpu` and `hw.memsize`.

## Workloads

| Workload | Timed region | Events | Check on every repetition |
|---|---|---|---|
| `book_apply` | Apply the whole tape to an empty `Book` | tape length | Final book fingerprint equals the one built through `Receiver` |
| `apply_latency` | Each single `Book::apply`, between two clock reads | tape length × repetitions | Final book fingerprint, each pass |
| `snapshot_install` | `Receiver::restore` of the book after the first ⌊n/2⌋ events, nothing buffered | 0 | Applied sequence and fingerprint |
| `snapshot_install_catchup` | The same restore, then draining the next min(buffer capacity, n − ⌊n/2⌋) events, all buffered beforehand | buffered events | Applied sequence and fingerprint |
| `replay_<policy>` | `run_replay` for one policy on the scenario's shared delivery schedule | tape length | No reconstruction failure, and the same summary as the first repetition |

Setup (reading and parsing the tape, building the schedule, filling the buffer, copying the snapshot) is outside every timed region. So is freeing the result.

## Method

- **Clock:** `std::chrono::steady_clock`, which is monotonic with a constant tick (cppreference).
- **Repetitions:** one warm-up, then the requested number. The summary uses the median, as a nearest-rank percentile (`src/bench.hpp`): the value at rank ⌈p·n⌉, always one of the samples, never interpolated.
- **Per-event latency:** each sample includes the cost of one clock read. `timer_overhead_ns` is measured with the same number of back-to-back clock-read pairs and reported beside it. It is not subtracted, because the overhead is itself a distribution.
- **Memory:** `max_rss_bytes_after` is the process's peak resident set size after each workload, from `getrusage(RUSAGE_SELF)`, which reports bytes on macOS. It is a running peak, so it never falls between workloads; a later workload only raises it if it needs more. On other systems it is `null` until its unit is verified there.
- **Fingerprint:** FNV-1a 64 over every resting order in book order (side, price, ID, quantity). Equal books give equal fingerprints, so a benchmark checks its result without a second book in the timed region.
- **Build:** the `release` preset (`-O3 -DNDEBUG`, plus Ravel's warning flags), recorded in `bench.json`. `bench_smoke` runs the same program in every preset on the hand-written fixture, but only checks that every correctness check passes; its times mean nothing.

## Input

The baseline input is the full 2019-12-30 AAPL extract from Nasdaq's sample day (`docs/ITCH.md`): 1,609,147 events. The data stays outside the repository. To reproduce it, download `12302019.NASDAQ_ITCH50.gz` from Nasdaq's public sample directory, stream it through `gzip -dc` into `ravel-itch-extract /dev/stdin AAPL <dir>`, and point a schema 2 scenario at the resulting `events.csv`. The scenario used is committed with each result.

## Results

Each result directory under `results/bench/` holds `bench.json`, `repetitions.csv`, `hardware.txt` and the scenario used.
