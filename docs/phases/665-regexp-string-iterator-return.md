# Phase 665: a RegExp string iterator has no built-in return

The iterator task said `return` on RegExp String Iterator remained open. That
is not a missing method: ECMA-262's [%RegExpStringIteratorPrototype%](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html#L40147-L40190)
is ordinary, inherits `%Iterator.prototype%`, and specifies only `next` and
`Symbol.toStringTag`; its instances have no initial `return`. Node v22.22.3
and Litebird both report `typeof 'a'.matchAll(/a/g).return === 'undefined'`.
Adding a built-in `return` would change observable protocol behavior.

The standalone suite checks prototype shape; breaking and resuming without
`return`; a user-defined or inherited `return` with correct receiver; null
getter, non-callable and primitive-return cases; original error precedence;
normal exhaustion; and early closure through `Iterator.prototype.take`. The
executable `python3 tools/conformance/verify_regexp_iterator_close.py` runs ten
matching scenarios against Node: 10/10 agree. This is an audit of existing
behavior, not an engine fix, so the suite is green on the base; it does not
claim a previously failing engine test. The task's remaining symbol-key
representation limitation is unchanged.

Validation: focused `make -j2 asan-suite
SUITE=tests/suites/665-regexp-iterator-close.cpp` passed. Local `make test`
passed 683 suites and 114 cross-origin checks; tree conformance 1973/1973,
JS 1153/1158, DOM 678/678, URL 1188/1188, XML 1718/1718, WPT 9570/9824
with no unlisted failures. `diff-trees`, `diff-xml`, fuzz, documentation,
suite shape and number checks passed. Full sanitizer and deep jobs are CI's.
