# The WPT runner runs a `.any.js` test, and the encoding suite's script tests come with it

## What was wrong

`tests/wpt/README.md` said of the encoding suite: "The `encoding/` pages left
out were the ones that call a browser's `TextDecoder` and `TextEncoder`; those
globals are exposed to script since Phases 127 and 163 (with `{stream: true}`
decoding and `encodeInto()`), so the pages can be taken when someone works the
encoding rows — they are not vendored yet." All 25 of those files are
`*.any.js`, and the runner could not take one: `is_test_file()` in
`tools/conformance/run_wpt.py` accepted `.html` and `.xhtml` and nothing else,
because a `.any.js` file is not a page. wptrunner reads the `// META:` lines at
the top of the file, chooses a global, and serves a page that includes the
harness, the file's `script=` prerequisites and the file; this runner had no
such step, so the whole script half of the encoding suite — the part that
tests the browser's *decoder* rather than the tables — was outside the
corpus, and the count `make wpt` reports said nothing about `TextDecoder`.

## What changed

`tools/conformance/run_wpt.py`:

- `is_test_file()` accepts a file whose name ends in `.any.js` (the
  `resources/`, `support/` and `common/` exclusions are unchanged), so such a
  file is a test file of the suite and is run like the others.
- `any_test_page()` makes the page: the `// META:` lines of the file's top
  comment block are read for `global=`, `script=`, `title=` and `timeout=`,
  and the page is the harness, `testharnessreport.js` (which the runner
  replaces with its reporter, as for every page), each prerequisite as a
  `<script src>` from the suite root, and then the file's text as one script.
  A `// META: global=` that does not name `window` and a `// META: variant=`
  are refused with a `(harness)` row that says which, rather than run wrong:
  this runner has no worker global, and a variant is another run of the page
  with a query string, so one run would report one variant and lose the rest.
- `run_file()` stages that page (as `<name>.any.js.html`) and inlines its
  scripts the way it inlines an HTML page's, so the engine is given one file
  and the tests are unchanged.

Vendored from the same upstream commit `f2b7b7add0` (14 November 2026),
byte for byte and with their Git blob ids in `MANIFEST.txt`: 18 `.any.js`
tests and the 3 resources they include (`encoding/resources/encodings.js`,
`decoding-helpers.js`): `api-basics`, `api-replacement-encodings`,
`api-surrogates-utf8`, `encodeInto-tail-unmodified`, `iso-2022-jp-decoder`,
`replacement-encodings`, `textdecoder-{arguments,byte-order-marks,eof,fatal,
fatal-streaming,ignorebom,labels,mistakes,utf16-surrogates}`,
`textencoder-{constructor-non-utf,utf16-surrogates}`,
`unsupported-encodings`. The seven `.any.js` files of the suite that are left
are left where they were, and `tests/wpt/README.md` now
says for each what the runner would have to learn.

`WPT_FLOOR` in the `Makefile` goes from 9,570 to 10,123, `docs/metrics.json`
carries the new measurement, and `README.md`'s row for the corpus says 208
files and 261 listed failures.

## How it was verified

`make -j2 all` then `make wpt`:

```text
Web Platform Tests: 10123/10384 subtests pass in 208 files; 261 fail as listed, 0 fail and are not listed
```

Before this: 9,570 of 9,824 in 190 files. The 18 new files carry 560 subtests;
553 pass. The 7 that do not are listed in `expected-failures.txt` with a word
each and are the subject of the finding below; every one of them was measured
on its own through the engine (a page run by `build/litebird`) rather than
read off the test.

The runner's own step has an oracle of its own, `--self-test`, which needs no
engine and no suite: it builds four small `.any.js` files in a temporary
directory and asserts what the page is made of — which files are test files,
the harness and the reporter, a `script=` relative to the file's directory and
one from the suite root, the title, `timeout=long`, the file's own text as the
script, the refusal of a worker-only global and of a variant — and then that
`inline_scripts()` inlines the harness and the prerequisites, puts the reporter
in place of `testharnessreport.js` and leaves the test's own script alone.

```text
$ python3 tools/conformance/run_wpt.py --self-test
run_wpt --self-test: 17/17 checks pass
```

The runner was also checked against the upstream copy it claims: every new
file's `git hash-object` equals the blob id `MANIFEST.txt` records, and
`verify_copy()` — which runs before every `make wpt` — reports nothing.

`python3 tools/ci/check_docs.py --base origin/main` and
`python3 tools/ci/check_numbers.py` are clean. Nothing under `src/` or
`include/` is touched: this is the corpus and the tool that runs it, so no
unit suite is added and none changes; the oracle it adds is the corpus itself,
which is what the other 190 files are.

## What is still open

The five decoder defects the new tests found are open and are described in
[`docs/findings/1328-the-encoding-script-tests-find-five-decoder-defects.md`](../findings/1328-the-encoding-script-tests-find-five-decoder-defects.md).
`encodeInto-tail-unmodified.any.js` does not finish inside the runner's 60
seconds (about two million `assert_equals` calls in one test; measured at
about half a millisecond each), and is listed as a `(harness)` `TIMEOUT`.

The rest of the suite's script half still needs runner features rather than
pages: `META: variant=` (three files), a worker global (none of the vendored
files needs one, but ten of the 25 name `dedicatedworker` as well as `window`),
`/common/sab.js` and `/common/subset-tests.js` (five files), `/resources/
idlharness.js` and WebIDL (`idlharness.any.js`), Web Streams (`streams/`), and
the `.window.js` files, which are the same shape as the `.any.js` ones.
