# 1242. A reading that looks wrong may be the standard, and the tests that hold it are in a lane nobody runs

`tests/suites/1242-regexp-escape-readings.cpp`, added by
[phase 1242](../phases/1242-regexp-escape-readings.md).

## What was wrong

`RegExp.escape` landed with three readings in `tests/test_suite.cpp` and
nothing else, and the directory that holds the rules — test262's
`built-ins/RegExp/escape`, nineteen tests and a `$262` one — is not among the
twenty-one directories the default lane runs. This phase spent an hour being
wrong about the method before pinning it, and the hour is the finding.

The first reading taken was `RegExp.escape('a-b.c')`, which answers
`\x61\x2db\.c`. Every character but the last two looks escaped, and the
conclusion drawn from it was that the function over-escapes: that a
punctuator inside a string should come out as itself and only the fourteen
syntax characters take a backslash. The standard says otherwise.
`EncodeForRegExpEscape` has a step for the sixteen other punctuators —
`,-=<>#&!%:;@~'`` `"` — and sends each of them to `\xNN`, so `\x2d` for `-`
is right and `\-` would be the defect. test262's
`escaped-otherpunctuators.js` is the whole answer, in one `assert.sameValue`
on the sixteen of them joined, and it is a file that nothing in the tree runs.

## The three things worth keeping

**A reading that looks like over-escaping is the standard's escaping.** The
five control characters are the same trap in the other direction: `\t\n\v\f\r`
come out as their short forms, while every other WhiteSpace character comes
out as `\xNN` (`\x20`, `\xa0`) or, above U+00FF, as `\uXXXX` (`\ufeff`,
`\u202f`). A mending that sent all of WhiteSpace to hex would read as a
simplification and would be a change of behaviour. The suite says which is
which, and says why in the comment above that line.

**The lane that grades a feature is not the lane that runs by default.** The
twenty-one default directories are Object, Reflect, Function, Error,
NativeErrors, Symbol and fourteen of `language/`; `built-ins/RegExp`,
`built-ins/Set`, `built-ins/Uint8Array` and `built-ins/Math` are outside it.
What that costs is not unknown — it is unmeasured, and this phase measured
three of them on the pinned commit (2e58f87d8350):

| the directories | tests | pass | what the failures are |
| :--- | ---: | ---: | :--- |
| `built-ins/RegExp/escape` | 20 | 19 | `cross-realm.js`, `$262` |
| `built-ins/Uint8Array/{from,to,setFrom}{Base64,Hex}`, `Math/sumPrecise`, `Promise/try`, `RegExp/escape` | 115 | 109 | 5 `$262`, 1 BigInt literal |
| `Set/prototype/{union,intersection,difference,symmetricDifference,isSubsetOf,isSupersetOf,isDisjointFrom}`, `Map/groupBy`, `Object/groupBy`, `Iterator/from` | 233 | 208 | all 25 are BigInt literals |

**Two absences account for every one of those failures, and neither is a
defect of the function under test.** The newest built-ins are, as far as these
367 tests can tell, conformant: they lose only the tests that spell a BigInt
literal — the engine has no `BigInt`, so the file does not parse — and the
tests that ask the host for `$262.detachArrayBuffer` or `$262.createRealm`,
which the runner has no hook for. A row for either of those two is a row for
the absence, not for any one method, and the numbers above are what it would
start from.

## What was found and left alone

Suspecting the engine of over-escaping also meant reading the implementation,
`regexp_escape_string` in `src/js/BuiltinsRegExp.cpp`, line by line. It is
right, in the order the standard takes the cases: initial character first,
then syntax and `/`, then the five short forms, then the other punctuators,
then WhiteSpace and the surrogates. Nothing was changed there, and one
question was left open rather than answered by guesswork: U+0000 is in no
branch of that function, so it comes out as itself, which is what the
standard's fallback says and what no test in the directory checks.
