# Results

Every result Ravel publishes, each linked to the committed run or benchmark it comes from. A CTest test regenerates each run and requires the same bytes. `doc_links` checks that every relative link in the README and `docs/` resolves.

The replay results come from synthetic fixtures with simulated delivery. They show how the policies behave, not how a real feed behaves. Times are in ms of simulated time; the observation window is [0, 50) ms.

## Canonical lost cancel

Sequence 6 (a cancellation that moves the best bid from 100 to 99) is dropped. The worked calculation is in [HAND_CHECK.md](HAND_CHECK.md). Outputs: [`fixtures/golden/canonical_lost_cancel/`](../fixtures/golden/canonical_lost_cancel/naive/summary.json), checked by `canonical_golden_outputs`.

| Policy | Wrong | Withheld | Correct | Detected | Trusted again | Run |
|---|---:|---:|---:|---:|---:|---|
| Naive | 40 | 0 | 10 | 13, not acted on | never | [summary](../fixtures/golden/canonical_lost_cancel/naive/summary.json), [trace](../fixtures/golden/canonical_lost_cancel/naive/trace.csv) |
| Gap-aware | 3 | 37 | 10 | 13 | unresolved at end | [summary](../fixtures/golden/canonical_lost_cancel/gap_aware/summary.json), [trace](../fixtures/golden/canonical_lost_cancel/gap_aware/trace.csv) |
| Retransmit (4 ms) | 3 | 4 | 43 | 13 | 17 | [summary](../fixtures/golden/canonical_lost_cancel/retransmit/summary.json), [trace](../fixtures/golden/canonical_lost_cancel/retransmit/trace.csv) |
| Snapshot + replay (12 ms) | 3 | 12 | 35 | 13 | 25 | [summary](../fixtures/golden/canonical_lost_cancel/snapshot_replay/summary.json), [trace](../fixtures/golden/canonical_lost_cancel/snapshot_replay/trace.csv) |

Each run's `summary.json` also holds its no-fault control (correct for all 50 ms) and the difference from it.

## Named fault scenarios

The five fault cases the brief requires. The expected values were calculated by hand ([SCENARIOS.md](SCENARIOS.md)), and `named_scenarios` asserts them. Each run is committed under `results/runs/<scenario>/` and checked by `results_<scenario>`. Every interval not listed is correct.

| Scenario | Naive | Gap-aware | Snapshot + replay |
|---|---|---|---|
| Harmless duplicate: a second copy of seq 7 at 15 | correct 50, 1 rejected copy ([run](../results/runs/harmless_duplicate/naive/summary.json)) | correct 50, no gap ([run](../results/runs/harmless_duplicate/gap_aware/summary.json)) | correct 50, no gap ([run](../results/runs/harmless_duplicate/snapshot_replay/summary.json)) |
| Self-healing reorder: seq 6 and 7 swap | wrong [10, 13) ([run](../results/runs/self_healing_reorder/naive/summary.json)) | withheld [10, 13), resolved at 13 ([run](../results/runs/self_healing_reorder/gap_aware/summary.json)) | withheld [10, 13); the stale snapshot at 22 is ignored ([run](../results/runs/self_healing_reorder/snapshot_replay/summary.json)) |
| Lost best-bid cancel (canonical) | wrong [10, 50) | wrong [10, 13), withheld [13, 50) | wrong [10, 13), withheld [13, 25) |
| Lost deep update: seq 7, a bid at 98 | latent [13, 50), never visibly wrong ([run](../results/runs/lost_deep_update/naive/summary.json)) | latent [13, 15), withheld [15, 50) ([run](../results/runs/lost_deep_update/gap_aware/summary.json)) | latent [13, 15), withheld [15, 27) ([run](../results/runs/lost_deep_update/snapshot_replay/summary.json)) |
| Undetectable final loss: seq 30 | latent [44, 50), undetected ([run](../results/runs/undetectable_final_loss/naive/summary.json)) | same ([run](../results/runs/undetectable_final_loss/gap_aware/summary.json)) | same ([run](../results/runs/undetectable_final_loss/snapshot_replay/summary.json)) |

"Latent" means the published quote matched the reference but the book behind it did not ([SEMANTICS.md](SEMANTICS.md)). The deep-update case is the one a spread check alone cannot see. The final loss needs a heartbeat or a later sequence to be detected.

## Snapshot delay

[viewer.html](viewer.html) holds every named scenario at snapshot delays from 1 to 20 ms. On the canonical scenario, snapshot + replay is withheld for exactly the delay and trusted again at 13 ms + delay; `viewer_data` checks this at 4, 12 and 20 ms ([VIEWER.md](VIEWER.md)).

## Performance

Release build on an Apple M3 (8 cores, 16 GB, macOS 15.5, AppleClang 17), on the full 2019-12-30 AAPL tape of 1,609,147 events. Medians over 10 repetitions (3 for each replay), after one warm-up ([BENCHMARKS.md](BENCHMARKS.md)).

| Workload | Before | After | Files |
|---|---:|---:|---|
| Apply every event to an empty book | 205.6 ms | 200.8 ms (code unchanged) | [before](../results/bench/baseline-2026-12-05/bench.json), [after](../results/bench/equality-tracker-2026-12-05/bench.json) |
| One `Book::apply`, p50 / p99 / p99.9 | 125 / 292 / 708 ns | 125 / 292 / 667 ns | same |
| Replay, naive | 12.5 s | 2.22 s | same |
| Replay, gap-aware | 4.64 s | 1.62 s | same |
| Replay, retransmit | 232.3 s | 8.28 s | same |
| Replay, snapshot + replay | 221.9 s | 8.94 s | same |

The change between the two is the profiled optimization ([profile excerpt](../results/bench/profile-2026-12-05/sample-excerpt.txt)). Raw repetitions: [before](../results/bench/baseline-2026-12-05/repetitions.csv), [after](../results/bench/equality-tracker-2026-12-05/repetitions.csv). Hardware: [before](../results/bench/baseline-2026-12-05/hardware.txt), [after](../results/bench/equality-tracker-2026-12-05/hardware.txt).

## Not published

The replay of the first 20,000 AAPL events with seeded drops (milestone 4) was run, but its outputs stay outside the repository with Nasdaq's data. So its numbers are not published here.
