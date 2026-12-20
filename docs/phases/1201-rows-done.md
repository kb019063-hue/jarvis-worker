# Phase 1201: Thirteen more rows that were already done

Rows 72 to 189 of `AGENTS.md`, [finding 1201](../findings/1201-rows-done.md).

## What was wrong

The same debt [Phase 1187](1187-the-rows-that-were-already-done.md) named, with
room to pay more of it: a row of "Open tasks" is written when a defect is found
and struck when it is fixed, and the row is not always struck. Phase 1187
struck two and left two verified ones standing for want of room. So this phase
took sixteen rows whose files name no remaining work and asked the engine each
row's own question.

All sixteen answer what Node v22.22.3 answers. Thirteen are struck; three are
left standing because the byte budget, not the evidence, refuses them.

| the row | the question, and the answer both engines give |
| ---: | :--- |
| 72 | `Array.prototype[1]='P'; var [x, y] = [1, , 3]` → `1,P` (a hole reads the prototype) |
| 90 | `JSON.parse('{"a":1}', (k, v, ctx) => ctx.source)` → `1` |
| 92 | `Date.prototype.toJSON.call({toISOString(){return 'x'}})` → `x`; `…call({})` → `TypeError` |
| 94 | `new Date({valueOf→2021}, {valueOf→0}, {valueOf→1})` logs `ymd` and is 2021 |
| 96 | `new Date(NaN).setHours({valueOf(){…}})` converts, then stays `NaN` → `h NaN` |
| 98 | `{[Symbol.toPrimitive]: 1} + ''` → `TypeError` |
| 102 | `String(Object(Symbol('x')))` → `TypeError` |
| 104 | `typeof Date.prototype[Symbol.toPrimitive]` → `function` |
| 106 | `Date.parse('-000000-01-01T00:00:00Z')` → `NaN` |
| 108 | `new Date(Date.UTC(-1,0,1))` → `Fri, 01 Jan -0001 00:00:00 GMT | Fri Jan 01 -0001` |
| 112 | `typeof Date.prototype.setYear` and `new Date(0).setYear(95)` → `function 788918400000` |
| 117 | `Date.parse('2020-01-01T00:00:00+24:00')` → `NaN` |
| 119 | `Date.parse('2020-01-01T24:00:00.0001Z')` → `NaN` |
| 131 | `Array.prototype[Symbol.iterator]` throwing, then `new (class extends Array {})(1,2)` → `2 2` |
| 187 | a refused `initMessageEvent` argument leaves every field as it was → `TypeError|m|true|false|1||` |
| 189 | `Object.isFrozen(new MessageEvent('m',{ports:[]}).ports)` → `true` |

## What changed

- **`tools/conformance/verify_done_rows.py`**, new, and `make verify-done-rows`
  with it: the seventeen questions above, each with the answer pinned, asked of
  the engine; `--node` asks Node v22.22.3 the same questions, which is how the
  pinned answers were taken. Exit 1 on the first answer that is not the pinned
  one, so a row struck here cannot drift back into being right about itself —
  the same shape as `verify_text_codec.py` after Phase 276.
- **Thirteen rows of `AGENTS.md` struck**, with the links the rule asks for:
  90, 92, 94, 96, 98, 104, 106, 108, 112, 117, 119, 131, 187.
- **Sixteen task files** say what was asked and what answered: the thirteen
  struck and the three verified ones (72, 102, 189).
- No engine source changed.

## The review that changed six questions

The first version of this phase pinned six questions that a passing engine
could answer before the row's defect was mended — a dense `[1,2,3]`
destructuring, `setFullYear`, `toISOString`, a `23:59:59.9999Z` string, a plain
subclassed array, and `initMessageEvent` alone. Virel read the pull request and
said so. Each now asks the case the phase actually mended: a hole that reads
`Array.prototype`, three arguments that must convert in the constructor's
order, the display year of -1 that `toISOString` cannot show, a fifth fractional
digit, a `Symbol.iterator` that throws if the default constructor iterates, and
every field of the event after the refusal. All seventeen agree with Node.

## Why only thirteen are struck

A strike adds 112 bytes here: `~~` twice, `**Done in Phase 1201**`, and the two
links — `docs/phases/1201-rows-done.md` and `docs/findings/1201-rows-done.md`,
the shortest names this phase could use and still be found by the rule that
phase, finding, suite and pull request share a number. Measured against `main`
`03dbc40`, whose `AGENTS.md` weighed 78,317 bytes, thirteen strikes weigh
79,773 and leave **227 bytes** — less than a lot on `main` may spend before
this one lands. A fourteenth strike leaves 115, a fifteenth 3. So the last two
rows, 72 and 102, are verified in their task files and left standing.

**Row 189 is the one that cannot be struck at all.** Its title is 627 bytes and
a row whose text is in a file may weigh 700; with a 112-byte strike it would be
739 and `check_docs.py` refuses it. Shortening a row's title is the landing
session's (`lost()` fails a pull request that takes a line out), so this phase
names it and leaves it.

## What it was measured with

```
make verify-done-rows            # 17 case(s) for 16 row(s), 13 struck, 0 failure(s)
python3 tools/conformance/verify_done_rows.py --node
                                 # every one of the 17 answers is Node's too
python3 tools/ci/check_docs.py   # 0 failure(s); AGENTS.md 79,327 / 80,000 (673 left) on this branch
                                 # and 79,773 / 80,000 (227 left) merged onto main 03dbc40
```

The sixteen rows were chosen the same way Phase 1187 chose its two: an open row
whose task file names no remaining work — no "still open", no "not yet", no
"remains" — and which no open pull request claims. Twenty-two rows were of that
shape; the six not asked here are the ones that need a page, a layout or a
differential corpus rather than a `--run-js` question
(`1070-an-open-dialog-is-one-pixel-taller-than-the-browser`,
`859-a-range-named-by-two-boundary-points`, `973-one-declaration-every-door`,
`814-a-style-declarations-api`, `the-exception-a-domexception-is-made-in-is-the-receivers`,
`the-geometry-a-script-reads-disagrees-with-the-painted`).

## What is still open

- **Row 189**, for want of 73 bytes off its 627-byte title.
- **Rows 72 and 102**, verified and waiting for room: each needs 112 bytes and
  the merged tree keeps 227.
- **The rest of the table**: 313 rows are open, and 6 of the 22 rows this
  phase's own filter found are still unasked, because each wants a page rather
  than a question. The filter is in this phase's note: a file that names no
  remaining work and a row that no pull request claims.
