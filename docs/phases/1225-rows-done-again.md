# Phase 1225: Seven more rows that were already done

Rows 36 to 63 of `AGENTS.md`, [finding 1225](../findings/1225-rows-done-again.md).

## What was wrong

The debt [Phase 1187](1187-the-rows-that-were-already-done.md) named and
[Phase 1201](1201-rows-done.md) paid for sixteen rows, a third time: the table
offers work that is finished, because a defect is written down when it is found
and the row is not always struck when it is mended.

This phase asked fourteen questions of the engine, each one a claim a row makes
about itself, and compared the answers with Node v22.22.3. Thirteen of the
fourteen agree, and the rows whose claim agreed are struck:

| the row | what was asked, and the answer both engines give |
| ---: | :--- |
| 36 | `Array.prototype[1]='P'; var [x, y] = [1, , 3]` → `1,P` |
| 45 | an object whose `toString` returns a Symbol becomes that Symbol key → `1 1` |
| 46 | `String(Object(Symbol('x')))` → `TypeError` |
| 60 | a getter that deletes a later key takes it out of `Object.values`/`entries` → `[1] [["a",1]]` |
| 61 | `new Error()` has no own `message`, `new Error('x')` has one → `false true []` |
| 62 | `eval('let q; let q;')` → `SyntaxError` |
| 63 | `delete super.x` in a method → `ReferenceError` |
| 189 | `Object.isFrozen(new MessageEvent('m',{ports:[]}).ports)` → `true` (verified, not struck: its title is 627 bytes and a strike would pass 700) |

The fourteenth is the one that did not agree, and it is a new row rather than a
strike: **a legacy `GMT` offset takes more digits than the browser does**.
`Date.parse("Wed, 09 Aug 1995 00:00:00 GMT+999999")` is `NaN` in Node v22.22.3
and a date here, and so are `GMT+12345`, `UTC+01000` and `GMT+01:00:00`
(row 64's file, `docs/tasks/1225-a-legacy-gmt-offset-takes-more-digits-than-the-browser.md`).
Phase 584 bounded the accumulators against integer overflow; the grammar's
digit count was never bounded, and that is a different question.

## What changed

- **`tools/conformance/verify_done_rows.py`**, five cases added (the rows above
  that were not already in it) and two — the array destructuring and the Symbol
  wrapper — flipped from "verified, not struck" to struck, which is what Phase
  1201 left them as: it had the evidence and not the room. The file's summary
  line no longer names one phase, and its docstring says what the number in
  front of a case is: the row's place **when that phase measured it**, because
  the landing session moves a finished row out and every later place moves up.
- **Seven rows struck**, with the links the rule asks for: 36, 45, 46, 60, 61,
  62, 63.
- **Seven task files** say what was asked and what answered.
- **One new row and its file**, for the `GMT` offset that does not answer.
- No engine source changed.

## What it was measured with

```
make verify-done-rows            # 22 case(s) for 21 row(s), 20 struck, 0 failure(s)
python3 tools/conformance/verify_done_rows.py --node
                                 # every one of the 22 answers is Node's too
python3 tools/ci/check_docs.py   # 0 failure(s); AGENTS.md 79,474 / 80,000 (526 left)
                                 # its rules 38,624 / 40,000
```

## What is still open

- **Row 189**, whose title is 627 bytes: a strike would make it 739 and a row
  whose text is in a file may weigh 700. Shortening a title is the landing
  session's (`lost()` fails a pull request that takes a line out).
- **The `GMT` offset**, as its own row: measured, not mended. The rule is not
  simply "four digits", because `GMT+0100:00` is a date in Node too.
- **526 bytes** of room in `AGENTS.md`, which is four more short rows' strikes.
