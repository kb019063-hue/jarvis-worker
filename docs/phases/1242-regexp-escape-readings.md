# Phase 1242: The nineteen readings of `RegExp.escape`

`built-ins/RegExp/escape`, [finding 1242](../findings/1242-regexp-escape-readings.md).

## What was wrong

`RegExp.escape` is in the engine, and `tests/test_suite.cpp` held three
readings of it: the `\xNN` an initial letter or digit takes, the fourteen
syntax characters and `/`, and one round trip. The rules the method is
actually made of — which of them are the standard's and which are what a
reader expects — were held by nothing that runs, and the directory where they
are written down, test262's `built-ins/RegExp/escape`, is not among the
twenty-one directories the default lane runs.

## What changed

- **`tests/suites/1242-regexp-escape-readings.cpp`** — one suite, eight
  blocks, the nineteen tests of that directory minus the one that asks for
  `$262`, read as eight answers:

  | the class | what is pinned |
  | :--- | :--- |
  | the initial character | `'1111'` → `\x31111`, `'aaa'` → `\x61aa`, `'.1'` → `\.1`, and all 62 letters and digits as a first character against all 62 as a second |
  | the syntax characters | `^$\\.*+?()[]{}|/` → each with a backslash; fifteen characters, fifteen of them |
  | the other punctuators | `,-=<>#&!%:;@~'`"` → `\x2c\x2d\x3d\x3c\x3e\x23\x26\x21\x25\x3a\x3b\x40\x7e\x27\x60\x22` |
  | WhiteSpace | `\uFEFF` → `\ufeff`, ` ` → `\x20`, `\u00A0` → `\xa0`, `\u202F` → `\u202f` |
  | the five control characters | `\t\n\v\f\r` → `\t\n\v\f\r`, short forms and not hex |
  | surrogates and code points | a lone `\uD800`/`\uDFFF` → `\ud800`/`\udfff`, `\uD83D\uDE00` and `你好` as they stand, and the space in `Γειά σου` not |
  | the point of it | eight samples, anchored with `new RegExp('^' + RegExp.escape(s) + '$', 'u')`, each matching itself, and an escaped `.` not matching `x` |
  | the refusals | six non-strings and `Symbol`, each a `TypeError`, `new RegExp.escape('a')` a `TypeError`, `.length` 1 and `.name` `'escape'` |

- No engine source changed: every one of the readings above already answered
  as test262 asks. The suite is the only file.

## What it was measured with

```
python3 tools/conformance/run_test262.py built-ins/RegExp/escape
                                 # 20 tests run, 19 pass, 1 fail — cross-realm.js
                                 # needs $262
make test                        # All 1100 engine test suites passed
python3 tools/ci/check_suites.py # 710 suites are files of their own, each in form
python3 tools/ci/check_docs.py   # 0 failure(s)
```

The suite was also run under the sanitizers, alone, after the push:
`make -j2 asan-suite SUITE=tests/suites/1242-regexp-escape-readings.cpp`.

## What is still open

- **`built-ins/RegExp` is not in the default lane**, and adding a directory
  there moves `test262_default_directories.before_of`/`now_of` (15,686), which
  is the landing session's number and not this phase's. The measurement is in
  the finding so that the row can be written from it.
- **`cross-realm.js`** needs `$262.createRealm`, which the runner has no hook
  for; nothing in the tree does.
