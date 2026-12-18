# Phase 1201: Thirteen more rows that were already done

Rows 72 to 189 of `AGENTS.md`, [finding 1201](../findings/1201-the-row-said-open-and-the-engine-said-done.md).

## What was wrong

The same debt [Phase 1187](1187-the-rows-that-were-already-done.md) named, with
room to pay more of it: a row of "Open tasks" is written when a defect is
found and struck when it is fixed, and the row is not always struck. Phase 1187
struck two rows and left two verified ones standing because `AGENTS.md` had 121
bytes of room; the landing session has since cleared 2,129, so this phase took
sixteen rows whose files name no remaining work and asked the engine each row's
own question.

Fifteen of the sixteen answer what Node v22.22.3 answers, and are struck.

| the row | the question, and the answer both engines give |
| ---: | :--- |
| 72 | `var [x, y] = [1, 2, 3]` → `1,2` |
| 90 | `JSON.parse('{"a":1}', (k, v, ctx) => ctx.source)` → `1` |
| 92 | `Date.prototype.toJSON.call({toISOString(){return 'x'}})` → `x`; `…call({})` → `TypeError` |
| 94 | `setFullYear` converts its three arguments left to right → `ymd` |
| 96 | `new Date(NaN).setHours({valueOf(){…}})` converts, then stays `NaN` → `h NaN` |
| 98 | `{[Symbol.toPrimitive]: 1} + ''` → `TypeError` |
| 102 | `String(Object(Symbol('x')))` → `TypeError` |
| 104 | `typeof Date.prototype[Symbol.toPrimitive]` → `function` |
| 106 | `Date.parse('-000000-01-01T00:00:00Z')` → `NaN` |
| 108 | `new Date(Date.UTC(-1,0,1)).toISOString()` → `-000001-01-01T00:00:00.000Z` |
| 112 | `typeof Date.prototype.setYear` and `new Date(0).setYear(95)` → `function 788918400000` |
| 117 | `Date.parse('2020-01-01T00:00:00+24:00')` → `NaN` |
| 119 | `Date.parse('2020-01-01T23:59:59.9999Z')` → `1577923199999` |
| 131 | `new (class extends Array {})(1,2)` → `2 2` |
| 187 | a refused `initMessageEvent` argument leaves the event as it was → `TypeError data=1` |
| 189 | `Object.isFrozen(new MessageEvent('m',{ports:[]}).ports)` → `true` |

## What changed

- **`tools/conformance/verify_done_rows.py`**, new, and `make verify-done-rows`
  with it: the seventeen questions above, each with the answer pinned, asked of
  the engine; `--node` asks Node v22.22.3 the same questions, which is how the
  pinned answers were taken. Exit 1 on the first answer that is not the
  pinned one, so a row struck here cannot drift back into being right about
  itself — this is the same shape as `verify_text_codec.py` after Phase 276.
- **Fifteen rows of `AGENTS.md` struck**, with the links the rule asks for:
  72, 90, 92, 94, 96, 98, 102, 104, 106, 108, 112, 117, 119, 131, 187.
- **Sixteen task files** say what was asked and what answered: the fifteen
  struck, and row 189, which is verified and cannot be struck.
- No engine source changed.

**Row 189 is the one that cannot be struck.** Its title is the longest of the
sixteen — 627 bytes as a row — and a row whose text is in a file may weigh
700. A strike adds 132 bytes (`~~` twice, `**Done in Phase 1201**`, and the two
links, with the short file names this phase chose for exactly this reason), so
its row would be 759, and `check_docs.py` refuses that. Shortening a row's
title is the landing session's (`lost()` fails a pull request that takes a line
out), so this phase names it and leaves it.

## What it was measured with

```
make verify-done-rows            # 17 case(s) for 16 row(s), 15 struck, 0 failure(s)
python3 tools/conformance/verify_done_rows.py --node
                                 # every one of the 17 answers is Node's too
python3 tools/ci/check_docs.py   # 0 failure(s); AGENTS.md 79,851 / 80,000 (149 left)
```

The sixteen rows were chosen the same way Phase 1187 chose its two: an open
row whose task file names no remaining work — no "still open", no "not yet", no
"remains" — and which no open pull request claims. Twenty-two rows were of that
shape; the six not asked here are the ones that need a page, a layout or a
differential corpus rather than a `--run-js` question
(`1070-an-open-dialog-is-one-pixel-taller-than-the-browser`,
`859-a-range-named-by-two-boundary-points`, `973-one-declaration-every-door`,
`814-a-style-declarations-api`, `the-exception-a-domexception-is-made-in-is-the-receivers`,
`the-geometry-a-script-reads-disagrees-with-the-painted`).

## What is still open

- **Row 189**, for want of 60 bytes of title.
- **The rest of the table**: 313 rows are open, and 6 of the 22 rows this
  phase's own filter found are still unasked, because each wants a page
  rather than a question. The filter is in this phase's note: a file that names
  no remaining work and a row that no pull request claims.
- `AGENTS.md` has 149 bytes left, which is one more strike of a short row.
