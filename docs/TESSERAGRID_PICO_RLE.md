# TesseraGrid Pico — RLE interchange subset

TesseraGrid Pico reads and writes a documented subset of the standard
run-length-encoded (RLE) cellular-automaton pattern format used by Golly,
LifeWiki and desktop TesseraGrid. The implementation is
[engine/tessera_rle.c](../engine/tessera_rle.c); every rule below is
enforced by host tests in [engine/tests/test_rle.c](../engine/tests/test_rle.c).

## Accepted input

- Optional `#` comment lines before the header and between body lines.
- Optional header `x = W, y = H` with optional `, rule = B…/S…`
  (case-insensitive, whitespace-tolerant). `W ≤ 80`, `H ≤ 80`.
- Body tokens: decimal run counts, `b` or `.` (dead), `o` or `A`
  (alive — `A` is the multi-state notation for state 1), `$` (end of
  row, run counts allowed), `!` (end of pattern). Whitespace and line
  breaks are ignored.
- Patterns are centred on the 80×80 grid. A document whose rule header is
  absent keeps the engine's current rule.

## Rejected input (safe, engine untouched)

Parsing is two-pass: the document is completely validated before any cell
is written, so a rejected file never leaves a partial grid.

| Condition | Status |
| --- | --- |
| input longer than 3,072 bytes | `TG_RLE_E_INPUT_LEN` |
| no terminating `!` (truncation) | `TG_RLE_E_TRUNCATED` |
| pattern or header wider/taller than 80 | `TG_RLE_E_TOOBIG` |
| run count `0` or above 6,400 | `TG_RLE_E_RUN` |
| multi-state cells `B`–`X` (states 2–24) | `TG_RLE_E_MULTISTATE` |
| rule with neighbour counts > 8 or non-`B…/S…` form | `TG_RLE_E_RULE` |
| any other unexpected character or malformed header | `TG_RLE_E_SYNTAX` |

4,000 deterministic fuzz documents (random bytes and RLE-alphabet-biased)
run through the parser under ASan/UBSan without memory errors.

## Output

`tg_rle_save` emits the live-cell bounding box in the desktop dialect:

```text
x = 36, y = 9, rule = B3/S23
24bo$22bobo$...!
```

- Header always includes the active rule (`B…/S…`, digits ascending).
- Body lines wrap near 70 columns; blank rows collapse into `N$` runs;
  trailing dead cells in a row are omitted.
- An empty grid encodes as `x = 0, y = 0, rule = …\n!` — identical to the
  desktop encoder.
- Output larger than the 3,072-byte interchange buffer (dense soups) is
  refused with `TG_RLE_E_NOMEM`; the application reports "TOO DENSE".

## Out of scope

Multi-state RLE beyond state 1, `#r`/`#P` position pragmas, Golly
`rule =` extensions beyond two-state B/S (e.g. generations `23/3/8`),
and the desktop `.tessera`/JSON state formats.

## On-device storage

- Save: `F` writes `/tessera/saved.rle` (directory created on demand).
- Load: `O` cycles through up to 12 `.rle` files (names ≤ 28 chars) in
  `/tessera`, newest listing order, 3,072-byte cap per file.
- Without an SD card (or a loader without `FILES`), the application
  remains fully functional; storage keys report `NO SD`.
