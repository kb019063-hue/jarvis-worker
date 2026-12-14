# Finding 1121 — the rule that was a string

An `@import` has been in this engine's `cssRules` since Phase 1007, with the
right text and the right place, and every question a page can ask of it was
answered by the text it was written with. `cssRules[0].cssText` gave
`@import url(x.css);`, which is close enough that a diff of texts passes.
`href` gave `undefined`, `media` threw `TypeError`, and `type` gave 1, which is
`STYLE_RULE` — the constant for a kind of rule this one is not. Three answers
out of four were the object admitting it had nothing.

That is the third time in this run of work that the *text* was right and the
*object* was absent: Phase 1109 found `@supports` flattened into its parent's
list, and Phase 1065 found a shorthand echoing the text it was written with
while the layer that should have computed it did not exist. The shape is the
same each time. A model can carry a string it was handed without ever having
made the thing the string describes, and every measurement that reads the
string says the model is right.

## What gave it away

The landing session's page `ins` asks `what stands there` — the constructor
name *and* the `cssText` — in one line per rule. Against `main` it read
`CSSStyleRule @import url(x.css);` where the browser read
`CSSImportRule @import url("x.css");`. One line, and it names both faults at
once: the wrong object, and the URL not serialized as the `<url>` token CSS
Syntax writes. A page that asked only `cssText` would have found the second
and not the first.

The lesson is the one `tools/watch/compare.py`'s own docstring makes about
cases: a question that reads a string is not a question that reads the model.
The cheap measurement passes on the wrong model, and the constructor name is
what costs one line to add.

## Two faults that hid each other

`parse_namespace_prelude` read the prefix with a four-character lookahead from
the position a URL would start at, and then read the URI. For a prelude that
begins with `url(` the lookahead is right. For one that begins with a prefix
it is the *following* text that is tested, so `url` as a prefix was read as
the keyword, the prefix came out as `url`, and the URI was read from `(x)` —
which is nothing, so the whole statement was dropped as an empty URI.

Nothing noticed, because a `@namespace` with an empty URI is a legal default
namespace (`@namespace "";`) and `scan_namespaces` accepted it. The fault sat
there until the new `@import` reader was written in the same shape and
inherited the same cut, at which point every `insertRule('@import url(x.css);')`
began to fail with `SyntaxError` and the cause was three functions away.

The general point: **a helper's off-by-one is invisible while its callers'
inputs happen to be well-formed.** The fix was one lookahead, and the two
other callers were already wrong.

## Where the browser's order is not the standard's

CSSOM §6.4.3 says an `@import` "must precede all rules other than `@charset`
and `@layer` statements". Chromium 158 refuses one at index 1 of a sheet that
begins `@layer one, two;` — because it decides the position from the rules
*before the index*, and a `@layer` statement is not an `@import`. The same
sheet accepts an import at 0.

`@namespace` is stricter again, and in a way no reading of the text would
guess: it may not be *inserted* at all where a style rule stands anywhere in
the list, including after the index — `InvalidStateError` — while the same
call in front of an `@import` is a `HierarchyRequestError`. Two different
errors for two different reasons, and the browser gives each for one index of
one sheet (`@import url(i.css);` with an insert at 0 and at 1).

Both were found by writing the probe first and reading the browser's answers
before writing any code, which is the only order that works when the answer
is not what the document says.
