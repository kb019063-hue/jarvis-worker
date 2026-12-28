# Finding 782 — two failures the engine never had

The test262 scoreboard said 15,442. The engine passes 15,444. The two it was
charged for are `built-ins/Function/prototype/toString/`'s
`line-terminator-normalisation-CR.js` and `-CR-LF.js`, and neither failure was
in the engine.

```
$ python3 tools/conformance/run_test262.py
  litebird   15442 pass (98.4%)  [fail 244]

$ python3 tools/conformance/run_test262.py     # after the fix, same engine
  litebird   15444 pass (98.5%)  [fail 242]
```

Same binary. Nothing in `src/` changed. Both are files the runner read wrongly.

## What the tests are for

`Function.prototype.toString` (§20.1.3.6) must answer a function's source text
**as written** — comments, spacing and line terminators included. So `toString`
is one of the few corners of the language where a file's bytes are observable
from script, and the suite tests it with files written in each line-terminator
convention: `-LF.js`, `-CR-LF.js`, `-CR.js`. The last is written *entirely*
with CR, comment lines and all, and its expectation is a string literal
containing `\r`.

The engine is right about all three. Fed the bytes, it answers them unchanged:

```
$ build/litebird --run-js '<CR test as it stands>'
                                    # (nothing: it passes)
```

## Two bugs, both in the runner

**1. `Path.read_text` reads with universal newlines.** It turns every `\r\n`
and every bare `\r` into `\n` before the script is ever seen. A reader that
does this cannot run a test about line terminators at all: it asked the engine
what `function\rf\r()...` stringifies to, having handed it
`function\nf\n()...`, and then compared the answer with the `\r` the test
expects. Of course it failed. The `-CR-LF.js` variant lost only the `\r` of
each pair and passed anyway once the block below was fixed, which is why the
two did not fail identically.

The fix is `newline=""`:

```python
def read_source(path: Path) -> str:
    with open(path, encoding="utf-8", errors="surrogateescape", newline="") as source:
        return source.read()
```

**2. The front-matter parser split on `"\n"` only.** With bug 1 fixed, the
`-CR.js` test still failed — differently: `assertToStringOrNativeFunction is
not defined`. Its `/*--- ... ---*/` block is CR-separated like the rest of the
file, so `found.group(1).split("\n")` returned the whole block as **one line**,
and no field of it matched. `includes: [nativeFunctionMatcher.js]` came back
empty, so the test ran with no harness and died on the first call into it.

The tell was that the failure *changed* rather than disappearing: a test that
fails for a different reason after a fix has a second bug behind the first, and
the message named it — a harness symbol, which is the runner's business and not
the engine's.

## Why it was not caught

Nothing tests the runner. It is 400 lines that decide how 15,686 files are
read, assembled and judged, and every number in the documents comes from it,
but its only test was "does the total look plausible". Both bugs are invisible
in that signal: 15,442 is a perfectly plausible total.

The shape of the miss is worth naming, because it is the same one as finding
772's second half: **a tool that measures the engine was itself unmeasured**,
and its errors presented as engine errors. A wrong number from a correct engine
looks exactly like a right number from a wrong one.

`tools/conformance/test_run_test262_reader.py` (8 checks) verifies the two properties —
that a reader keeps every line terminator, and that the front-matter block parses
the same way from CR, CRLF and LF — with a negative control that the old reader
fails. It needs no engine and no suite download, so `make
test262-runner-self-test` runs in CI's `js-conformance` job beside the
scoreboard it protects.

## Scope of the correction

- A bare CR was looked for over all **15,700** files of the default
  directories, and exactly two carry one of the two tests' kind:
  `built-ins/Function/prototype/toString/line-terminator-normalisation-CR.js`
  and `language/statements/function/line-terminator.js`. The second passed
  before and after — its CR is incidental to what it tests, and it has no
  harness to lose — so no other number moves.
- `-CR-LF.js` would have passed before had the front matter been read; only
  `-CR.js` was purely bug 2. Both are counted as this finding, because both
  were the runner and neither was the engine.
- The documents that quote 15,442 or 244 are corrected where this finding is
  cited; the scoreboard itself now says 15,444.
