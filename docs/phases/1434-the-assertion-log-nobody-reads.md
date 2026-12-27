# The assertion log nobody reads

The last row the encoding suite's script tests had in `tests/wpt/expected-failures.txt`
was a page the list called too slow for the runner,
`encoding/encodeInto-tail-unmodified.any.js`. This phase was to find out what
the runner was waiting for. It was not the engine: `testharness.js` keeps every
assertion it is given — the name, the arguments, and a stack — because
`settings.output` is true by default and a page has a document, and this
runner's reporter reads none of it. The page makes 1,721,440 assertions inside
one `test()`; at 69 µs each the file needed thirteen minutes and was killed at
the runner's 60 seconds. With that log off it runs in 14 seconds, the row
leaves, and `make wpt` is 18 seconds on this two-core sandbox where it was
1 m 16 s.

## What was wrong

`tests/wpt/README.md` said what the row was, and said it wrong:

> `encodeInto-tail-unmodified.any.js` calls `assert_equals` once per byte the
> encoder did not write, which is somewhere near two million of them, and this
> engine's interpreter and harness take about half a millisecond for one: a run
> with the first 4 of its 70 prefix lengths takes 28 seconds, and the whole page
> had not finished after 20 minutes, where the runner allows 60 seconds. It is a
> speed boundary and not a behaviour one.

The count is right — 1,721,440 — and the conclusion "a speed boundary and not
a behaviour one" is right. What the time went on is not the interpreter.

**The harness keeps a record of every assertion.** `testharness.js`'s default
settings have `output: true`, and the `Tests` object reads it with the
document as a condition, so in a page it is on:

```js
this.output = settings.output && 'document' in global_scope;
```

Every exposed assertion goes through `assert_wrapper`, whose `try` is:

```js
if (tests.output) {
    tests.set_assert(name, args);
    new_assert_index = tests.asserts_run.length - 1;
}
```

and whose `finally` calls `get_stack()` — a stack read, `get_script_url()`
(a walk of `document.getElementsByTagName("script")`), a `new RegExp` built for
this assertion, and a `test()` of that pattern against every frame — and then
`tests.set_assert_status(...)`, which writes the stack into the record it
pushed. Nothing is thrown away: `tests.asserts_run` grows by one entry per
assertion, with the arguments and the stack.

**Measured in the page, 20,000 calls each:** `assert_true(true)` 1,379 ms with
the log on, 140 ms with `setup({output: false})` — 69 µs against 7 µs, so 62 of
the 69 were the log. The parts, 5,000 calls each: `new Error().stack` 15 ms
(2 µs, and the stack of that page is two lines and 24 characters, so the read is
not the cost), `new RegExp` of the harness's own pattern 29 ms (5.8 µs),
`document.getElementsByTagName("script")` 10 ms, the `src.match` loop over its
three scripts 33 ms, one `{name, args}` push 25 ms. A function that does the
same comparison as `assert_true` and nothing else takes 5 ms for 2,000 calls
(2.5 µs): the comparison was never the expense.

The record is also memory. A bench that drove the same machinery 100,000 times
was killed by this sandbox's memory limit rather than finishing; the file itself
grew without bound for ten minutes and printed no result, which the runner
reported as `(harness)` `TIMEOUT`.

## What changed

`tools/conformance/run_wpt.py`'s reporter — the page's stand-in for
`resources/testharnessreport.js` — starts with `setup({output: false});`, and
the comment above it says why, with the count and the two timings. It prints a
line for each subtest and one for the harness from
`add_completion_callback`'s arguments, and reads neither `tests.asserts_run`
nor the stack in it, so there was nothing to lose. `--self-test` gained three
checks and is 26 of 26: the reporter asks for no log, an ordinary run leaves the
harness's own time limit alone, and a longer `--timeout` still reaches it as
`timeout_multiplier`.

The rest is the list and the numbers:

- the row is out of `tests/wpt/expected-failures.txt`, with the comment above it
  rewritten to say what it was;
- `WPT_FLOOR` 10,135 → 10,136 in the `Makefile`, which is what the run reaches;
- `docs/metrics.json`'s `wpt` figure, and the counts `README.md`,
  `ROADMAP.md` and `tests/wpt/README.md` publish, from `make metrics`;
- `tests/wpt/README.md`'s "failures that are listed" section now says 10,136 of
  10,390 with 254 listed, and its account of this row is the measurement above
  rather than the guess.

No engine source changed, so no suite and no scoreboard other than this one.

## Measured

Before, the file alone, with the runner's own limit raised so it could finish:

```text
$ python3 tools/conformance/run_wpt.py --filter encodeInto-tail-unmodified --timeout 600
 * encoding/encodeInto-tail-unmodified.any.js     0/1
      1  too-slow-for-the-runner
real 10m3.563s
```

After, the same command without raising anything:

```text
 * encoding/encodeInto-tail-unmodified.any.js     1/1
```

and the page by itself, with the staged page the runner makes and a
`--wall-limit` of 100 s, 13.7 s of real time and `WPT-SUBTEST PASS` for
`encodeInto() leaves the destination beyond written unmodified`.

`make wpt`, both ways, on this two-core sandbox:

```text
before:  Web Platform Tests: 10135/10390 subtests pass in 208 files; 254 fail as listed, 1 fail and are not listed
         real 1m15.815s        (60 s of it the file's own TIMEOUT)
after:   Web Platform Tests: 10136/10390 subtests pass in 208 files; 254 fail as listed, 0 fail and are not listed
         real 0m18.536s
```

The reason the whole suite moved and not only this file: every page was paying
for its assertions, and the CSS parsing files make thousands.

## What is left

The file now costs what its assertions cost: 1,721,440 of them in 14 s is 8 µs
each, and a comparison that passes, through the harness's `rest`-argument
wrapper and `.apply`, is 2.5–5 µs of that. That is the interpreter's floor and
not this row's.

One figure from the measurement is worth a task of its own, and has one:
`new RegExp` builds and compiles a pattern every time it is called — 5.8 µs for
the harness's 24-character `/\btestharness.js:\d+:\d+/`, where a `test()` on a
31-character line is 2.7 µs — and the engine keeps no cache of a compiled
pattern by source and flags ([`docs/tasks/1434-a-new-regexp-of-the-same-source-compiles-again.md`](../tasks/1434-a-new-regexp-of-the-same-source-compiles-again.md)).
