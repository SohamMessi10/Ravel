# Viewer

Milestone 6 is a browser viewer for replay runs. The rule it follows is the brief's: every plotted figure and every displayed value must trace to an exported event or interval. So the viewer computes nothing of its own. It shows cells of the same `trace.csv`, `deliveries.csv` and `summary.json` that `ravel-run` writes, and says which file and row each value comes from.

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
| `scenarios[].runs[]` | One per delay, ascending: `snapshot_delay_ns` and `policies` |
| `runs[].policies.<policy>` | `trace_csv`, `deliveries_csv`, `summary_json`: the exact text of the files `ravel-run` writes for that policy |

`manifest.json` is not included, because the build is recorded once in `git_commit`.

## Content-Security-Policy hashes

The page will carry a policy in a `<meta http-equiv="Content-Security-Policy">` element, which CSP Level 3 supports, except for `frame-ancestors`, `report-uri` and `sandbox`. The policy allows exactly one inline script and one inline style, each identified by a hash-source: `'sha256-` + base64 of the SHA-256 of the element's text content, as UTF-8 + `'`. Whitespace counts, so the hash is computed from the exact text written into the page. Hashes do not cover event-handler attributes (`onclick`) or `style=""` attributes without `'unsafe-hashes'`, so the page uses neither. The embedded data is a `<script type="application/json">` data block. The HTML standard stops processing such an element before the CSP inline check, because its type is not a script type, so it needs no hash.

`src/sha256.{hpp,cpp}` implements SHA-256 from FIPS 180-4, and `src/encoding.{hpp,cpp}` implements base64 (RFC 4648 §4) and `csp_hash_source`. Ravel adds no dependency for them. `sha256` checks RFC 6234's three SHA-256 test vectors ("abc", the 56-byte two-block message, and one million "a"). `encoding` checks RFC 4648's seven base64 vectors and the hash-source for "abc", which was worked out by hand from its hex digest.

## Checks

`viewer_data` (CTest) builds the data for `scenarios/canonical_lost_cancel.json` at 4, 12 and 20 ms.

- At 12 ms, the scenario's own delay, all twelve embedded files equal the reviewed golden copies in `fixtures/golden/canonical_lost_cancel/` byte for byte.
- At every delay, snapshot + replay matches a hand calculation: the gap is detected at 13 ms and the snapshot arrives `delay` later. So the consumer is wrong for 3 ms, withheld for exactly `delay`, and trusted again at 13 ms + `delay`.
- Naive never requests a snapshot, so its outputs are identical at every delay.

It also checks the sweep, and that a bad delay list or a changed input is rejected. `viewer_data_smoke` runs the command on the named scenarios and the ITCH fixture scenario.
