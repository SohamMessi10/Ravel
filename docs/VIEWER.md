# Viewer

Milestone 6 is a browser viewer for replay runs. The rule it follows is the brief's: every plotted figure and every displayed value must trace to an exported event or interval. So the viewer computes nothing of its own. It shows cells of the same `trace.csv`, `deliveries.csv` and `summary.json` that `ravel-run` writes, and says which file and row each value comes from.

## The page

`docs/viewer.html` is one static file: no network requests, no CDN, and its data embedded. Open it from a local server:

~~~sh
/usr/bin/python3 -m http.server 8765 --bind 127.0.0.1 --directory docs
~~~

Then go to `http://127.0.0.1:8765/viewer.html`. The page makes no requests, so opening the file straight from disk should work too, but only the local-server route has been checked.

- **Controls:** a scenario selector (the five named scenarios), a snapshot-delay slider (1–20 ms, starting at the scenario file's 12 ms), Play/Pause, Step back and forward (arrow keys, Space), and an event slider. The cursor moves over the distinct times of the trace rows, so every position is an exported event. Clicking the timeline moves to the last event at or before the click. Changing the delay keeps the cursor at the same time.
- **Timeline:** one band per run of trace rows in the same state, each holding until the next row ([SEMANTICS.md](SEMANTICS.md) §3). Hovering a band names its `trace.csv` lines. The markers are:
  - first wrong output (`summary.json` `run.first_wrong_ns`);
  - gap detected (`run.gaps[k].detected_ns`);
  - publication resumed (`run.gaps[k].trusted_ns`);
  - snapshot arrival (trace rows of class `snapshot`).
- **At the cursor:** the reference and each policy's published bid, ask and status, from the row in effect at that time. Each card shows the row's `trace.csv` line number and full text. The spread is shown as ask − bid of those two cells, and is the only derived value on the page. All the trace rows at that exact time are listed.
- **Run summary:** wrong, withheld, latent and correct time and the gap outcomes from `summary.json` `run`. A policy whose files are identical at every delay is marked as such.

Rebuild the page from the repository root after a change to `viewer/` or to the engine:

~~~sh
build/release/ravel-viewer-data /tmp/viewer_data.json $(git rev-parse --short HEAD) 1000000 20000000 1000000 scenarios/canonical_lost_cancel.json scenarios/harmless_duplicate.json scenarios/self_healing_reorder.json scenarios/lost_deep_update.json scenarios/undetectable_final_loss.json
build/release/ravel-viewer-page /tmp/viewer_data.json viewer docs/viewer.html
~~~

The ITCH fixture scenario is not on the page. Its snapshot delay is 2 µs and its events span microseconds, so a 1–20 ms sweep says nothing about it.

`ravel-viewer-page` stores each distinct file text once. The five scenarios at 20 delays are 2,136,178 bytes of data and give a 461,739-byte page. `page` (CTest) checks:
- the policy hashes;
- that `<`, `>` and `&` never appear in the data block;
- the round trip to the original files, and that each text is stored once;
- the rejection of text that would end an element early, and of bad markers;
- that the page sources contain no URLs, inline handlers, style attributes, `innerHTML` or network calls.

The page was checked in Chrome. Stepping, the delay slider, Play, the scenario selector and the summaries all worked, with no console errors. The hand-checked numbers appeared: canonical snapshot + replay withheld for 12 ms at 12 ms and for 4 ms at 4 ms; `lost_deep_update` naive latent for 37 ms.

## Data

`ravel-viewer-data` runs each scenario once per snapshot delay in a sweep and writes everything the viewer needs into one JSON file:

~~~sh
build/release/ravel-viewer-data <output.json> <git_commit> <first_delay_ns> <last_delay_ns> <step_ns> <scenario.json>...
~~~

Run it from the repository root, because the paths inside scenarios are relative to the current directory. The sweep is `first`, `first + step`, … up to `last`. Each delay must be at least 1 ns.

For each run, only `snapshot_delay_ns` is replaced. The input tape, the fault schedule (including seeded faults, which are expanded once), the latency and every other field stay as the scenario file gives them, so the visitor can vary the snapshot delay while the missing event stays fixed.

The file's layout (keys are sorted, so the same inputs give the same bytes):

| Key | Meaning |
|---|---|
| `format`, `version` | `"ravel-viewer-data"`, `1` |
| `git_commit` | As given on the command line |
| `units` | `time` in `ns`, `price` in `ticks` |
| `scenarios[]` | One entry per scenario file, in command-line order |
| `scenarios[].name`, `scenario_file`, `scenario_fnv1a64` | Scenario name, file as given, FNV-1a 64 of its bytes |
| `scenarios[].input_path`, `input_fnv1a64` | The input the scenario names, and the hash it was checked against |
| `scenarios[].scenario_snapshot_delay_ns` | The delay written in the scenario file |
| `scenarios[].manifest_json` | The exact `manifest.json` that `ravel-run` writes for this scenario file with the same build and commit: format version, commit, compiler, build type, flags, scenario file, and the scenario, input and delivery-schedule hashes. It has no policy field, and the delivery schedule does not depend on the snapshot delay, so one manifest covers every policy and delay |
| `scenarios[].runs[]` | One per delay, ascending: `snapshot_delay_ns` and `policies` |
| `runs[].policies.<policy>` | `trace_csv`, `deliveries_csv`, `summary_json`: the exact text of the files `ravel-run` writes for that policy |

`manifest.json` holds no absolute path, username or hostname: `scenario_file` is the path as given on the command line (relative to the repository root), and `flags` holds the compiler flags CMake recorded. When the data is regenerated, the release script checks the manifest for the home directory, username and hostname before committing.

**Durations from the trace.** The viewer's counters add up time from trace rows alone. From 0 ns the consumer is `CORRECT` and `ONE_SIDED` (both books empty), and each row's state and status hold until the next row's time, the last until `observation_end_ns`. `trace_durations` (CTest) applies the same rule in C++ to every policy of the five named scenarios at their own delay, and requires the correct, latent, wrong and withheld times and the publishing and one-sided times to equal `summary.json`.

## Fonts

The page uses three self-hosted fonts in `docs/assets/fonts/`, each under the SIL Open Font License 1.1 with its licence file next to it:
- Instrument Serif Regular (`OFL-InstrumentSerif.txt`, "Copyright 2022 The Instrument Serif Project Authors");
- Geist and Geist Mono, variable weight (`OFL-Geist.txt`, `OFL-GeistMono.txt`, "Copyright 2024 The Geist Project Authors").

They were downloaded from Google Fonts' repository (`github.com/google/fonts`, folders `ofl/instrumentserif`, `ofl/geist`, `ofl/geistmono`) as TrueType files, whose paths and licences were checked there. `SHA256SUMS` records each file's hash. The policy allows them with `font-src 'self'`. Nothing is loaded from another origin, so no font CDN is involved.

## Content-Security-Policy hashes

The page will carry a policy in a `<meta http-equiv="Content-Security-Policy">` element, which CSP Level 3 supports, except for `frame-ancestors`, `report-uri` and `sandbox`. The policy allows exactly one inline script, one inline style and same-origin fonts, each identified by a hash-source: `'sha256-` + base64 of the SHA-256 of the element's text content, as UTF-8 + `'`. Whitespace counts, so the hash is computed from the exact text written into the page. Hashes do not cover event-handler attributes (`onclick`) or `style=""` attributes without `'unsafe-hashes'`, so the page uses neither. The embedded data is a `<script type="application/json">` data block. The HTML standard stops processing such an element before the CSP inline check, because its type is not a script type, so it needs no hash.

`src/sha256.{hpp,cpp}` implements SHA-256 from FIPS 180-4, and `src/encoding.{hpp,cpp}` implements base64 (RFC 4648 §4) and `csp_hash_source`. Ravel adds no dependency for them. `sha256` checks RFC 6234's three SHA-256 test vectors ("abc", the 56-byte two-block message, and one million "a"). `encoding` checks RFC 4648's seven base64 vectors and the hash-source for "abc", which was worked out by hand from its hex digest.

## Checks

`viewer_data` (CTest) builds the data for `scenarios/canonical_lost_cancel.json` at 4, 12 and 20 ms.

- At 12 ms, the scenario's own delay, all twelve embedded files equal the reviewed golden copies in `fixtures/golden/canonical_lost_cancel/` byte for byte.
- At every delay, snapshot + replay matches a hand calculation: the gap is detected at 13 ms and the snapshot arrives `delay` later. So the consumer is wrong for 3 ms, withheld for exactly `delay`, and trusted again at 13 ms + `delay`.
- Naive never requests a snapshot, so its outputs are identical at every delay.

It also checks the sweep, and that a bad delay list or a changed input is rejected. `viewer_data_smoke` runs the command on the named scenarios and the ITCH fixture scenario.
