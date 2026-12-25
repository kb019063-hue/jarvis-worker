# The assertion log nobody reads

`tests/wpt/README.md` explained the last encoding row in one sentence: the page
asserts two million times, "this engine's interpreter and harness take about
half a millisecond for one", "it is a speed boundary and not a behaviour one".
Two of those three clauses survived measurement. The interpreter was not one of
them, and the fix was four words in the runner.

## What the row was

```text
encoding/encodeInto-tail-unmodified.any.js	(harness)	too-slow-for-the-runner
```

`(harness)` means the runner had no subtest to name: the page reported
`TIMEOUT`, so the reason word described the runner's clock and not the engine's
answer. The test is a nested loop over 70 prefix lengths, two non-ASCII
characters and every destination length up to three times the source's, and
inside the innermost one it asserts once for each byte of the destination from
`written` to the end:

```js
const { read, written } = encoder.encodeInto(source, destination);
for (let i = written; i < destinationLength; i++) {
  assert_equals(destination[i], FILLER, ...);
}
```

The bytes are all still `FILLER`, so every one of those assertions passes. The
count is 1,721,440 — measured by replacing `assert_equals` with a counter and
printing it from the same page, `iters=1721440 fails=0`.

## What it cost, and what it was not

Two runs of the same page, the whole loop, with only the harness's log
different:

```text
$ ./build/litebird ... /tmp/wptwork/page.html          # with the log
start
tick 2000 7425        (7.4 s for the first 2,000, then slower)
tick 4000 18125
tick 6000 29702
tick 8000 44933
tick 10000 61087
tick 12000 76908      (and no end: killed at 600 s, no result)
```

```text
$ python3 tools/conformance/run_wpt.py --filter encodeInto-tail-unmodified --timeout 600
 * encoding/encodeInto-tail-unmodified.any.js     0/1
```

and with `setup({output: false})` in the reporter, the same file:

```text
WPT-SUBTEST	PASS	encodeInto() leaves the destination beyond written unmodified
real 0m13.7s
```

The loop itself is not slow. In `--run-js`, where there is no page and no
harness, 2,750 of those iterations take 38 ms; the encoder and the decoder are
not where the time is either — 20,000 `new Uint8Array(n).fill()`, 20,000
`encodeInto` calls and 20,000 `decode` calls of a subarray each cost a handful
of milliseconds in a page.

## Where it went

In a page, `testharness.js` turns its assertion log on by itself:

```js
this.output = settings.output && 'document' in global_scope;   // 3714
```

`settings.output` is `true` in the harness's defaults, and a page has a
document, so `tests.output` is true for every WPT page this runner runs unless
the page's report says otherwise. Then every exposed assertion — `assert_true`,
`assert_equals` and the other thirty — is `assert_wrapper`, which pushes the
call into the log and, in its `finally`, builds a stack for it:

```js
if (tests.output) {
    tests.set_assert(name, args);                        // the name and the arguments
    new_assert_index = tests.asserts_run.length - 1;
}
...
} finally {
    if (tests.output && !stack) {
        stack = get_stack();                             // stack, script url, new RegExp, per line
    }
    if (tests.output) {
        tests.set_assert_status(new_assert_index, status, stack);
    }
}
```

`get_stack()` is the expensive half:

```js
var stack = new Error().stack;
var lines = stack.split("\n");
var script_url = get_script_url();                       // document.getElementsByTagName("script")
var re = new RegExp(re_text + ":\\d+:\\d+");             // built for this assertion
while (!re.test(lines[i]) && i < lines.length) { i++ }
```

Measured in the page, 20,000 calls each:

| What | Time | Per call |
| :--- | ---: | ---: |
| `assert_true(true)`, the log on | 1,379 ms | 69 µs |
| `assert_true(true)`, `output: false` | 140 ms | 7 µs |
| a local function doing the same comparison | 5 ms for 2,000 | 2.5 µs |
| `new Error().stack` (a two-line stack here) | 15 ms for 5,000 | 3 µs |
| `new RegExp("/\\btestharness.js:\\d+:\\d+/")` | 29 ms for 5,000 | 5.8 µs |
| `document.getElementsByTagName("script")` | 10 ms for 5,000 | 2 µs |
| the `src.match` loop over its three scripts | 33 ms for 5,000 | 6.6 µs |
| `{name, args}` pushed onto an array | 25 ms for 5,000 | 5 µs |

So 62 of the 69 µs an assertion cost were the log: a stack, a document walk, a
regular expression compiled again for every assertion, and a record kept of all
of it. The list is memory as well as time — one entry per assertion, holding
the arguments and the stack — and a bench that drove 100,000 assertions through
the same machinery was killed by this sandbox's memory limit rather than
finishing.

**The report read that cost as the interpreter's.** It is easy to see how: 0.5 ms
per assertion is what the page's own clock says when the log is on and the list
is growing, and no run had ever been made with the log off. Half a millisecond
is also 200 times the 2.5 µs a plain function call through the same harness
costs, which is what made it look like a speed boundary rather than a setting.

## What the fix is, and what it is not

The runner's reporter — `REPORTER` in `tools/conformance/run_wpt.py`, the
page's stand-in for `resources/testharnessreport.js` — prints one line per
subtest and one for the harness from the arguments of
`add_completion_callback`. It never reads `tests.asserts_run` or the stack in
it. So its first statement is now `setup({output: false});`, with the reason and
the numbers in the comment above it. It is not a floor lowered and not a test
skipped: the page runs, every subtest still reports, and the file passes.

What that does to the suite is the part worth remembering. This file was the
slowest, but every page was paying the same 60 µs per assertion, and the CSS
parsing files make thousands each:

```text
before:  Web Platform Tests: 10135/10390 subtests pass in 208 files; 254 fail as listed, 1 fail and are not listed
         real 1m15.815s   (60 s of it this file's TIMEOUT)
after:   Web Platform Tests: 10136/10390 subtests pass in 208 files; 254 fail as listed, 0 fail and are not listed
         real 0m18.536s
```

`WPT_FLOOR` 10,135 → 10,136, the list 255 rows → 254, and the encoding suite's
script tests have no row left at all.

## The lesson

A row that says "too slow" names a symptom, and a symptom's number is not a
diagnosis. The one instrument that could tell 7 µs from 69 µs was the same page
with the suspected part switched off, and it is the instrument nobody had used:
the entry was written from a run of the page as it stood, where the harness's
own bookkeeping was inside the measurement. Phase 1357 had the same shape — a
row that named a test as the engine's problem when the test was older than the
standard — and the cure is the same one: find what the number is made of before
writing down what it means.

## What is left

The interpreter's floor, which is not this row's: the file now spends 8 µs per
assertion, and a comparison that passes through the harness's `rest`-argument
wrapper and `.apply` is 2.5–5 µs of that. And one piece of the harness's cost
that is the engine's: `new RegExp` compiles its pattern every time, 5.8 µs for a
24-character one, with no cache by source and flags
([`docs/tasks/1434-a-new-regexp-of-the-same-source-compiles-again.md`](../tasks/1434-a-new-regexp-of-the-same-source-compiles-again.md)).
