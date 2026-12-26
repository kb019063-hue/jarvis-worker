# Phase 1421 — Element reflects role and ARIA strings

## What was wrong

[ROADMAP row 34](../../ROADMAP.md) lists ARIA reflection as an accessibility
gap. On base `9176dc21145d4bf6c49979c5d7cd5cb17c2eb330`, Element has no
string-valued `aria*` accessors. Reading those IDL names yields undefined;
writing creates an unrelated expando. `role` exists only on HTMLElement and
uses non-nullable DOMString rules: missing reads empty, and null/undefined
become literal strings instead of removing the attribute.
A page that assigns `button.ariaLabel = 'Close'` therefore leaves no
`aria-label` for DOM consumers to read.

## What changes

`src/js/DomElementBindings.cpp` registers the 44 nullable DOMString members
of ARIAMixin: `role` and the 43 string-valued `aria*` properties. This uses
[WAI-ARIA's IDL and correspondence table](https://github.com/w3c/aria/blob/7c5538393f1653df2170e16c5912f1e4ba4bc71b/index.html),
and removes HTMLElement’s old shadowing `role` accessor in
`src/js/DomHtmlBindings.cpp`. This is not a camel-case-to-hyphen heuristic: e.g. `ariaAutoComplete` corresponds to
`aria-autocomplete`, not `aria-auto-complete`.

- Missing content attributes read as null, empty values as the empty string.
- Non-nullish writes use DOMString conversion, preserve raw whitespace/case
  and even invalid ARIA tokens, and write the content attribute. These are
  strings, including the boolean- and number-looking ARIA states.
- Both null and undefined remove the attribute. A failed conversion leaves
  the previous attribute intact and preserves the thrown value.
- Reflection explicitly addresses the null namespace, including on SVG,
  MathML and XML Elements. A namespaced attribute with the same qualified
  name is neither read nor changed.
- Existing attribute mutation hooks handle observers, live Attr objects and
  custom-element reactions. No second storage or attribute notification path.
- The accessors live on Element.prototype, with normal receiver checks and
  property descriptors, not as own properties on individual elements.

This is not accessible-name computation, token validation, an accessibility
tree, or a computed-role API. A native button's reflected role is null without
a `role` content attribute even though its implicit semantic role is button.
The [follow-up](../tasks/1421-accessibility-beyond-aria-strings.md) keeps the
remaining accessibility work explicit.

## Verification

The independent page `tests/computed/1421-aria-reflection.{html,js}` asks
238 snapshot questions: all 44 members on HTML, SVG, MathML and XML; each
prototype descriptor and receiver check; namespace collisions; raw strings,
null/undefined, booleans, numbers and failed conversion; cloning, shadow DOM,
attribute-node identity; observer records and synchronous custom reactions.
Chromium 158 supplies the expected answers committed in
`tests/suites/1421-element-reflects-aria-strings.cpp`.

Replay:

```
make -j2 all
make suite SUITE=element_reflects_role_and_aria_strings
# WATCH_STATE/pm/litebird is the saved base executable.
TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh tests/computed/1421-aria-reflection
```

At implementation commit `7443ee4`, against the saved base executable:

```
1421-aria-reflection: 238 lines; differ from the browser: main 235, with it 0; mended 235, LOST 0
```

The same independent page through the second reference:

```
python3 tools/conformance/compare_with_jsdom.py --binary build/litebird-main1421 tests/computed/1421-aria-reflection.html tests/computed/1421-aria-reflection.js
238 lines, 3 the same
python3 tools/conformance/compare_with_jsdom.py tests/computed/1421-aria-reflection.html tests/computed/1421-aria-reflection.js
238 lines, 238 the same
```

The native suite was run before the two engine changes: its snapshot assertion
fails (signal 6, make exit 2). Rebuilding with the implementation makes it pass:

```
one_suite: 1 suite(s) passed, each alone: element_reflects_role_and_aria_strings
```

Fresh `make -j2 test` passes **1,238 engine suites and 114 cross-origin checks**.
At the same implementation, broad plain checks pass:

- `make conformance js-conformance dom-conformance url-conformance xml-conformance wpt`:
  HTML **1,973/1,973**, JS **1,202/1,203** (one existing failure), DOM
  **678/678**, URL **1,188/1,188**, XML **1,718/1,718**; WPT
  **10,135/10,390**, 255 failures all listed, no unlisted failure.
- `make diff-trees`: four 1,500-page variants agree with corrected parse5.
- `make diff-xml` (lxml 6.2.1): 4,000 documents, zero differential failures;
  3,000 round trips, zero losses.
- `make diff-declarations diff-style-api diff-rules diff-computed diff-collections`:
  graded/excluded answers **5,930/195**, **4,340/73**, **7,706/0**,
  **2,646/36**, **14,012/0**; zero disagreements, unanswered questions or
  refusals in every lane, exact empty ledgers unchanged.

The own isolated ASan/UBSan suite passes (exit 0) on the same engine and
suite code, after the implementation was pushed:

```
make -j1 asan-suite SUITE=tests/suites/1421-element-reflects-aria-strings.cpp
one_suite: 1 suite(s) passed, each alone: element_reflects_role_and_aria_strings
```

The clean sanitizer rebuild used one compiler from the outset to fit the
3.9 GB sandbox; no concurrent heavy work or suppression. Full sanitizer/deep
suites remain the landing lot's CI, not a local full-run claim.
Exclusive `make -j1 fuzz` then passes (exit 0), with nothing heavy beside it:
400 parser mutations; 400 layout/render/image runs; 1,927 original XML inputs
and 600 XML mutations; 2,400 media mutations; 5,009 color inputs; Brotli's 53
valid/49 cap/6 invalid/2,000 mutated inputs; network 57 curated cases plus 150
mutations, all four planted controls caught. No finding or known exception.
The parser/pipeline/XML lanes use the built sanitizer executable; media,
color, Brotli and network use the target's normal-build helpers/binary.

No README suite count, expected ledger or floor changes.

## Cost

Run alone at `7443ee4`, using `tests/computed/1421-aria-reflection-cost.js`:

```
build/litebird --run-script tests/computed/1421-aria-reflection-cost.js tests/computed/1421-aria-reflection.html
```

Each case is 2,000 write/read pairs × three batches, with gc() between batches.
Two copies of the saved main executable establish the comparison noise.

| case | main A ms | main B ms | fixed ms | checksum main → fixed |
| --- | --- | --- | --- | --- |
| setAttribute/getAttribute control | 6/4/5 | 6/6/4 | 6/6/6 | 22,000 → 22,000 |
| ariaLabel assignment/getAttribute | 5/5/4 | 5/4/6 | 6/6/6 | 8,000 → 22,000 |

The second case now performs real attribute writes rather than expando writes;
this is added work, not an equal-work speedup claim. Millisecond-scale timings
are too coarse to distinguish a small regression from control noise. Each realm
also now registers 44 pairs of prototype accessors rather than no ARIA strings
and a single HTML-only role pair; that setup is not timed by this warm-loop probe.
