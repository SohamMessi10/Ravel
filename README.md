# Ravel

[![CI](https://github.com/SohamMessi10/Ravel/actions/workflows/ci.yml/badge.svg)](https://github.com/SohamMessi10/Ravel/actions/workflows/ci.yml)

A C++20 market-data replay and recovery engine. It asks: when a consumer misses one feed update, how long does it publish a wrong quote, when can it detect the loss, and what evidence justifies publishing again?

Ravel replays a sequenced order-book feed through deterministic, simulated delivery with injected faults. It runs four consumer policies on the same schedule and compares what each one published against an intact reference book at every moment. Every result is a file you can regenerate byte for byte.

## The canonical experiment

A cancellation removes the last bid at 100, so the correct spread widens from 3 to 4 ticks. That event (sequence 6, at 10 ms) is lost. Transit latency is zero, the next sequence arrives at 13 ms, the snapshot delay is 12 ms, the retransmit delay is 4 ms, and the observation ends at 50 ms. The inputs are synthetic fixture values, not market measurements ([`docs/HAND_CHECK.md`](docs/HAND_CHECK.md)).

| Policy | Wrong quote published | Withheld | Gap detected | Trusted again | Run summary |
|---|---:|---:|---:|---:|---|
| Naive: applies whatever arrives | 40 ms | 0 ms | 13 ms, not acted on | never | [`summary.json`](fixtures/golden/canonical_lost_cancel/naive/summary.json) |
| Gap-aware: buffers, never repairs | 3 ms | 37 ms | 13 ms | unresolved at end | [`summary.json`](fixtures/golden/canonical_lost_cancel/gap_aware/summary.json) |
| Retransmit: requests the missing sequence | 3 ms | 4 ms | 13 ms | 17 ms | [`summary.json`](fixtures/golden/canonical_lost_cancel/retransmit/summary.json) |
| Snapshot + replay: installs a snapshot, replays its buffer | 3 ms | 12 ms | 13 ms | 25 ms | [`summary.json`](fixtures/golden/canonical_lost_cancel/snapshot_replay/summary.json) |

Every number was worked out by hand before the first run, and tests assert each one. The no-fault control with the same latency is correct for all 50 ms. The first wrong output, the first detectable gap and the recovery are three different moments: the repairing policies cannot be wrong for less than the detection delay, and the time they withhold the quote is their repair delay.

**All published results**, each linked to the committed run or benchmark it comes from: [`docs/RESULTS.md`](docs/RESULTS.md).

**Interactive viewer:** [open it in your browser](https://sohammessi10.github.io/Ravel/viewer.html) (source: [`docs/viewer.html`](docs/viewer.html)). It shows each policy's quote side by side with the reference and marks the first wrong output, detection, snapshot arrival and resumption. It covers the five named fault scenarios ([`docs/SCENARIOS.md`](docs/SCENARIOS.md)), and you can vary the snapshot delay from 1 to 20 ms while the missing event stays fixed. It is one static file with no network access. Every value it shows names the exported file and line it comes from ([`docs/VIEWER.md`](docs/VIEWER.md)).

## Reproduce from a clean checkout

Needs CMake 3.25 or later and a C++20 compiler (checked in CI with AppleClang on macOS 15 and GCC on Ubuntu 24.04). The first configure downloads nlohmann/json v3.12.0 and checks its SHA-256.

<!-- reproduce:start -->
```sh
git clone https://github.com/SohamMessi10/Ravel.git
cd Ravel
cmake --preset release
cmake --build --preset release
ctest --preset release
build/release/ravel-run scenarios/canonical_lost_cancel.json runs local
for p in naive gap_aware retransmit snapshot_replay; do
  for f in trace.csv deliveries.csv summary.json; do
    cmp fixtures/golden/canonical_lost_cancel/$p/$f runs/canonical_lost_cancel/$p/$f
  done
done
```
<!-- reproduce:end -->

`ctest` runs every test, including the hand-checked durations. The `cmp` loop prints nothing when your run is byte-identical to the reviewed golden outputs. `runs/<scenario>/<policy>/` also holds `manifest.json`, which records your build and the input and schedule hashes. The `debug` and `asan` presets (AddressSanitizer and UndefinedBehaviorSanitizer) build the same way.

## Architecture

```mermaid
flowchart LR
  subgraph inputs [Inputs]
    cmd["Timed commands<br/>(fixtures/*.txt)"] --> matcher["Price-time matcher<br/>engine.hpp"]
    itch["Nasdaq ITCH 5.0"] --> decoder["Streaming decoder + extract<br/>itch.cpp, itch_extract.cpp"]
  end
  matcher --> tape["Sequenced event tape"]
  decoder --> tape
  scenario["Scenario JSON<br/>faults, latency, delays"] --> schedule
  tape --> schedule["Delivery schedule<br/>drops, delays, duplicates, reorders"]
  tape --> reference["Reference book<br/>(ground truth)"]
  schedule --> sched["Scheduler<br/>one total order of events"]
  sched --> consumers["Consumers: naive, gap-aware,<br/>retransmit, snapshot + replay"]
  reference --> evaluator["Evaluator<br/>EqualityTracker, interval metrics"]
  consumers --> evaluator
  evaluator --> outputs[("trace.csv, deliveries.csv,<br/>summary.json, manifest.json")]
  outputs --> viewerdata["ravel-viewer-data"] --> page["docs/viewer.html"]
  tape --> bench["ravel-bench"] --> results[("results/bench/")]
```

- **Ground truth and observation are separate.** The reference book applies every source event at its source time. Consumers see only the deliveries and repairs that have arrived by the current simulated time ([`docs/SEMANTICS.md`](docs/SEMANTICS.md)).
- **Deterministic.** Integer ticks, lots and nanoseconds; one documented total order for simultaneous events; Ravel's own SplitMix64 for seeded faults. Two runs of a scenario give byte-identical files, which a test checks.
- **Recorded data.** Nasdaq TotalView-ITCH 5.0 is decoded as a stream and extracted for one instrument ([`docs/ITCH.md`](docs/ITCH.md)). Delivery timing and faults are simulated and labelled as simulated. Only a hand-written fixture is in the repository; Nasdaq's data stays outside it.

## Performance

Release build on an Apple M3. The full 2019-12-30 AAPL tape is 1,609,147 events ([`docs/BENCHMARKS.md`](docs/BENCHMARKS.md)).

| Workload (median) | Result | Source |
|---|---:|---|
| Apply every event to an empty book | 200.8 ms | [`bench.json`](results/bench/equality-tracker-2026-12-05/bench.json) |
| One `Book::apply`, p50 / p99 / p99.9 | 125 / 292 / 667 ns | [`bench.json`](results/bench/equality-tracker-2026-12-05/bench.json) |
| Full-day replay, retransmit policy | 8.28 s, down from 232.3 s | [after](results/bench/equality-tracker-2026-12-05/bench.json), [before](results/bench/baseline-2026-12-05/bench.json) |
| Full-day replay, snapshot + replay | 8.94 s, down from 221.9 s | [after](results/bench/equality-tracker-2026-12-05/bench.json), [before](results/bench/baseline-2026-12-05/bench.json) |

The speedup comes from one profiled change. Apple's `sample` put 97% of the repairing policies' time in a full comparison of two books after every event ([`results/bench/profile-2026-12-05/`](results/bench/profile-2026-12-05/sample-excerpt.txt)). `EqualityTracker` compares only the price levels changed since the books were last equal, and still gives exactly `a == b`. Each result directory holds every raw repetition, the hardware, the compiler flags and the scenario.

## Repository

| Path | Contents |
|---|---|
| `src/` | Matcher and book (`engine.hpp`), scheduler, scenario parser, replay and policies (`replay.cpp`), exports, ITCH decoder, benchmark and viewer tools |
| `tests/` | One CTest executable per area, using a `CHECK` macro; each test added since milestone 1 was shown to fail under a deliberate mutation |
| `scenarios/` | The canonical experiment, the five named fault scenarios and a recorded-tape scenario |
| `fixtures/` | Inputs, the hand-written ITCH fixture and reviewed golden outputs |
| `docs/` | Definitions ([`SEMANTICS.md`](docs/SEMANTICS.md)), hand checks, scenarios, ITCH, benchmarks, viewer, and the generated viewer page |
| `results/bench/` | Committed benchmark results |
| [`PROGRESS.md`](PROGRESS.md) | Status, decisions, verified facts with sources, and test history |

## Licence

MIT, see [`LICENSE`](LICENSE). The hand-written ITCH fixture is Ravel's own. Nasdaq's sample data is not included in the repository.
