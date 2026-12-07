# Ravel progress ledger

The project's single source of truth for status. Updated at the end of every milestone and whenever a bug is found.

Status words: **VERIFIED** (command output proves it), **IMPLEMENTED** (written, not yet proven), **BLOCKED**, **FAILED**.

## Phase

All seven milestones are complete: 1 (timed replay), 2 (fault scenarios), 3 (recovery policies), 4 (historical adapter), 5 (performance study), 6 (interactive replay) and 7 (portfolio release).

## Completed

| Item | Status | Evidence |
|---|---|---|
| Prototype imported unchanged (commit `dbd67cd`) | VERIFIED | 7 files, pushed to `main` |
| `make test` passes on macOS | VERIFIED | Both `PASS` lines; no warnings with `-Wall -Wextra -pedantic` |
| `make demo` matches the golden trace | VERIFIED | `diff -u fixtures/expected.csv timeline.csv` printed nothing |
| Prototype code review | VERIFIED | Five bugs found, filed as #1–#5 |
| Milestone 0: repository setup (#6) | VERIFIED | PR #7 merged as merge commit `74ebce4`; `git status` clean after build |
| Milestone 1.1: `docs/SEMANTICS.md` (#8) | VERIFIED | PR #9 merged as merge commit `206ae4c` |
| Milestone 1.2: CMake + CTest build (#10) | VERIFIED | 2/2 CTest tests pass in the `debug`, `release` and `asan` presets; ASan+UBSan flags confirmed in compile and link commands; the golden-test script returns exit 1 on a deliberately wrong file; `make test` and `make test PRESET=asan` pass from a clean build; `./ravel` output identical to `fixtures/expected.csv` |

| Milestone 1.3: `CHECK` macro and splitmix64 PRNG (#12, fixes #3) | VERIFIED | 3/3 CTest tests pass in all presets; a deliberately failing `CHECK` printed file, line and expression and exited 1; mutating one shift (30 to 29) made `random_tests` fail at `random_test.cpp:20`; `grep` finds no `std::` random engines, distributions or `std::shuffle` in `src` or `tests` |

| Milestone 1.4: timestamped int64 event model and FIFO-aware book (#14, fixes #2) | VERIFIED | Each commit passes 3/3 in all presets on its own; demo trace `IDENTICAL`; making `Book::operator==` ignore queue order made `engine_tests` fail at the FIFO check (`test.cpp:54`) |

| Milestone 1.5: replay scheduler with the documented total order (#16) | VERIFIED | 4/4 CTest tests pass in all presets; demo trace `IDENTICAL`; swapping the snapshot and heartbeat ranks made `scheduler_tests` fail at the exact-tie check (`scheduler_test.cpp:26`) |

| Milestone 1.6: strict JSON scenario parser with nlohmann/json v3.12.0 (#18) | VERIFIED | Archive SHA-256 matched the published value; 5/5 CTest tests in all presets with no warnings; renaming the unknown-key message made `scenario_tests` fail; demo trace `IDENTICAL` |

| Milestone 1.7: replay loop with interval metrics, in memory (#21) | VERIFIED | 6/6 CTest tests in all presets; hand-calculated durations match; making latent states count as correct made `replay_tests` fail at the latent check (`replay_test.cpp:74`); demo trace `IDENTICAL` |

| Milestone 1.8a: timed command input, run outputs and the `ravel-run` CLI (#23) | VERIFIED | 7/7 CTest tests in all presets; changing the FNV prime made `export_tests` fail; demo trace `IDENTICAL` |

| Milestone 1.8b: canonical lost-cancel scenario, `docs/HAND_CHECK.md`, hand-check and golden tests (#25) | VERIFIED | Snapshot + replay is wrong for exactly 3 ms and withheld for exactly 12 ms; naive is wrong for 40 ms (to the observation end); trace rows 10–25 ms reviewed against the hand check; 9/9 CTest tests in all presets; appending a line to a golden file made the golden test fail |

| Milestone 1.9: determinism test, two runs byte-identical including the manifest (#27) | VERIFIED | `canonical_determinism` passes in all presets (10/10 tests); a different commit in the second run made it fail on `manifest.json` |
| **Milestone 1 complete** | VERIFIED | Every brief §6 milestone 1 acceptance item has a passing CTest test: deterministic scheduler with tie tests, scenario file, timed trace and interval metrics, the hand-calculated 3 ms / 12 ms case, and byte-identical repeated runs |

| Milestone 2.1: reject duplicate JSON keys in scenario files (#19) | VERIFIED | Duplicates at the top level, in `input` and in `faults[0]` are rejected; the same key in different objects is accepted; disabling the check made `scenario_tests` fail |

| Milestone 2.2: the naive policy skips and counts mutations it cannot apply (#4) | VERIFIED | Losing the add of order 2 gives 1 rejected cancel, wrong for 8 ms then correct, with no crash; golden summaries gained `rejected_mutations: 0` and nothing else; 10/10 CTest tests in all presets |

| Fix #31: the CMake test scripts resolve relative paths against `WORKDIR` | VERIFIED | The manual determinism mutation with relative paths now reaches the file comparison and fails on `manifest.json`; 10/10 CTest tests in all presets |

| Milestone 2.3a: fault types and one delivery schedule shared by every policy (#33, fixes #5) | VERIFIED | 10/10 CTest tests in all presets with no warnings; golden summaries gained only `"lost": true` and `"stale_snapshots": 0`; turning reorder into a no-op made `replay_tests` fail at `replay_test.cpp:95` |

| Milestone 2.3b: seeded fault generation (#35) | VERIFIED | 10/10 CTest tests in all presets; golden outputs unchanged (the Block 1 output was not pasted, and a `-Wmissing-field-initializers` warning in `export_test.cpp` was merged unnoticed; see #39); making every seeded rule always hit made `replay_tests` fail at the seed-sensitivity check (`replay_test.cpp:192`) |

| Milestone 2.4: heartbeats carrying the next expected sequence (#37) | VERIFIED | 10/10 CTest tests in all presets; golden outputs unchanged; on `main` after the merge, making `Receiver::announce` a no-op made `replay_tests` fail at the lost-final-event heartbeat check (`replay_test.cpp:238`). Merged with the #39 warning still present |

| Fix #39: `export_test.cpp` initializes `Scenario::fault_rules` | VERIFIED | Clean rebuilds (`--clean-first`) in all three presets print no warnings; 10/10 CTest tests in all presets |

| Milestone 2.5: five named fault scenarios with hand-calculated outcomes (#41) | VERIFIED | New `named_scenarios` test; 11/11 CTest tests in all presets; clean rebuilds print no warnings; never delivering a duplicate's second copy made `named_scenarios` fail at `named_scenarios_test.cpp:55` (and `replay_tests` at `replay_test.cpp:110`) |
| **Milestone 2 complete** | VERIFIED | Every brief §6 milestone 2 item has a passing CTest test: single and burst loss, delay, duplicate, reorder, seeded generation, and the five named scenarios (`docs/SCENARIOS.md`) |

| Milestone 3.1: visible buffer overflow (fixes #1) | VERIFIED | 11/11 CTest tests in all presets; clean rebuilds print no warnings; golden summaries gained only `"buffer_overflows": 0`; removing the overflow count made `replay_tests` fail at `replay_test.cpp:165` |

| Milestone 3.2: retransmit recovery policy (#44) | VERIFIED | 11/11 CTest tests in all presets; clean rebuilds print no warnings; golden summaries gained only `"retransmit_requests": 0`; requesting buffered sequences too made `replay_tests` fail at `replay_test.cpp:249` |

| Milestone 3.3: tests for overlapping and old repairs (#46) | VERIFIED | 11/11 CTest tests in all presets; clean rebuilds print no warnings; hand-calculated timelines for two overlapping losses (snapshot + replay needs a second snapshot, trusted at 27 ms; retransmit trusted at 25 ms) and a late original overtaking its retransmission all passed first time. Re-requesting outstanding sequences was caught, but by the earlier 3.2 check (`replay_test.cpp:249`), which runs first, so the new checks' own failure was not isolated |

| Milestone 3.4a: retransmit in the canonical experiment (#48) | VERIFIED | Retransmit (4 ms delay) is wrong for 3 ms and withheld for 4 ms, trusted at 17 ms, against 12 ms withheld for snapshot + replay; the new golden `retransmit/` summary and trace row match `docs/HAND_CHECK.md`; the other golden directories are unchanged; 11/11 CTest tests in all presets with clean rebuilds and no warnings; delaying every retransmission by 1 ns failed `replay_tests`, `canonical_tests` and the golden test |

| Milestone 3.4b: milestone 3 acceptance test for all four policies (#50) | VERIFIED | New `recovery_acceptance` test; 12/12 CTest tests in all presets with clean rebuilds and no warnings; every hand-calculated timeline passed first time; installing stale snapshots made `recovery_acceptance` fail at `recovery_acceptance_test.cpp:74` (and three other suites) |
| **Milestone 3 complete** | VERIFIED | Every brief §6 milestone 3 item has a passing CTest test: four policies compared on the canonical experiment, full book equality after every repair, old snapshots and retransmissions, overlapping repairs, buffer overflow (snapshot + replay never catches up with capacity 2; retransmit does), and gaps unresolved at the end |

| Milestone 4.2: ITCH 5.0 adapter for one instrument (#52) | VERIFIED | New `itch_tests`; the engine commit alone passes 12/12 and the final state 13/13 in all presets with clean rebuilds and no warnings (`tools/verify.sh`); mapping X to execute made `itch_tests` fail at `itch_test.cpp:97` |

| Milestone 4.3: hand-written ITCH fixture with hand-checked book states (#54) | VERIFIED | New `itch_fixture` test; 14/14 in all presets with clean rebuilds and no warnings; giving the replacement 251 shares instead of 250 in the fixture made `itch_fixture` fail at `itch_fixture_test.cpp:61`. The fixture commit changes no code or test input, so its build equals the verified `main` |

| Milestone 4.4a: stream recorded ITCH days and extract one instrument (#56) | VERIFIED | New `itch_stream` and `itch_extract` tests; each of the two code commits passes on its own (15 and 16 tests) in all presets with clean rebuilds and no warnings. Replacing a buffered partial message instead of appending to it made `itch_stream` fail, and writing reduce as cancel made `itch_extract` fail. Nasdaq's 2019-12-30 sample day decoded with no rejection: 268744780 messages, `input_bytes` 8251407909 (equal to the decompressed size), AAPL locate 13, 1609147 AAPL events |

| Milestone 4.4b: replay recorded event tapes with simulated delivery (#58) | VERIFIED | New `event_tape`, `recorded_replay` and `recorded_determinism` tests; the three code commits pass on their own (17, 17 and 19 tests) in all presets with clean rebuilds and no warnings. Three mutations were caught: reading reduce as execute broke `event_tape`, ignoring the input format broke `scenario_tests`, and dropping seq 3 instead of 2 broke `recorded_replay`. The first 20,000 AAPL events of 2019-12-30 replayed under all four policies with seeded drops (11 gaps), and every repair's reconstruction check passed (outputs in `~/ravel-data/runs`) |
| **Milestone 4 complete** | VERIFIED | One documented feed format (ITCH 5.0, `docs/ITCH.md`), one redistributable hand-written fixture with hand-checked book states, and a user-supplied recorded day decoded with every unsupported message type counted; recorded and simulated fields are labelled in `summary.json` |

| Milestone 5.1: release-mode benchmark harness and baseline (#60) | VERIFIED | New `bench_tests` and `bench_smoke`; the two code commits pass on their own (20 and 21 tests) in all presets with clean rebuilds and no warnings. Rounding the nearest rank down broke `bench_tests`, and skipping the tape's last event in the timed loop broke `bench_smoke`. The baseline on the full 2019-12-30 AAPL tape (1609147 events; 10 repetitions, 3 for each replay) passed every per-repetition check and is committed in `results/bench/baseline-2026-12-05/` |

| Milestone 5.2: profiled optimization, compare only changed price levels (#62) | VERIFIED | `sample` put 97.0% of retransmit replay samples (50,333 of 51,865) on the full `book == reference` at `replay.cpp:346`. New `book_diff` test; the two code commits pass on their own (22 and 22 tests) in all presets with clean rebuilds and no warnings. Accepting a level present in only one book (b's side) broke `book_diff`, and not reporting reference changes broke `replay_tests`. Old and new `ravel-run` outputs are byte-identical on the first 20,000 AAPL events for all four policies. Medians on the full day: retransmit 232297 ms → 8281 ms (28.0×), snapshot + replay 221907 → 8942 ms (24.8×), naive 12535 → 2217 ms, gap-aware 4643 → 1616 ms, `book_apply` (unchanged code) 205 → 200 ms (`docs/BENCHMARKS.md`) |
| **Milestone 5 complete** | VERIFIED | A reproducible release-mode benchmark (`ravel-bench`, `docs/BENCHMARKS.md`) and one profiled optimization, with raw repetitions, hardware, compiler flags, workload size and before/after results in `results/bench/`, and every correctness check passing |

| Milestone 6.1: viewer data, every scenario at a sweep of snapshot delays (#64) | VERIFIED | New `viewer_data` and `viewer_data_smoke`; the two code commits pass on their own (23 and 24 tests) in all presets with clean rebuilds and no warnings. At the scenario's own 12 ms delay all twelve embedded canonical files equal the golden copies byte for byte; at 4 and 20 ms snapshot + replay is withheld for exactly the delay. Not applying the delay broke `viewer_data`, and ending the sweep one step early broke `viewer_data`. The five named scenarios and the ITCH fixture scenario at 1–20 ms: 6 scenarios at 20 delays each, 2554790 bytes of JSON |

| Milestone 6.2: SHA-256 and base64 for Content-Security-Policy hashes (#67) | VERIFIED | New `sha256` and `encoding`; the two code commits pass on their own (25 and 26 tests) in all presets with clean rebuilds and no warnings. RFC 6234's three SHA-256 vectors, RFC 4648's seven base64 vectors and the hand-worked hash-source for "abc" pass. Shifting σ0 by 4 instead of 3 broke `sha256`, and padding one byte with a single `=` broke `encoding` |

| Milestone 6.3: the single static viewer page (#69) | VERIFIED | New `page`; the code commits pass on their own (26, 27, 27 and 27 tests) in all presets with clean rebuilds and no warnings. Not escaping `<` and storing every text again both broke `page`. `docs/viewer.html` (461,739 bytes, five scenarios at 1–20 ms) was checked in Chrome from a local server, with no console errors: stepping, delay slider, Play, scenario selector, summaries, and the hand-checked values (canonical snapshot + replay withheld 12 ms at 12 ms and 4 ms at 4 ms; `lost_deep_update` naive latent 37 ms). The first check found seams between bands, overlapping marks, overflowing text and a double Space toggle, all fixed before the page was committed |
| **Milestone 6 complete** | VERIFIED | One static page in `docs/` with play/pause, event stepping, scrubbing, scenario and snapshot-delay controls; every plotted band and marker and every displayed value is a cell of an embedded `ravel-run` file and names its file and line; data escaped; a hash-based Content-Security-Policy; no network access |

| Milestone 7.1: continuous integration on macOS and Linux (#71) | VERIFIED | `.github/workflows/ci.yml` builds and tests debug, release and asan on `macos-15` (AppleClang) and `ubuntu-24.04` (GCC), failing on any compiler warning; all six jobs passed on the pull request (run 47624576520) |

| Milestone 7.2: README with reproduction commands and an architecture diagram (#73) | VERIFIED | The README's reproduction block, run as written after a fresh `git clone` of the pushed branch: configure, build, `ctest` (100% tests passed out of 27) and `ravel-run`, and the `cmp` loop printed nothing (all twelve canonical files byte-identical to the golden copies). CI passed on the pull request (run 47625167722) |

| Milestone 7.3: results page with every metric linked to its run (#75) | VERIFIED | New `doc_links` and four `results_<scenario>` tests; the two code commits pass on their own (28 and 32 tests) in all presets with clean rebuilds and no warnings. Resolving links against the working directory instead of the linking file broke `doc_links`, and changing one committed summary broke `results_lost_deep_update`. `docs/RESULTS.md` links every published number to a committed run or benchmark file. CI passed (run 47626499255) |
| **Milestone 7 complete** | VERIFIED | README with the canonical result and clean-checkout reproduction (run from a fresh clone), a Mermaid architecture diagram, CI on macOS and Linux for all presets, and a results page where every public metric links to its committed run, with a test that every link resolves |

| Release: MIT licence, public viewer, last open check (#77) | VERIFIED | `LICENSE` (MIT, Soham Chavan). GitHub Pages serves `docs/` from `main`; the published `viewer.html` at https://sohammessi10.github.io/Ravel/viewer.html is byte-identical to `docs/viewer.html`. Commit `0c522bd` (PR #11) tested on its own: make clean then make test passed (100% tests passed out of 1). CI passed (run 47627454307) |

| Viewer redesign 6.4: manifest in the viewer data, trace-derived durations (#79) | VERIFIED | New `trace_durations`; the two code commits pass on their own (32 and 33 tests) in all presets with clean rebuilds and no warnings. Hashing the wrong schedule text broke `viewer_data`, and starting the trace sum as publishing broke `trace_durations`. For all 16 runs of the five named scenarios, durations summed from trace rows equal `summary.json`. The embedded canonical manifest is byte-identical to `ravel-run`'s `manifest.json` for the same commit and holds no home directory, username or hostname. CI passed (run 47751554463) |
| Viewer redesign 6.5: self-hosted fonts (#81) | VERIFIED | Instrument Serif Regular, Geist and Geist Mono (variable) in `docs/assets/fonts/` with their SIL OFL 1.1 licence files and `SHA256SUMS` (Geist-Variable.ttf 169056 bytes, GeistMono-Variable.ttf 171948 bytes, InstrumentSerif-Regular.ttf 70012 bytes); the policy gains only `font-src 'self'`; `page` allows `url()` only for `assets/fonts/`. 33 tests in all presets with clean rebuilds and no warnings; dropping `font-src` broke `page`. CI passed (run 47753575461) |

## In progress

- Viewer redesign ("Live Replay", requested 2026-12-06): 6.4 data and 6.5 fonts done. Next: 6.6 the page, 6.7 README and docs.

## Open verification items

- None. The `0c522bd` item from PR #11 was run on 2026-12-06: make clean then make test passed (100% tests passed out of 1).

## Next

Viewer redesign, after the brief's milestones: the "Live Replay" design (Instrument Serif, Geist, Geist Mono; a step chart of exchange and consumer prices with wrong, latent and withheld bands; an engine strip; live counters), drawn only from the embedded run files, keeping the snapshot-delay control, event stepping, the hash-based policy and no network access.

1. Done 2026-12-06 (#79): `manifest_json` per scenario in the viewer data; `trace_durations`
2. Done 2026-12-06 (#81): self-hosted fonts with their licences; `font-src 'self'`
3. 6.6: the page
4. 6.7: README and `docs/VIEWER.md`

Milestone 7 (portfolio release). Acceptance: README, architecture diagram, CI, reproduction commands and a results page; another person can reproduce the canonical experiment from a clean checkout, and every public metric links to its run.

1. Done 2026-12-06 (#71): CI on `macos-15` and `ubuntu-24.04`, all three presets, warnings fail the build
2. Done 2026-12-06 (#73): README with the canonical result, clean-checkout reproduction (run from a fresh clone), an architecture diagram and the benchmark headline, each number linked to its file
3. Done 2026-12-06 (#75): `docs/RESULTS.md`, committed runs of the named scenarios in `results/runs/` with byte-comparison tests, and `doc_links`

Milestone 6 (interactive replay) finished on 2026-12-06 with #64 (viewer data), #67 (CSP hashing) and #69 (`docs/viewer.html`).

Milestone 5 (performance study) finished on 2026-12-05 with #60 (`ravel-bench`, baseline) and #62 (profiled optimization, `EqualityTracker`).

Milestone 4 (historical adapter) finished on 2026-12-04 with #52, #54, #56 and #58 (ITCH 5.0 facts, decoder, hand-written fixture, streaming extract, recorded tape replay). LOBSTER was dropped on 2026-12-01 because its documentation and samples are behind a sign-in.

## Known bugs

| Issue | Summary | Planned fix |
|---|---|---|

Fixed:

| Issue | Summary | Fixed by |
|---|---|---|
| #65 | `tools/mutate.sh` could test a stale binary: the 6.1 sweep mutation ran right after the previous mutation's restore rebuild and was reported not caught. GNU Make 3.81 here did not recompile a source touched in the same second as its build (right after a build, 0 of 3 touches recompiled; 1 s later, 1 of 1) | `mutate.sh` waits one second before applying the mutation and before restoring the file; both 6.1 mutations were then caught |
| #3 | The seeded test workload depended on `std::shuffle`'s implementation-defined draw count | Milestone 1.3: `ravel::SplitMix64` and `ravel::shuffle` (#12) |
| #2 | `Book` keyed orders by ID and ignored FIFO order within a price level | Milestone 1.4: per-level FIFO ladders and queue-order equality (#14) |
| #4 | The naive consumer crashed on a mutation for an order it never saw | Milestone 2.2: skipped and counted as `rejected_mutations` (`SEMANTICS.md` §13) |
| #5 | `Receiver::restore` threw on a snapshot older than `applied` | Milestone 2.3a: returns `false`, changes nothing, counted as `stale_snapshots` (`SEMANTICS.md` §13) |
| #1 | `Receiver` silently dropped out-of-order events when its buffer was full, leaving the consumer withheld with no visible cause | Milestone 3.1: `receive` returns `Receipt::overflow`; counted as `buffer_overflows` and traced as `overflow_dropped` (`SEMANTICS.md` §13) |
| #39 | `export_test.cpp` built with a `-Wmissing-field-initializers` warning after `Scenario::fault_rules` was added (#36) | The initializer sets `fault_rules`; verification now rebuilds with `--clean-first` so every file's warnings show |
| #31 | `run_twice.cmake` and `compare_run.cmake` found no files when given relative paths | `cmake_path(ABSOLUTE_PATH … BASE_DIRECTORY WORKDIR NORMALIZE)` on every path input |
| #19 | The scenario parser accepted duplicate JSON keys, whose value nlohmann/json leaves unspecified | Milestone 2.1: a parser callback rejects any repeated key within one object |

## Verified facts

Checked against official docs on 2026-11-13. Reuse these instead of re-checking; re-verify only on a tool upgrade.

| Fact | Source |
|---|---|
| `gh repo create/view/edit`, `gh issue create --title --label --body-file`, `gh pr create --base --head --title --body-file` (passing `--head` for a pushed branch skips the push prompt), `gh pr merge <n> --merge --delete-branch`; `gh repo edit --enable-squash-merge=false` style toggles | https://cli.github.com/manual/ |
| Presets schema 6 needs CMake 3.25; schema 13 needs 4.5. `generator` is optional (schema 3 and later). Test presets: `output.outputOnFailure`, `execution.noTestsAction` | https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html |
| CMake 4.0 removed compatibility with versions below 3.5; 3.31 deprecates below 3.10 | https://cmake.org/cmake/help/latest/command/cmake_minimum_required.html |
| `add_test(NAME … COMMAND <target>)` replaces a target name with the built executable's path | https://cmake.org/cmake/help/latest/command/add_test.html |
| `cmake -E compare_files` exits 0 if the files are the same, 1 if they differ, 2 on invalid arguments; in `cmake -D… -P script`, `-D` must come before `-P` | https://cmake.org/cmake/help/latest/manual/cmake.1.html |
| `execute_process` `OUTPUT_FILE` attaches the last command's stdout; `RESULT_VARIABLE` holds its exit code | https://cmake.org/cmake/help/latest/command/execute_process.html |
| ASan: `-fsanitize=address` at compile and link; `-fno-omit-frame-pointer` gives better stack traces | https://clang.llvm.org/docs/AddressSanitizer.html |
| UBSan continues after a report by default; `-fno-sanitize-recover=…` makes it exit | https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html |
| splitmix64: increment `0x9e3779b97f4a7c15`, shifts 30/27/31, multipliers `0xbf58476d1ce4e5b9` and `0x94d049bb133111eb`; public domain | https://prng.di.unimi.it/splitmix64.c |
| splitmix64, seed 1234567, first five outputs: 6457827717110365317, 3203168211198807973, 9817491932198370423, 4593380528125082431, 16408922859458223821 | https://rosettacode.org/wiki/Pseudo-random_numbers/Splitmix64 |
| Homebrew `cmake` 4.5.0 has an arm64 Sequoia bottle | https://formulae.brew.sh/formula/cmake |
| FNV-1a 64: offset basis `0xcbf29ce484222325`, prime `0x100000001b3`, xor then multiply. Test vectors "" → `cbf29ce484222325`, "a" → `af63dc4c8601ec8c`, "foobar" → `85944171f73967e8` (the vectors were read from a summary; `export_tests` passes against them) | https://datatracker.ietf.org/doc/html/draft-eastlake-fnv (RFC 9923) |
| `cmake_path(ABSOLUTE_PATH <var> [BASE_DIRECTORY <dir>] [NORMALIZE])` (added in 3.20) evaluates a relative path against the base, which defaults to `CMAKE_CURRENT_SOURCE_DIR`; in `cmake -P` mode that variable is the current working directory | https://cmake.org/cmake/help/latest/command/cmake_path.html, https://cmake.org/cmake/help/latest/variable/CMAKE_CURRENT_SOURCE_DIR.html |
| `configure_file(<in> <out> @ONLY)` replaces only `@VAR@`, rewrites the output only when its content changes, and treats a relative output path as relative to `CMAKE_CURRENT_BINARY_DIR` | https://cmake.org/cmake/help/latest/command/configure_file.html |
| nlohmann/json latest stable is v3.12.0 (2025-04-11); `json.tar.xz` SHA-256 is `42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa` | https://github.com/nlohmann/json/releases |
| nlohmann/json FetchContent: `FetchContent_Declare(json URL …/v3.12.0/json.tar.xz)`, `FetchContent_MakeAvailable(json)`, link `nlohmann_json::nlohmann_json`; the archive has no tests, so they are not built | https://json.nlohmann.me/integration/cmake/ |
| `FetchContent_MakeAvailable` added in 3.14; the `SYSTEM` keyword in 3.25; `EXCLUDE_FROM_ALL` in 3.28 | https://cmake.org/cmake/help/latest/module/FetchContent.html |
| `json::parse` throws `json::parse_error` on invalid input; comments are rejected unless `ignore_comments` is set. The page does not say how duplicate keys are handled | https://json.nlohmann.me/api/basic_json/parse/ |
| With repeated object keys, which value nlohmann/json keeps is unspecified | https://json.nlohmann.me/api/basic_json/object_t/ |
| Parser callback: `bool(int depth, parse_event_t event, basic_json& parsed)`; events `object_start`, `object_end`, `array_start`, `array_end`, `key`, `value`; for `key`, `parsed` is the decoded name, with one event per occurrence; an exception thrown in the callback propagates out of `parse()` | https://json.nlohmann.me/api/basic_json/parser_callback_t/, https://json.nlohmann.me/features/parsing/parser_callbacks/ |
| ITCH 5.0 spec revision used: latest log entry "April 28, 2023: Nasdaq TotalView-ITCH Version 5.0" (Appendix A, p. 22) | https://www.nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/NQTVITCHSpecification.pdf |
| ITCH 5.0 data types: integers are big-endian (network byte order) and unsigned unless noted; alpha fields are ASCII, left-justified, right-padded with spaces; Price(4) has 4 implied decimal places, maximum 200,000.0000 (`0x77359400`); timestamps are nanoseconds since midnight (p. 4) | same PDF |
| ITCH 5.0 architecture: messages are variable length by type; the spec gives payloads only, delivered over SoupBinTCP, compressed SoupBinTCP or MoldUDP64. Stock Locate is assigned daily from 1 via Stock Directory, fixed intraday, at the same position in every message, and 0 for non-stock messages (p. 3) | same PDF |
| ITCH 5.0 common header in every message: Message Type at offset 0 (1 byte), Stock Locate 1 (2), Tracking Number 3 (2), Timestamp 5 (6) (pp. 4–20) | same PDF |
| ITCH 5.0 order messages. **A** (36 bytes): Order Ref 11 (8), Buy/Sell 19 (1, "B"/"S"), Shares 20 (4), Stock 24 (8), Price 32 (4, Price(4)). **F** (40): as A plus Attribution 36 (4). **E** (31): Order Ref 11 (8), Executed Shares 19 (4), Match Number 23 (8). **C** (36): as E plus Printable 31 (1, "Y"/"N"), Execution Price 32 (4). **X** (23): Order Ref 11 (8), Cancelled Shares 19 (4). **D** (19): Order Ref 11 (8). **U** (35): Original Order Ref 11 (8), New Order Ref 19 (8), Shares 27 (4, new total displayed), Price 31 (4) (pp. 13–16) | same PDF |
| ITCH 5.0 modify rules: modify messages deduct shares from the Add Order with the same reference, and their effects are cumulative; an order whose display shares reach zero is removed. Replace removes all remaining shares of the original order and gives a new reference "used henceforth"; side, stock and MPID are carried over from the original Add (pp. 14–16) | same PDF |
| ITCH 5.0 messages that do not change the displayed book: **P** Trade (44 bytes) reports non-displayable matches and "may be ignored by firms just looking to build and track the Nasdaq execution system display"; its Order Ref is zero. **Q** Cross Trade (40). **B** Broken Trade (19): "may ignore these messages" when only building a book (pp. 16–18) | same PDF |
| ITCH 5.0 other message lengths (computed from the last field's offset + length): S 12, R 39, H 25, Y 20, L 26, V 35, W 12, K 28, J 35, h 21, I 50, N 20, O 48. Stock Directory **R** has Stock at 11 (8); Stock Trading Action **H** has Stock 11 (8), Trading State 19 (1: "H" halted, "P" paused, "Q" quotation only, "T" trading) (pp. 4–20) | same PDF |
| `gh issue list --state --search --limit --json number --jq`; `gh pr merge [<number> \| <url> \| <branch>] --merge --delete-branch` | https://cli.github.com/manual/gh_issue_list, https://cli.github.com/manual/gh_pr_merge |
| `git stash push --include-untracked` stashes untracked files and cleans them; ignored files need `--all`; `pop` is the inverse of `push` | https://git-scm.com/docs/git-stash |
| GitHub contributions: issues, PRs, reviews and commits count only in a standalone repository (not a fork); commits only with an email linked to the account and on the default branch | https://docs.github.com/en/account-and-profile/setting-up-and-managing-your-github-profile/managing-contribution-settings-on-your-profile/why-are-my-contributions-not-showing-up-on-my-profile |
| Nasdaq's public ITCH 5.0 sample days are listed without sign-in; the smallest is `12302019.NASDAQ_ITCH50.gz` (3,524,013,057 bytes), each with an `.md5sum` | https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/ |
| Observed 2026-12-04 in the first 2,621,440 decompressed bytes of `12302019.NASDAQ_ITCH50.gz` (hex dump reviewed): each message is a 2-byte big-endian length then the message, matching Ravel's framing. The file starts with S (length 12, event code `O`), then R messages (length 39) with locates 1, 2, 3, … for A, AA, AAAU, … | same directory (data, not documentation) |
| Nasdaq's listing links `12302019.NASDAQ_ITCH50.gz.md5sum` (72 bytes), but the server answers 404 for it (2026-12-04), so the download is checked by size and by gzip's own trailer instead | https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/ |
| gzip trailer: CRC32 is "a Cyclic Redundancy Check value of the uncompressed data"; ISIZE is "the size of the original (uncompressed) input data modulo 2^32" (§2.3.1) | https://www.rfc-editor.org/rfc/rfc1952 |
| Observed 2026-12-04 (Apple gzip 457.120.3; the GNU manual was unreachable): `12302019.NASDAQ_ITCH50.gz` is 3,524,013,057 bytes, MD5 `23514ef98821448a3f8f4c5b4095f3f5`, `gzip -t` OK, 8,251,407,909 bytes decompressed (`gzip -dc \| wc -c`) | the file itself (data, not documentation) |
| curl: `-C -` resumes from the size of the existing output file; `-f` fails on HTTP errors; `-o` names the output; `-#` shows a progress bar; `--retry` covers only transient errors | https://curl.se/docs/manpage.html |
| `istream::read` at end of input calls `setstate(failbit\|eofbit)`; `gcount()` returns the number of characters the last unformatted input extracted | https://en.cppreference.com/w/cpp/io/basic_istream/read, https://en.cppreference.com/w/cpp/io/basic_istream/gcount |
| `gh issue list` without `--search` lists through the API, so a just-created issue appears at once; `--search` goes through GitHub search, which missed a just-created issue on 2026-12-04 (observed) | https://cli.github.com/manual/gh_issue_list |
| `std::from_chars` (integers): on success `ptr` points at the first character not matching and `ec` is value-initialized; no match gives `errc::invalid_argument`; out of range gives `errc::result_out_of_range`; only `-` is recognized as a sign, and only for signed types | https://en.cppreference.com/w/cpp/utility/from_chars |
| Homebrew `poppler` 26.11.0 has an arm64 Sequoia bottle and provides `pdftotext` and `pdftoppm` | https://formulae.brew.sh/formula/poppler |
| `std::chrono::steady_clock` is "a monotonic clock" whose time between ticks is constant, "most suitable for measuring intervals"; `is_steady` is always true. `high_resolution_clock` may be an alias of `system_clock`, which is not monotonic | https://en.cppreference.com/w/cpp/chrono/steady_clock, https://en.cppreference.com/w/cpp/chrono/high_resolution_clock |
| macOS `getrusage(RUSAGE_SELF, …)`: `ru_maxrss` is "the maximum resident set size utilized (in bytes)"; `<sys/resource.h>` marks every field except `ru_utime`/`ru_stime` as implementation defined | macOS SDK man page `usr/share/man/man2/getrusage.2` and header `usr/include/sys/resource.h` (Command Line Tools SDK) |
| `sysctl -n` prints values without names; `sw_vers` with no options prints ProductName, ProductVersion and BuildVersion | macOS SDK man pages `man8/sysctl.8` and `man1/sw_vers.1` |
| `sample <pid> [duration [samplingInterval]] -file <path>`: suspends the process at each interval (default 1 ms), records every thread's call stack, and reports a call tree; duration in seconds, default 10 | macOS SDK man page `man1/sample.1` |
| `add_test(NAME … COMMAND … [WORKING_DIRECTORY <dir>])`; without it the test runs in `CMAKE_CURRENT_BINARY_DIR` | https://cmake.org/cmake/help/latest/command/add_test.html |
| SHA-256: pad with a 1 bit, k zero bits (ℓ + 1 + k ≡ 448 mod 512) and ℓ as a 64-bit number; Ch, Maj, Σ0 = ROTR 2, 13, 22; Σ1 = ROTR 6, 11, 25; σ0 = ROTR 7, 18, SHR 3; σ1 = ROTR 17, 19, SHR 10; the 64 constants K and the initial H(0) (6a09e667 … 5be0cd19); W_t = σ1(W_t−2) + W_t−7 + σ0(W_t−15) + W_t−16; T1 = h + Σ1(e) + Ch(e,f,g) + K_t + W_t, T2 = Σ0(a) + Maj(a,b,c); addition mod 2^32 (§4.1.2, 4.2.2, 5.1.1, 5.3.3, 6.2.2) | https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.180-4.pdf |
| SHA-256 test vectors: "abc" → `ba7816bf…15ad`; "abcdbcdecdef…nopq" (56 bytes) → `248d6a61…06c1`; "a" × 1,000,000 → `cdc76e5c…2cd0` (NIST's example-values page answered 503 on 2026-12-06) | https://www.rfc-editor.org/rfc/rfc6234 §8.5 |
| Base64: alphabet A–Z, a–z, 0–9, `+` (62), `/` (63), pad `=`; vectors "" → "", "f" → `Zg==`, "fo" → `Zm8=`, "foo" → `Zm9v`, "foob" → `Zm9vYg==`, "fooba" → `Zm9vYmE=`, "foobar" → `Zm9vYmFy` | https://www.rfc-editor.org/rfc/rfc4648 §4, §10 |
| CSP3: `hash-source = "'" hash-algorithm "-" base64-value "'"` with sha256, sha384 or sha512; inline script and style are allowed by a matching hash-source; `<meta http-equiv="Content-Security-Policy">` is supported, but not `frame-ancestors`, `report-uri`, `sandbox` or Report-Only there, and a meta policy does not cover content before it; `'unsafe-hashes'` is needed for event handlers and style attributes to match hashes | https://www.w3.org/TR/CSP3/ (§2.3.1, §3.3, §1.3, §6.1.10, §6.1.13) |
| HTML "prepare the script element": the source text is the element's child text content (step 7); a type that is not a JavaScript MIME type, `module`, `importmap` or `speculationrules` returns at step 15, before the CSP inline check (step 23); `script-open` (`<script` in any case) and `<!--` are restricted inside script contents | https://html.spec.whatwg.org/multipage/scripting.html |
| MDN: hashes are taken over the element's contents without the tags, and "capitalization and whitespace matter"; hashes allow inline scripts and styles "but not event handlers" | https://developer.mozilla.org/en-US/docs/Web/HTTP/Reference/Headers/Content-Security-Policy/script-src, …/style-src |
| `actions/checkout` latest release v7.0.1 (2026-07-20); workflow keys `on.push.branches`, `on.pull_request.branches`, top-level `permissions`, `concurrency` with `cancel-in-progress: true`, `strategy.matrix` and `fail-fast` (default true), `runs-on`, `timeout-minutes` (default 360); `run` steps use `bash -e {0}` on Linux and macOS | https://github.com/actions/checkout/releases, https://docs.github.com/en/actions/writing-workflows/workflow-syntax-for-github-actions |
| Runner labels `macos-15` (arm64; image macOS 15.8.2 with CMake 4.5.1, Xcode 16.4 default, Clang 17.0.0) and `ubuntu-24.04` (CMake 3.31.6, GNU C++ 12.4/13.3/14.2, make 4.3); `macos-latest` maps to macOS 26 and `ubuntu-latest` is announced to move to 26.04, so fixed labels are used | https://docs.github.com/en/actions/reference/runners/github-hosted-runners, https://github.com/actions/runner-images |
| `gh run list --branch --limit --json databaseId --jq`; `gh run watch <run-id> --exit-status --compact`; `gh run view <run-id> --log-failed` | https://cli.github.com/manual/gh_run_list, https://cli.github.com/manual/gh_run_watch, https://cli.github.com/manual/gh_run_view |
| `cmake --build --preset <p> --parallel [<jobs>]` (3.12); without a count the build tool's default is used | https://cmake.org/cmake/help/latest/manual/cmake.1.html |
| Instrument Serif (`ofl/instrumentserif/InstrumentSerif-Regular.ttf`, "Copyright 2022 The Instrument Serif Project Authors"), Geist (`ofl/geist/Geist[wght].ttf`) and Geist Mono (`ofl/geistmono/GeistMono[wght].ttf`, "Copyright 2024 The Geist Project Authors") are each "licensed under the SIL Open Font License, Version 1.1" (their `OFL.txt`); the upstream repositories `Instrument/instrument-serif` and `vercel/geist-font` say the same | https://github.com/google/fonts/tree/main/ofl/instrumentserif, https://github.com/google/fonts/tree/main/ofl/geist, https://github.com/google/fonts/tree/main/ofl/geistmono, https://github.com/Instrument/instrument-serif, https://github.com/vercel/geist-font |
| CSP `font-src` "specifies valid sources for fonts loaded using @font-face"; `@font-face` `src: url(…) format(truetype) tech(variations)` for variable fonts; `font-display: swap` gives an extremely small block period and an infinite swap period | https://developer.mozilla.org/en-US/docs/Web/HTTP/Reference/Headers/Content-Security-Policy/font-src, https://developer.mozilla.org/en-US/docs/Web/CSS/@font-face/src, https://developer.mozilla.org/en-US/docs/Web/CSS/@font-face/font-display |
| MIT licence text and the template line "Copyright <YEAR> <COPYRIGHT HOLDER>" | https://opensource.org/license/mit |
| Pages REST: `POST /repos/{owner}/{repo}/pages` with `source.branch` and `source.path` (`/` or `/docs`) and `build_type` `legacy` (built from a branch) or `workflow`; `GET` returns `html_url` and `status` (`built`, `building`, `errored`, null); needs an administrator, maintainer or the Pages permission; a site can publish from a branch's `/docs` folder, rebuilt on each push to it | https://docs.github.com/en/rest/pages/pages, https://docs.github.com/en/pages/getting-started-with-github-pages/configuring-a-publishing-source-for-your-github-pages-site |
| `gh api -X <method>`, `-f key=value` (string), `-F key=value` (typed); nested fields as `key[subkey]=value`; adding fields switches the method to POST | https://cli.github.com/manual/gh_api |
| Mermaid on GitHub: a fenced code block with the `mermaid` identifier renders in issues, discussions, pull requests, wikis and Markdown files; flowchart syntax `flowchart LR`, `id["text"]`, `id[("text")]` (cylinder), `subgraph id [title] … end`, and a lowercase `end` inside a label breaks the chart | https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/creating-diagrams, https://mermaid.js.org/syntax/flowchart.html |
| Workflow badge: `https://github.com/OWNER/REPOSITORY/actions/workflows/WORKFLOW-FILE/badge.svg` | https://docs.github.com/en/actions/how-tos/monitor-workflows/add-a-status-badge |
| `git clone --branch <name>` sets the new HEAD to that branch; `--depth <n>` makes a shallow clone | https://git-scm.com/docs/git-clone |
| `python -m http.server [OPTIONS] [port]`: `--bind`/`-b` (3.4; default all interfaces), `--directory`/`-d` (3.7; default the current directory); "not recommended for production" | https://docs.python.org/3/library/http.server.html |
| `is_number_integer()` is true for signed and unsigned integers and false for floats; `is_number_unsigned()` is true only for unsigned; `get<int64_t>()` on a float truncates and does not check range | https://json.nlohmann.me/api/basic_json/is_number_integer/, https://json.nlohmann.me/api/basic_json/get/ |

## Decisions

| Decision | Why |
|---|---|
| C++20, one instrument, one process | Keeps the experiment about feed recovery, not infrastructure |
| CMake + CTest as the real build; `make` targets kept as wrappers | Multiple configurations (Debug, Release, ASan+UBSan) and CI, without breaking the original commands |
| Dependencies through FetchContent pinned to a release tag; nlohmann/json only | Reproducible builds with nothing to install by hand |
| Integer ticks, integer quantities, int64 nanoseconds (exported as labelled ms) | Exact comparisons and byte-identical outputs; no floating-point drift |
| Our own seeded PRNG, not `std::` distributions | Standard-library distributions and `std::shuffle` differ across implementations (see #3) |
| Strict JSON scenario files | A typo in a scenario must fail loudly, not silently change an experiment |
| `runs/` is generated and ignored; committed results go in `results/` | Runs are reproducible from scenarios, and only published results need to be versioned |
| Nasdaq TotalView-ITCH 5.0 for historical data (replaced LOBSTER on 2026-12-01), with simulated delivery sequences labelled as simulated | LOBSTER's format documentation and samples are now behind a sign-in, so its format could not be verified from a public official source; Nasdaq publishes the ITCH 5.0 specification. Recorded messages are replayed through our own simulated delivery, so we make no packet-loss claims about the real feed |
| Work flows issue, branch, small commits, PR, merge commit (squash and rebase disabled) | Each building commit stays on `main` with its reasoning; PRs stay reviewable |
| CMake presets (schema 6, CMake 3.25 or later): `debug`, `release`, `asan`, each building into `build/<preset>` | One command per configuration, locally and in CI; 3.25 is the minimum CMake that reads schema 6 |
| ASan+UBSan uses `-fno-sanitize-recover=undefined` | Otherwise UBSan prints a report and continues, and the test still passes |
| The Release preset uses CMake's default `-O3 -DNDEBUG`; the prototype Makefile used `-O2` | The code has no `assert`s, so `NDEBUG` changes nothing today. Benchmarks (milestone 5) record the exact flags. |
| The demo golden test byte-compares with `cmake -E compare_files`, without `--ignore-eol` | Byte-identical output is the requirement, so line endings count |
| No test framework; a `CHECK` macro plus one CTest test per executable | The prototype's single-binary setup was adequate once failures report file, line and expression. A framework would be a dependency without a current need. |
| splitmix64 as the only PRNG, written from Vigna's public-domain reference | 64-bit state, passes BigCrush, a few lines, and fully specified by unsigned arithmetic. Known-answer tests use values printed by the compiled reference, cross-checked with Rosetta Code. |
| Bounded draws use rejection (threshold `2^64 mod bound`) | `r % bound` favours small values; rejection is unbiased and still deterministic for a seed |
| `Price`, `Qty`, `Time` are `std::int64_t`; `Event` carries source time | Exact integer comparisons, and room for scaled real-feed prices (the ITCH price scaling gets verified in milestone 4). The exchange rejects decreasing time before changing any state, so a rejected call never consumes a sequence number. |
| The untimed demo fixture stamps every event with time 0 | It has no timestamps; timed scenarios (milestone 1) replace it, and the golden trace does not print time |
| The scheduler is a `std::map` keyed by (time, class, sequence, occurrence) with a defaulted `<=>` | Keys must be unique and totally ordered. A map detects duplicates and gives a defined order; `std::priority_queue` does neither. The struct's member order is the tie-break rule. |
| Scenario schema v1: every field required, times in integer ns, input identified by path plus FNV-1a 64-bit hash, `faults` limited to `drop` for now | Strictness catches typos. FNV-1a detects a changed input file; it is an identity check, not a security hash. |
| nlohmann/json pinned by URL plus `URL_HASH SHA256` and fetched as `SYSTEM`; parsing lives in one static library | A changed or tampered archive fails the configure step; the library's headers do not trip our warnings; only one file includes the JSON headers |
| `snapshot_replay` captures the snapshot from the reference at the moment the gap is detected; it arrives after `snapshot_delay_ns`, and another is requested if a gap remains after installing it | The simplest snapshot service. Delayed and stale snapshots are milestone 3 work. |
| Golden outputs (`fixtures/golden/`) cover `trace.csv`, `deliveries.csv` and `summary.json`, but not `manifest.json` | The manifest records the build, which differs between presets. The golden files were generated once, then checked against `docs/HAND_CHECK.md` and an independent assertion test before being committed. |
| In the canonical timed run, the snapshot covers sequences 1–7 (captured at detection, 13 ms) | The prototype hard-coded "through 8". With timing explicit, capture at detection is the defined behaviour; `docs/HAND_CHECK.md` explains the difference. |
| `ravel-run` takes the git commit as an argument, and resolves scenario paths relative to the current directory (the repository root) | A commit baked in at configure time goes stale after the next commit. Run outputs never contain absolute paths. |
| Every policy's run is paired with a control: the same scenario with the faults cleared. `summary.json` reports run, control and `effect_vs_control` | The brief requires each fault's effect to be measured against a no-fault run with the same latency |
| Reconstruction checks rebuild the reference from sequence 1 up to the consumer's applied sequence | Simple and obviously correct, at O(n) per check. Revisit at LOBSTER scale if profiling shows it matters. |
| Processing never goes backwards: a new key must be greater than the last processed key | Metrics come from change points in processed order, so a late insertion must not rewrite what happened at an earlier key (`SEMANTICS.md` §3) |
| `Book` stores FIFO ladders plus an ID index; equality compares only the ladders | Queue order is part of correctness. The index is derived data, so it is excluded from equality and guarded by an "out of sync" error. |
| A `reduce` event kind for partial cancels (ITCH X); `cancel` still removes exactly the remaining shares | A partial cancel is neither a full cancel nor a trade; keeping `cancel` strict keeps the naive policy's rejected-mutation behaviour unchanged |
| ITCH input framing: 2-byte big-endian length + one message; replace = cancel + add at the back of the level; Ravel sequence numbers; ITCH timestamps; Price(4) ticks of $0.0001 (`docs/ITCH.md`) | The spec defines payloads only; it gives the replacement a new reference with no queue position, and ITCH payloads carry no sequence numbers |
| `tools/verify.sh` and `tools/mutate.sh`; each round is one script that stops at the first failure | One command and a short paste per round; a mutation check always restores the file |
| `mutate.sh` sleeps one second before each file change instead of forcing a clean rebuild (#65) | Make 3.81 here judges freshness to the second; a one-second wait makes every change newer than any earlier output at the cost of two seconds per mutation, where a clean debug rebuild costs far more |
| Scenario schema 2 adds a required `input.format` (`commands` or `event_tape`); schema 1 files stay valid and mean commands. A recorded tape is used as given (no matcher), and `summary.json` gets a `provenance` object only for event tapes | Existing scenarios, golden outputs and manifests are unchanged; recorded and simulated fields are separated where the results are read |
| `run_replay` decides correct versus latent with `EqualityTracker`, which compares only the price levels changed since the books were last equal | The profile put 97% of the repairing policies' time in full book comparisons; the tracker gives exactly `a == b` because every change to either book is reported to it |
| Benchmarks report nearest-rank medians and percentiles over measured repetitions after one warm-up, keep every repetition in `repetitions.csv`, and report timer overhead beside per-event latency instead of subtracting it | Nearest-rank values are real samples, so nothing is invented by interpolation; the overhead is a distribution, so subtracting one number from each sample would be wrong |
| The viewer embeds the exact `trace.csv`, `deliveries.csv` and `summary.json` text for each scenario and snapshot delay, precomputed by `ravel-viewer-data`, and computes no metric itself | The brief requires every displayed value to trace to an exported event or interval; a static page cannot run the engine, and embedding the files' own text makes each value a cell of a file `ravel-run` writes |
| Fonts are self-hosted TrueType files from Google Fonts' repository, not woff2 and not a font CDN | The project rule is no CDN, and `font-src 'self'` is the smallest policy change; the TrueType paths and licences were checked in that repository, while the upstream woff2 paths were only partly checked |
| MIT licence, copyright Soham Chavan; the viewer is published with GitHub Pages from `main:/docs` (branch build), and the published file is checked byte for byte against the repository copy | The licence was decided at the start; a public URL lets a reader use the viewer without cloning, and the byte check shows that the Pages build did not alter the page |
| Published replay results are committed runs (`fixtures/golden/` for the canonical scenario, `results/runs/` for the other named scenarios) without `manifest.json`, each byte-compared with a fresh run in CTest | "Every public metric links to its run" stays true only if the linked files cannot drift from what the code produces; the manifest records the build, which differs between machines |
| CI runs the three presets on pinned `macos-15` and `ubuntu-24.04` runners, with `actions/checkout` pinned to a release tag and read-only permissions, and fails on any compiler warning | Two compilers (AppleClang, GCC) catch non-portable code; fixed labels keep runs comparable when `-latest` moves; the warning rule matches `tools/verify.sh` |
| The viewer page is generated (`viewer/` sources plus `ravel-viewer-page`) and the generated `docs/viewer.html` is committed; it shows the five canonical-input scenarios, not the ITCH fixture | The page must be one static file with hashes that match its exact text, so it is built, not hand-edited. The ITCH fixture's events span microseconds and its snapshot delay is 2 µs, so the shared 1–20 ms sweep says nothing about it |
| SHA-256 and base64 are written in Ravel (`src/sha256.cpp`, `src/encoding.cpp`), not taken from a library | Only the page generator needs them, for CSP hashes of public text, not for security. Each is short and fully pinned down by published test vectors, and the project allows nlohmann/json as its only dependency |
| Benchmark results are committed in `results/bench/<name>/` with the scenario used; their paths are relative to the repository root | Published numbers must link to a run, and relative paths keep home directories out of the repository |
| ITCH is decoded as a stream (`ItchDecoder`); recorded days and their extracts stay in `~/ravel-data`, outside the repository | A day is 8.25 GB decompressed, too large for memory; the data is Nasdaq's, so the repository keeps only the hand-written fixture and its expected extract |

## Test status

| Suite | Last result | Where |
|---|---|---|
| CTest `engine_tests` (matcher oracle, 10,000 submissions from `SplitMix64(42)` with FIFO ladders checked after each; source time; 64-bit prices; FIFO equality; receiver cases; 1,000 shuffled duplicate deliveries) | PASS in `debug`, `release`, `asan` | Apple M3, Apple clang 17.0.0, macOS (Darwin 24.5.0), CMake 4.5.0 |
| CTest `canonical_tests` (every number in `docs/HAND_CHECK.md`, for each of the four policies and the control) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `recovery_acceptance` (four policies against five canonical fault cases: shared rules on every run, plus hand-calculated old repairs, overlapping repairs, overflow and unresolved-at-end outcomes) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `named_scenarios` (the five brief scenarios: hand-calculated durations, gap moments and outcomes for every policy; every control correct) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `canonical_determinism` (two `ravel-run` passes, every output file byte-identical, manifest included) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `canonical_golden_outputs` (`ravel-run` output byte-identical to the reviewed `fixtures/golden/` files) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `export_tests` (FNV-1a vectors; timed-command errors with line numbers; exact `trace.csv` and `deliveries.csv` text; summary run, control and effect; manifest fields) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `replay_tests` (lost cancel under each policy; lost deep bid gives latent time; exact schedules and refused conflicts for each fault type; self-healing delay with a stale snapshot; reorder; harmless duplicate; `NO_GAP`; burst loss; exact seeded expansions and collisions; seed repeatability and sensitivity; a 25% seeded drop rate on 1,000 events; heartbeats revealing a lost final event and a lost cancel, and leaving no-fault controls unchanged; buffer overflow needing a second snapshot; retransmit repair with and without overflow; overlapping losses under both repair policies; a late original overtaking its retransmission; 0 ms and 1 ms no-fault controls; undetected at observation end; determinism; durations sum to the window) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `scenario_tests` (valid file plus one negative case per strictness rule, including each seeded-rule rule) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `random_tests` (splitmix64 known answers for seeds 1234567 and 0; bounded draws; shuffle) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `scheduler_tests` (exact ties across all six classes; key precedence; duplicate, backwards and empty errors; 20 seeded shuffles of 144 keys) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `itch_tests` (a byte-by-byte Add Order; a two-symbol session with every order message type, exact events, counts and replace queue position; every rejection) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `itch_fixture` (the hand-written hex fixture: byte count, counts, all 15 events and three hand-checked book states in queue order) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `itch_stream` (the fixture fed at every chunk size from 1 byte to 688 matches whole-input decoding; events reach the callback before the input ends; truncation is reported at `finish`) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `itch_extract` (the fixture's extract equals the hand-written `events.csv` and `summary.json`; absent symbol; truncated input) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `event_tape` (the fixture's extracted tape reads back as exactly the decoder's events; every malformed or inconsistent row rejected with its line) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `recorded_replay` (`itch_fixture_lost_add`: hand-worked latent and withheld times, gap moments and outcomes for all four policies; controls correct) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `recorded_determinism` (two `ravel-run` passes on `itch_fixture_lost_add` give byte-identical outputs) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `bench_tests` (nearest-rank percentiles on 1..10 and 1..1000, a single sample, bad ranks; distributions of unsorted samples; book fingerprints of empty, equal, reordered and reduced books) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `bench_smoke` (`ravel-bench` on `itch_fixture_lost_add`, 2 repetitions and 1 per replay: every per-repetition check passes and both outputs are written; times not checked) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `book_diff` (a level in one book only, in both, in neither; queue order; wholesale replacement; agreement with `a == b` at each of 4,000 random steps with missed events and replaced books) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `viewer_data` (canonical data at 4, 12 and 20 ms: golden bytes at 12 ms, hand-checked withheld time at each delay, naive unchanged; sweep; rejected delay lists and inputs) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `viewer_data_smoke` (`ravel-viewer-data` on the five named scenarios and the ITCH fixture scenario at 1–20 ms) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `sha256` (RFC 6234 SHA-256 vectors: "abc", the 56-byte two-block message, one million "a") | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `encoding` (RFC 4648 base64 vectors; bytes above 0x7f and the `+` `/` characters; the CSP hash-source for "abc") | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `page` (policy hashes of the exact style and script; no `<`, `>` or `&` in the data block; round trip to the original files with each text stored once; rejected element-ending text and bad markers; the real page sources contain no URLs, inline handlers, style attributes, `innerHTML` or network calls) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `doc_links` (the link parser on a sample with fences, anchors and URLs; every relative link in README.md and docs/*.md resolves from its own file) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `results_<scenario>` for the four named scenarios besides the canonical one (`ravel-run` output byte-identical to `results/runs/<scenario>/`) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `trace_durations` (for every policy of the five named scenarios, state and status durations summed from trace rows equal `summary.json`) | PASS in `debug`, `release`, `asan` | Same machine |
| CTest `demo_golden_trace` (byte-compare with `fixtures/expected.csv`) | PASS in `debug`, `release`, `asan` | Same machine |

## Last verified state

- 2026-12-06: branch `viewer/fonts` (#81): 33 tests in all presets with clean rebuilds and no warnings for each commit; the `font-src` mutation caught; font licences checked as SIL OFL 1.1; CI run 47753575461 passed.

- 2026-12-06: branch `viewer/manifest-durations` (#79): 32 and 33 tests for the two code commits, each checked alone, in all presets with clean rebuilds and no warnings; both mutations caught; embedded manifest byte-identical to `ravel-run`'s; CI run 47751554463 passed.

- 2026-12-06: branch `release/licence-pages` (#77): 32 tests in all presets with clean rebuilds and no warnings; Pages copy of `viewer.html` byte-identical to `docs/viewer.html`; `0c522bd`: make clean then make test passed (100% tests passed out of 1); CI run 47627454307 passed.

- 2026-12-06: branch `docs/results` (#75): 28 and 32 tests for the two code commits, each checked alone, in all presets with clean rebuilds and no warnings; both mutations caught; CI run 47626499255 passed.

- 2026-12-06: branch `docs/readme` (#73): the README reproduction block passed from a fresh clone of the branch (100% tests passed out of 27, `cmp` silent); CI run 47625167722 passed.

- 2026-12-06: branch `ci/workflow` (#71): GitHub Actions run 47624576520 passed all six jobs (macOS 15 and Ubuntu 24.04, debug, release and asan), with no compiler warnings.

- 2026-12-06: branch `viewer/page` (#69): 26, 27, 27 and 27 tests for the four code commits, each checked alone, in all presets with clean rebuilds and no warnings; both mutations caught; `docs/viewer.html` checked in Chrome with no console errors.

- 2026-12-06: branch `viewer/csp-hash` (#67): 25 and 26 tests for the two code commits, each checked alone, in all presets with clean rebuilds and no warnings; both mutations caught.

- 2026-12-06: branch `viewer/data` (#64): 23 and 24 tests for the two code commits, each checked alone, in all presets with clean rebuilds and no warnings; both mutations caught after the `mutate.sh` fix (#65). The first attempt reported the sweep mutation not caught; Make had not rebuilt it.

- 2026-12-05: branch `perf/equality-tracker` (#62): 22 and 22 tests for the two code commits, each checked alone, in all presets with clean rebuilds and no warnings; both mutations caught; old and new `ravel-run` byte-identical on the first 20,000 AAPL events; the after benchmark passed every per-repetition check.

- 2026-12-05: branch `bench/harness` (#60): 20 and 21 tests for the two code commits, each checked alone, in all presets with clean rebuilds and no warnings; both mutations caught; the AAPL baseline passed every per-repetition check.

- 2026-12-04: branch `replay/recorded-tape` (#58): 17, 17 and 19 tests for the three code commits, each checked alone, in all presets with clean rebuilds and no warnings; three mutations caught; the first 20,000 AAPL events replayed under four policies with no reconstruction failure.

- 2026-12-04: branch `adapter/itch-stream` (#56): 15 and 16 tests for the two code commits, each checked out on its own, in all presets with clean rebuilds and no warnings; both mutations caught; the 2019-12-30 day extracted for AAPL with `input_bytes` equal to the decompressed size.

- 2026-12-03: branch `fixture/itch-hand` (#54): 14/14 in all presets with clean rebuilds and no warnings; fixture mutation caught.

- 2026-12-02: branch `adapter/itch` (#52): 12/12 for the engine commit alone and 13/13 for the final state in all presets with clean rebuilds and no warnings; X-to-execute mutation caught.

- 2026-12-01: branch `tests/recovery-acceptance` (#50): 12/12 CTest tests in all presets with clean rebuilds and no warnings; stale-snapshot mutation caught by four suites.

- 2026-12-01: branch `canonical/retransmit` (#48): 11/11 CTest tests in all presets with clean rebuilds and no warnings; new golden retransmit outputs reviewed against the hand check.

- 2026-12-01: branch `tests/overlapping-repairs` (#46): 11/11 CTest tests in all presets with clean rebuilds and no warnings.

- 2026-11-30: branch `policy/retransmit` (#44): 11/11 CTest tests in all presets with clean rebuilds and no warnings; buffered-request mutation caught.

- 2026-11-30: branch `fix/buffer-overflow` (#1): 11/11 CTest tests in all presets with clean rebuilds and no warnings; overflow-count mutation caught.

- 2026-11-30: branch `scenarios/named` (#41): 11/11 CTest tests in all presets with clean rebuilds and no warnings; duplicate mutation caught.

- 2026-11-30: branch `fix/export-test-warning` (#39): `--clean-first` builds in all presets print no warnings; 10/10 CTest tests.

- 2026-11-30: branch `replay/heartbeat` (#37): 10/10 CTest tests in all presets; no-op `announce` mutation caught.

- 2026-11-30: branch `faults/seeded` (#35): 10/10 CTest tests in all presets; always-hit mutation caught.

- 2026-11-30: branch `faults/types` (#33): 10/10 CTest tests in all presets; reorder no-op mutation caught.

- 2026-11-13: branch `replay/metrics` (#21): 6/6 CTest tests in all presets; latent-state mutation caught.
- 2026-11-13: branch `scenario/parser` (#18): 5/5 CTest tests in all presets; nlohmann/json archive hash verified with `shasum -a 256`.
- 2026-11-13: branch `engine/scheduler` (#16): 4/4 CTest tests in all presets; demo trace identical; the rank-swap mutation is caught.
- 2026-11-13: branch `engine/event-model` (#14): 3/3 CTest tests in all presets for each commit; demo trace identical. Checking FIFO ladders after every oracle submission raised `engine_tests` time from 0.8 s to 4.0 s (debug), 2.3 s to 13.7 s (asan) and 0.2 s to 0.5 s (release). That cost is in the test's own checks (rebuilding ID maps and ladders each step), not in the engine.
- 2026-11-13: branch `test/check-and-prng` (#12): 3/3 CTest tests in `debug`, `release` and `asan`, and the shift mutation is caught.
- 2026-11-13: branch `build/cmake` (#10) on the same machine with CMake 4.5.0 (Homebrew). `ctest` passes 2/2 in all three presets; `make test`, `make test PRESET=asan` and the `./ravel` golden diff pass from a clean build.
- 2026-11-13: commit `dbd67cd` on Apple M3, Apple clang 17.0.0 (clang-1700.0.13.5), arm64-apple-darwin24.5.0, GNU Make 3.81, with `-std=c++20 -O2 -Wall -Wextra -pedantic`. Tests pass, the demo output is byte-identical to the golden trace, and there were no compiler warnings.
