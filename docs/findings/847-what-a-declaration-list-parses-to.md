# Finding 847 — what a declaration list parses to

Status: **open**. The lane is Phase 847's
(`docs/phases/847-a-declaration-list-parsed-and-serialised.md`): 200 generated
pages of `style` attributes, 5,937 graded answers, 188 excluded because the two
references disagree, **498 answers this engine gives that both of them refuse** —
8.4% of what was graded, against 1.6% in Phase 814's declaration-API lane and
6.8% in Phase 806's computed-style lane. Eight causes; six are new rows, two are
rows the earlier lanes opened.

That ratio is the finding. The other two lanes found this engine's CSSOM object
model and its computed values in good order — the ordered map, `cssText`'s
serialisation, the priorities, the attribute, the bridge to `getComputedStyle`
all agree with two independent implementations. What does not is the layer
beneath them: tokenisation, escape decoding, string serialisation, and the error
recovery that decides which declarations survive.

## The eight causes

1. **An escape in a property name or a value is not decoded** — 124 answers.
   `\63 olor: red` (an escaped `c`) is the declaration `color: red` to both
   references and nothing to this engine; `color: \72 ed` is `color: red` to them
   and nothing here; so is `COLOR: \52 ed`. CSS Syntax 3 §4.3.8: an identifier is
   consumed with its escapes decoded, and §4.3.6 does the same inside a string.
   The engine stores neither, which means its tokeniser never decodes — the
   declaration is dropped as if the property were unknown.
2. **A string is not serialised canonically** — 129 answers, and the largest
   single group is `content: "\22 x"` at 57. Both references read it back as
   `content: "\""x";` — the escaped quote decoded and then re-escaped for the
   serialisation — and `content: 'x'` as `content: "x";`, single quotes becoming
   double. This engine keeps the source text: `"\22 x"`, `'x'`. And an
   unterminated string at the end of the list (`content: "unclosed`) is *closed*
   by both references — CSS Syntax 3 §4.3.4 makes EOF a parse error but still a
   string token — while this engine keeps the opening quote and drops no
   declaration, so `cssText` is `content: "unclosed;` with a quote that never
   closes.
3. **A vendor-prefixed property is stored** — 91 answers.
   `-moz-appearance: 7px` and `-webkit-box-shadow: 7px` both leave a declaration
   behind here (the second serialised as `box-shadow`), where both references
   refuse the name. This is Phase 814's cause 2 reached through the parser
   instead of through `setProperty`: a `style` attribute goes through the same
   accept-the-prefix path, and the value is still never checked.
4. **A function left open at the end of the list is refused** — 44 answers.
   `color: rgb(1,2,3` with no closing parenthesis is `rgb(1, 2, 3)` to both
   references — CSS Syntax 3 §4.3.9 consumes a function to EOF and the component
   values are `1, 2, 3` — and the declaration is dropped here.
5. **A shorthand sets fewer longhands than the references** — 46 answers, the row
   Phases 806 and 814 already opened: `text-decoration` (16, missing its
   thickness), `transition` (12), `place-items` (11) and `font` (7, six longhands
   against nineteen).
6. **`!important` loses to a later normal declaration** — 26 answers.
   `color: red !important; color: blue` in one declaration list keeps
   `color: red !important;` in both references and `color: blue;` here. CSS
   Cascade 4 §6.1 compares importance before specificity and before order, so the
   later normal declaration cannot win — and this is not a parsing defect, it is
   the block deciding its winner in the order the declarations arrived.
7. **An empty custom property is dropped** — 20 answers. `--x: ` (nothing after
   the colon) is `--x: ;` — a declaration with an empty value — to both
   references, and nothing here. CSS Variables 1 §2 allows any token sequence as
   a custom property's value, including none.
8. **`calc()` terms keep the order they were written** — 18 answers.
   `width: calc(10px + 2em)` serialises as `calc(2em + 10px)` in both references
   and as written here. CSS Values 4 §10.1: the terms of a sum are serialised in
   a canonical order (numbers before dimensions, then by unit), which is what
   makes two equal `calc()`s the same text.

Six new rows, and two rows that already existed. None is fixed here.

## The 188 excluded questions

Where the references disagree the lane does not grade, and the disagreements are
about the shapes a serialiser decides or about the document rather than the
parse:

| question | jsdom 31 | Chromium 158 | why |
| :--- | :--- | :--- | :--- |
| `length` after `background: …` | `11` | `9` | the two expand the shorthand into different longhand sets |
| computed `width` | `auto` | `784px` | jsdom leaves the keyword, Blink writes the used width |
| computed `background`, `list-style`, `color` | one shorthand text | every longhand | the two serialise a shorthand differently |
| computed `background-image: url("a b.png")` | `url("https://example.test/selector-case.html")` | `url("a b.png")` | jsdom resolves against the document, Blink returns what was written |

The last is the page's base URL, and it is why the corpus asks the computed value
of the property the list names rather than of its `url()`s: a question about the
document is not a question about the parser.

## What the ledger's 498 lines are

One line per `(case, element, question)`, as in the two earlier lanes, and the
shape of a cause is why there are so many: an escape in a property name is
counted by `cssText`, by `length`, by `getPropertyValue` and by
`getComputedStyle` on the same element, so 124 answers come from four lists and
31 elements. The two largest causes — escapes and string serialisation, 253
between them — are half the ledger, and they are the same defect at two points of
the tokeniser.

The corpus is pinned to 200 cases at seed 1. A line whose answer starts agreeing
fails the run until it is deleted, which is how a fix to any of the eight will
announce itself; a fix to the tokeniser will take a large block of these lines out
at once, which is the other thing the ledger is for.
