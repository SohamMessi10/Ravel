# Named fault scenarios

The five scenarios required by the brief (milestone 2). All of them use `fixtures/canonical.txt` (30 sequences, see `docs/HAND_CHECK.md`) with:
- zero transit latency
- a 12 ms snapshot delay
- heartbeats off
- observation end `E` = 50 ms

The expected values below were calculated by hand from the input before the first run. `tests/named_scenarios_test.cpp` checks each one, and checks that every no-fault control is correct for all 50 ms.

Times are in ms. "Withheld" and "latent" are as defined in `docs/SEMANTICS.md`.

| Scenario file | Fault | Naive | Gap-aware | Snapshot + replay |
|---|---|---|---|---|
| `harmless_duplicate` | Second copy of seq 7 at 15 | Correct 50, 1 rejected copy | Correct 50, no gap | Correct 50, no gap |
| `self_healing_reorder` | Seq 6 and 7 swap delivery times | Wrong [10, 13) | Withheld [10, 13), resolved at 13 | Withheld [10, 13), stale snapshot ignored at 22 |
| `canonical_lost_cancel` | Seq 6 (best-bid cancel) dropped | Wrong [10, 50) | Wrong [10, 13), withheld [13, 50) | Wrong [10, 13), withheld [13, 25) |
| `lost_deep_update` | Seq 7 (deep bid 98) dropped | Latent [13, 50) | Latent [13, 15), withheld [15, 50) | Latent [13, 15), withheld [15, 27) |
| `undetectable_final_loss` | Seq 30 (deep ask 107, last event) dropped | Latent [44, 50), undetected | Same | Same |

Every interval not listed is correct.

These five use schema version 1, whose input is always timed commands. Schema version 2 adds a required `"format"` key to `input`: `"commands"` or `"event_tape"`. An event tape is a recorded tape from `ravel-itch-extract`; see `scenarios/itch_fixture_lost_add.json` and "Replaying a recorded tape" in `docs/ITCH.md`.

## Notes

- **Duplicate:** nothing is ever missing. The naive book refuses to add an order ID it already holds, so it skips the copy and counts it (`SEMANTICS.md` §13, #4).
- **Reorder:** sequence 7 arriving at 10 ms reveals that 6 is missing, and 6 arrives at 13 ms. Snapshot + replay asked for a snapshot at 10 ms. It arrives at 22 ms, when the consumer has already applied sequence 11, so it is stale and ignored (#5).
- **Deep update:** the best bid and best ask never differ from the reference, so the naive consumer is never visibly wrong. It is silently latent until the end. Detection comes from sequence 8 at 15 ms.
- **Final loss:** no later sequence exists to reveal the loss. With heartbeats on, the first heartbeat after 44 ms would detect it (`SEMANTICS.md` §9).
