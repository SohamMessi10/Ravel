# ITCH 5.0 adapter

`decode_itch` (`src/itch.hpp`) turns Nasdaq TotalView-ITCH 5.0 messages into Ravel's event tape for one instrument. Field offsets and message lengths come from the specification (April 28, 2023 revision), recorded under "Verified facts" in `PROGRESS.md`.

## Input framing (a Ravel decision)

The specification defines message payloads only; on the wire they are carried by SoupBinTCP or MoldUDP64. Ravel's input is a plain byte stream of records, each a **2-byte big-endian length** followed by that many bytes of one ITCH message. The length must equal the specification's length for the message type. Nasdaq's public sample days (https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/) use the same framing once decompressed: `12302019.NASDAQ_ITCH50.gz` starts `00 0C 53 …`, a 12-byte System Event, followed by 39-byte Stock Directory messages.

## Streaming

`ItchDecoder` takes the input in chunks of any size, split anywhere, including inside a length prefix. It decodes each message as soon as its last byte arrives and passes the events to a callback, so memory grows with the instrument's resting orders rather than with the input. A recorded day is 8.25 GB decompressed. `decode_itch` is the same decoder fed the whole input at once. `finish()` rejects input that ends partway through a message. The `itch_stream` test feeds the fixture at every chunk size from 1 byte to the whole file and checks that each run gives the same events, counts and locate.

## Extracting one instrument

```
gzip -dc 12302019.NASDAQ_ITCH50.gz | ravel-itch-extract /dev/stdin AAPL out/
```

This reads the input in 1 MiB blocks and writes two files:

- `out/events.csv` (`seq,time_ns,kind,order_id,side,price_ticks,qty`, integers apart from the kind and side words)
- `out/summary.json` (the counts, `input_bytes`, the locate, the units, and a `provenance` field saying that every field was taken from the input and none was simulated)

`seq` is Ravel's numbering of the emitted events. The recorded days are Nasdaq's data, so they and their extracts stay outside the repository. The hand-written fixture's expected extract is in `fixtures/itch/hand_session_ZVZZT.{events.csv,summary.json}`.

## Choosing the instrument

The caller gives a symbol (1–8 characters, compared with the space-padded Stock field). Its stock locate is learned from the first Stock Directory (R) or Add Order (A, F) that names it. The specification fixes locates for the day, so the symbol appearing with a second locate, or its locate appearing with another symbol, is an error.

## Mapping to events

| ITCH | Ravel event(s) | Notes |
|---|---|---|
| A, F (add) | `add` | Order reference becomes the order ID; the MPID is not kept |
| E (executed) | `execute` of the executed shares | |
| C (executed with price) | `execute` of the executed shares | At the order's display price; the execution price and printable flag are not kept |
| X (partial cancel) | `reduce` of the cancelled shares | Keeps the order's place in its queue; removed at zero shares |
| D (delete) | `cancel` of all remaining shares | |
| U (replace) | `cancel` of the original's remaining shares, then `add` of the new reference | Same timestamp; side from the original; the replacement joins the back of its price level |

Sequence numbers are Ravel's own (1, 2, 3, … over the emitted events), because ITCH payloads carry none. Time is the ITCH timestamp (ns since midnight) and must not decrease across the instrument's order messages. Prices are Price(4) integers, so one tick is $0.0001. These fields are recorded; delivery times and faults applied later are simulated.

## Counts

Nothing is dropped silently. `ItchCounts` reports every framed message (`messages`), the instrument's order messages (`order_messages`), order messages for other locates (`other_instrument`) and every other type by letter (`skipped`), so `messages = order_messages + other_instrument + sum(skipped)`. Skipped types include P, Q and B, which the specification says do not change the displayed book, and system, directory, trading-state and other administrative messages.

## Hand-written fixture

`fixtures/itch/hand_session.hex` is a 20-message session written by hand for Ravel's tests, not recorded market data, so it can be redistributed. Each line is one framed message in hex with a comment; the test converts it to bytes (688 bytes). The symbol under test is ZVZZT (locate 1); ZXZZT (locate 2) supplies other-instrument messages. Times are `t(k)` = 09:30:00 + k × 4096 ns. Prices below are in dollars; the events carry Price(4) ticks.

Expected counts: 20 messages; 13 ZVZZT order messages; 2 ZXZZT order messages; skipped S 1, R 2, H 1, P 1. The 13 order messages give 15 events, because each replace gives two.

Book after event 5 (the five adds):

| Side | Price | Queue (ref × shares, front first) |
|---|---|---|
| ask | 10.02 | 4 × 150 |
| ask | 10.01 | 3 × 300 |
| bid | 10.00 | 1 × 100, 5 × 50 |
| bid | 9.99 | 2 × 200 |

Events 6 to 10: ref 1 executes 30 and keeps its place (70 left). Ref 3 cancels 50 (250 left). The P trade changes nothing. Ref 1 executes its last 70, at 10.005 by the C message, but the event uses its display price 10.00. Ref 2 is replaced by ref 7 (250 @ 10.00), so 9.99 empties and ref 7 queues behind ref 5. Book after event 10:

| Side | Price | Queue |
|---|---|---|
| ask | 10.02 | 4 × 150 |
| ask | 10.01 | 3 × 250 |
| bid | 10.00 | 5 × 50, 7 × 250 |

Events 11 to 15: ref 9 adds 100 @ 10.01 behind ref 3. Ref 3 is replaced by ref 8 at the same price and size, so it loses its place and queues behind ref 9. Ref 4 is deleted. Ref 5 cancels its last 50 and is removed. Book after event 15:

| Side | Price | Queue |
|---|---|---|
| ask | 10.01 | 9 × 100, 8 × 250 |
| bid | 10.00 | 7 × 250 |

## Rejected input

Decoding stops with `std::invalid_argument` naming the message number and byte offset for: an incomplete length prefix or truncated message, an unknown type, a length that does not match the type, a side other than B/S, an add or replace with 0 shares, a reused live reference, a modify for an unknown reference, removing 0 shares or more than remain, and a decreasing timestamp.

## Replaying a recorded tape

A schema 2 scenario with `"input": {"path": …, "fnv1a64": …, "format": "event_tape"}` replays an extracted `events.csv` as given, with no matcher (`parse_event_tape`, `src/input.hpp`). The reader requires all of the following:

- the exact header
- `seq` 1, 2, 3, …
- times that never decrease
- known kinds and sides
- positive IDs, prices and quantities
- every row applying to the book built from the rows before it

Each error names its line. The replay is the same as for timed commands, so recorded and simulated parts are separate:

| Recorded (from the tape) | Simulated (from the scenario) |
|---|---|
| Each source event's `time_ns`, kind, order ID, side, price and quantity | Delivery times (transit latency), faults, heartbeats, retransmissions, snapshots, and every consumer state and duration derived from them |

`summary.json` carries this split in a `provenance` object when the input is an event tape. In `trace.csv`, `source` rows are at recorded times and every other row is at a simulated time. ITCH times are nanoseconds since midnight, so `observation_end_ns` uses the same clock, and `heartbeat_interval_ns` should be 0 or large, because heartbeats are counted from time 0.

`scenarios/itch_fixture_lost_add.json` drops seq 2 of the fixture's extract: the add of ref 2, 200 @ 9.99, below the 10.00 best bid. It uses zero transit latency, a 1 µs retransmit delay, a 2 µs snapshot delay, and an observation end of `t0` + 1 ms, where `t0` is 09:30:00. Worked out by hand, with `t(k)` the fixture time of message k:

- No policy is ever wrong, because the best bid and ask never differ from the reference. Seq 3 arrives at `t(3)` and reveals the gap.
- **Naive:** latent from `t(2)` to `t(10)` (32,768 ns), when seq 9 cancels ref 2. The naive book rejects that cancel (1 rejected mutation).
- **Gap-aware:** latent for [`t(2)`, `t(3)`) (4,096 ns), then withheld to the end. Unresolved.
- **Retransmit:** latent 4,096 ns, then withheld for 1,000 ns until the retransmitted seq 2 arrives and seq 3 drains from the buffer. Resolved at `t(3)` + 1 µs.
- **Snapshot + replay:** latent 4,096 ns, then withheld for 2,000 ns until the snapshot of seqs 1 to 3 is installed. Resolved at `t(3)` + 2 µs.
- Every no-fault control is correct for the whole window.

`recorded_replay` checks these values, and `recorded_determinism` checks that two `ravel-run` passes give byte-identical outputs.

## A recorded day: 2019-12-30, AAPL

Nasdaq's sample `12302019.NASDAQ_ITCH50.gz` is 3,524,013,057 bytes. Nasdaq lists an `.md5sum` for it but the server returns 404, so the file's integrity rests on its size and on gzip's CRC-32 and length trailer: `gzip -t` passes, and the file decompresses to 8,251,407,909 bytes. Neither the file nor its extract is in the repository.

| Result of `ravel-itch-extract /dev/stdin AAPL` | Value |
|---|---|
| Framed messages | 268744780 |
| `input_bytes` | 8251407909 (equal to the decompressed size, so every byte was framed) |
| AAPL stock locate | 13 |
| AAPL order messages | 1512179 |
| Other instruments' order messages | 261729758 |
| AAPL events | 1609147 |

The whole day decoded without a rejection. Every message had a known type and that type's length. Every AAPL modify matched a live order with enough shares, and AAPL timestamps never decreased.
