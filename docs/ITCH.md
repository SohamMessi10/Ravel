# ITCH 5.0 adapter

`decode_itch` (`src/itch.hpp`) turns Nasdaq TotalView-ITCH 5.0 messages into Ravel's event tape for one instrument. Field offsets and message lengths come from the specification (April 28, 2023 revision), recorded under "Verified facts" in `PROGRESS.md`.

## Input framing (a Ravel decision)

The specification defines message payloads only; on the wire they are carried by SoupBinTCP or MoldUDP64. Ravel's input is a plain byte stream of records, each a **2-byte big-endian length** followed by that many bytes of one ITCH message. The length must equal the specification's length for the message type. Whether a given recorded file uses this framing is checked when that file is first used (milestone 4.4).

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

## Rejected input

Decoding stops with `std::invalid_argument` naming the message number and byte offset for: an incomplete length prefix or truncated message, an unknown type, a length that does not match the type, a side other than B/S, an add or replace with 0 shares, a reused live reference, a modify for an unknown reference, removing 0 shares or more than remain, and a decreasing timestamp.
