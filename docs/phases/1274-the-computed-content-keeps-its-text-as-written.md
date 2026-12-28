# The alternative text of `content` is spaced, and a declaration that is not `content` is dropped

**Phase 1274, finding 1274.** Task 972 (row 67 of the open tasks, `docs/tasks/972-…md`) lists what is left of
the computed `content`. Two of its rows are measured here against Chromium 158 and are taken by this phase:

| the declaration | before this phase | Chromium 158 |
| :--- | :--- | :--- |
| `\"a\"/\"alt\"`, as the style keeps it and computed | `\"a\"/\"alt\"` | `\"a\" / \"alt\"` |
| `\"a\" b`, in a `style` attribute, through the setter, and in a rule | kept as `\"a\" b` | dropped; the value before it stays |
| a bare `a`, in the same three places | kept as `a` | dropped |
| `\"a\" /` (a slash with no alternative text) | kept | dropped |

The other rows of the task file stay open (relative URLs, escaped and non-ASCII URLs, counter arguments,
alternative text, `attr()` typing, uppercase SVG names), and the row stays open with them.

**The rule.** A `content` value is what CSS Generated Content 3 §2 grammars: strings, functions (whose
arguments are read where they are used), the four quote keywords, `normal` and `none` alone, and one `/`
between the content and the alternative text. Anything else at the top level is no `content`: a bare word or
a digit, or a second `/`. Such a declaration is dropped, as CSS says an invalid declaration is, so the value
it would have replaced stays. The `/` is written with a space on each side, and each side keeps its own form:
a string list is serialised as strings, and a counter or an `attr()` is kept as written.

**The fix.** `src/js/DomStyleBindings.cpp`, in `normalize_value`, the one checker of every declared value:
- `content_is_valid` takes the top-level tokens of the value (`content_skip_string` and `content_skip_parens`
  pass a string or a function whole) and refuses a bare word that is not one of the forms above, a digit, a
  second `/`, a `/` with an empty side, and `normal` or `none` beside another token.
- `content_top_level_slash` finds the one `/` at the top level, outside strings and parentheses (so
  `url(a/b)` keeps its slash).
- `content_with_spaced_slash` writes `L / R`, with each side canonicalised when it is a string list. When that
  differs from the value, `normalize_value` runs again on the spaced text, and the checks that follow (the URL
  serialisation of Phase 1056 among them) see all of it. It returns early for nothing else: an earlier version
  that returned `L / R` directly broke `tests/suites/1056-computed-content-url.cpp`, which expects
  `url(img.png)` read back as `url(\"img.png\")` in a value with a slash.
- The check runs after the global-keyword and `var()` branches, so `inherit` and a `var()` value are not
  refused.

The rule path needed no change of its own: a rule's `content` is stored through the same checker, and its
`cssText` and its `::before` now match Chromium.

**Measured after the fix** (`docs/probe-1274/page.html` and `probe.js`; Chromium 158 by `tools/watch/chrome.sh`, the
engine by `build/litebird --run-script`): the two outputs are identical line for line. Those lines include
the style-attribute cases above, the rule cases (`#r1::before { content: \"a\" / \"alt\"; }`, `#r2::before { }`,
`#r3::before { content: counter(x) / \"alt\"; }`, `#r4::before { content: url(\"a/b\"); }`), `inherit`, `none`,
`normal`, a setter that keeps `\"x\"` after `\"a\" b`, and `\"p\"/\"q\"` read back as `\"p\" / \"q\"`.

**Where it came from** (`git log -S`, checked on `main` at `0af84ba`):
- The text of `content` is kept as written because `content` was a known property with no grammar entry from
  the first value checks, **5b2657c51** (13 November 2026, \"DOM bindings: CSSStyleDeclaration ... value checks\").
  Nothing rejected a bare word for it there, and nothing has since.
- The string-only serialiser that handles `content` is **60c2786b3** (\"Serialize string-only content values\").
  It returns false for a `/` and for a bare word, and so the generic branch kept them. That is why the
  slash was never spaced and the bad declaration never dropped.

**Checks**, on the branch merged with `origin/main` at `6aa0475` (the lanes ran in that order, each exit 0):
`check_suites.py`; `check_docs.py --base origin/main`; `make test`; `make suite` for the suite of this phase;
`conformance`; `js-conformance`; `dom-conformance`; `url-conformance`; `xml-conformance`; `wpt`; `diff-trees`;
`diff-xml` (with `lxml`); `asan-build`; `fuzz` (plain build), with `tools/fuzz/fuzz_network.py --binary
build-asan/litebird` for the sanitizer build. `make -j2 -- asan-suite SUITE=tests/suites/1274-…cpp` passed
under the sanitizer build on the branch before its merge with `main` (the merge changes no engine source). The suite `tests/suites/1274-the-computed-content-keeps-its-text-as-written.cpp`
holds the values above. The 1,060-image page of task 1026 is not part of this task.
