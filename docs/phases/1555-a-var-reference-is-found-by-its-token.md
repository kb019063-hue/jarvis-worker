# A `var()` reference is found by the token, not by the letters

**Phase 1555** closes the cause [finding 1514](1514-a-var-argument-list-was-stored-verbatim.md)
measured and left open, which [847](../tasks/847-a-declaration-list-parsed-and-serialised.md)
records as row 14 of what it has open: the substitution scanner used to find a reference by the substring `var(`, and this engine
now finds it the way the tokenizer does. Both faces of that were wrong, and in opposite
directions. A spelling the page escaped was missed — `--x: \76 ar(--y)` is `var(--y)` to CSS
Syntax 3 §4.3.4, and `value.find("var(")` never saw it, so the substitution never ran. A reading
of `var` behind a token boundary was invented — `--x: foo\2d var(--y)` is the function
`foo-var`, `--x: 1var(--y)` is one dimension with the unit `var`, `--x: #var(--y)` a hash and
`--x: @var(--y)` an at-keyword, and each of those four was treated as a reference by one door or
another. Over 37 spellings of a reference and its near-misses read at 6 doors — 222 answers —
the branch base disagreed with both references on **57** of them and this head on **10**, with
**47 mended** and no answer this change made worse; the ten are listed at the end, and every one
of them was already there.

## One scan, and the doors that read it

`css_variable_call_at` (`include/litebird/css/CssText.hpp:448`) is the answer to *where is the
next `var()` call*, written once, next to the tokenizer rules it reads — `css_opens_ident`
(`:385`), `css_consume_ident` (`:403`), `css_consume_number` (`:424`), `css_url_token_end`
(`:226`) and `css_paren_closes` (`:197`). It walks the text as component values: a string is one
token, a comment is none, a `url(` is a url token whose text holds no function however it reads,
an escape belongs to the identifier it stands in, a number takes the letters after it as its
unit, and an at-keyword or a hash carries a name of its own (§4.2.1, §4.3.1, §4.3.7, §4.3.8). A
call is what is left: an identifier token whose decoded name is exactly `var`, ASCII case set
aside, ending at the `(`. Three questions are built on it and no door writes its own any more —
`css_holds_variable_call` (`:506`) for a value that holds a reference anywhere,
`css_begins_with_variable_call` (`:514`) for a value that *is* one, and `css_holds_var_function`
(`:547`), which is the scan with the one requirement its six callers have always had: that the
`(` closes. `find_var_function`, the substitution's private reader, is gone.

Where the scan is read, counted on this head: `src/js/DomStyleBindings.cpp` **50** lines (the
value door — `setProperty`, `cssText`, `removeProperty`, `getPropertyValue`,
`has_unresolvable_token` `:2257`, `substitute_vars` `:12891`), `src/css/StyleResolver.cpp`
**13** (the cascade and `StyleResolver::resolve_var_functions`, `:7986`),
`src/render/SvgRenderer.cpp` **5** (the presentation attributes and `style=` on an SVG element)
and `src/css/CssParser.cpp` **4** (the reject door, the section below): **72 lines in `src/`**,
plus 8 inside `include/litebird/css/CssText.hpp` where the scan is called from the tests the
header itself writes. Of those, **57 were literal `find("var(")` pre-filters** — 43 in
`DomStyleBindings.cpp`, 11 in `StyleResolver.cpp`, 3 in `SvgRenderer.cpp` — and the rest asked
in their own words (`scan_functions` had already written `rfind("var", 0)`, `#define var(`, an
argument index). What a pre-filter was asking was `value.find("var(") != std::string_view::npos`,
a letter test and not a token test, so it could not agree with the grammar it was gating.

The name a reference gives is decoded too — `css_decoded_ident`
(`include/litebird/css/CssText.hpp:524`) at the two places a `var()`'s first argument becomes a
lookup (`src/js/DomStyleBindings.cpp:12991`, `src/css/StyleResolver.cpp:8092`) — so `var(--\79)`
is the reference `var(--y)` is. That is the reference's *argument*, which is CSS text; a name a
script hands `setProperty('--\79', …)` is not CSS text and both references keep it literally,
which is asked and answered in the corpora and is not this row's cause.

## The reject door reads the same scan

Finding 1514 landed `variable_call_invalid` with the rule that an escape spells a name
character, and it is the same question as the substitution's: *is this `var(` the call whose
argument list this is*. Three readers were written against the shared walkers instead of beside
them: `function_name` (`src/css/CssParser.cpp:2615`) is now `css_consume_ident` read forward
from the boundary and returns nothing unless the name ends at the bracket;
`variable_call_invalid` (`:2633`) skips an at-keyword, a hash and a number with
`css_consume_ident` and `css_consume_number` rather than treating the letters after them as
another name; and `scan_functions` (`:70`), which answers `css_scan_var_functions` (`:857`) for
the SVG doors, reads the name the same way. That is why the reject door and the substitution
cannot fall out of step here: they call the same functions. `--x: 1var(a; b)` and `--x: @var(a;
b)` are kept whole by all three implementations because neither is a `var()` call, and `--x: \76
ar(a; b)` is refused because it is one.

The one `var(` substring test left in `src/` is `css_invalid_name_or_image_escape`
(`include/litebird/css/CssText.hpp:848`), which asks about text it has already decoded — a
different question, and the row about escapes in a property name owns it.

## What the corpora ask now

`--x: foo\2d var()` was held back from both corpora next to the comment that said why.
It is in, and so are its neighbours, at every read each lane has.

* **`tools/computed/declarations.py`**: six declaration lists joined `CUSTOM_BOUNDARIES`,
  the corpus 145 to 151 — `--x: foo\2d var(); color: red`, `--x: \76 ar(--y); color: red`,
  `--x: var(--\79); --y: 5px; color: red`, and the `1var(--y)`, `#var(--y)` and `@var(--y)`
  shapes that are no call at all. The 200-case run grades **6,017** answers with 108
  excluded, 0 disagreements and **no new ledger line**; the expanded runs are green too
  (11,810 with 285 excluded at 400 cases seed 3, 29,760 with 650 at 1,000 cases seed 2).
* **`tools/computed/style_api.py`**: four values joined `VARIABLES`, the vocabulary 281 to
  293 operations and the `var()`- and escape-bearing ones to 203 — the gate `foo\2d var()`
  at the value door on `--x`, on `margin-top` and through the camelCase accessor, plus
  `1var(--y)`, `#var(--y)` and `@var(--y)`. The 200-case run grades **4,403** with 74
  excluded, 0 disagreements, **ledger still empty**.
* **`tools/computed/vars_corpus.py`**: six question types joined the read list, 49 to 55 —
  `\76 ar(--a)` substitutes, `var(--\79)` names `--y` (declared through a `style` attribute,
  since the parse door decodes a name and the object door does not), `foo\2d var(--a)`
  substitutes nothing, `V\41R(--a)` is `VAR(--a)` and substitutes, the escaped empty call
  `\76 ar()` is refused at the compute door, and `margin-top: @var(--a)` is refused as the
  value it is not. The run grades **2,981** with 0 excluded, 0 disagreements and an empty
  ledger.
* **`tests/suites/1555-a-var-reference-is-found-by-its-token.cpp`**: the same rule under
  `assert` — ten declarations a page writes read at five doors, and nine values a script
  writes through `setProperty` — each measured against both references before it is stated
  (`scratch/probe12.py`, `scratch/probe13.py`: 60 and 45 answers, none apart).

Two shapes are deliberately *not* in the CSSOM lanes: `margin-top: \76 ar(--y)` and
`margin-top: var(--\79)` are stored, and the two references write the declaration back with
the escape while this engine writes the character it stands for (`getPropertyValue` and
`cssText` both, at the script door only — through a `style` attribute this engine writes it
as given too). That is the serialiser's rule, the one Phase 961 settled for `font` and
`content`, and finding 1514 is not about it; the shapes are asked at the parse door, where
the computed answer is what this row is about.

## Gates

| Lane | Result |
|---|---|
| `make test` | 1,333 suites, 0 failures; cross-origin 114 checks, 0 failures |
| `make diff-declarations` | 6,017 graded, 108 excluded, 0 disagreements, ledger 0 lines |
| `make diff-style-api` | 4,403 graded, 74 excluded, 0 disagreements, ledger 0 lines |
| `make diff-vars` | 2,981 graded, 0 excluded, 0 disagreements, ledger 0 lines |
| `make diff-computed` | 2,646 graded, 36 excluded, 0 disagreements, ledger 0 lines |
| `make diff-values` | 5,626 graded, 0 excluded, 0 disagreements, ledger 0 lines |
| `make reference-diff` | 36 pages, 321 boxes, 0 disagree |
| the three mutation lanes | 200 perturbed: answers moved in 169 / 200 / 196 |

## What the trial page said

`tools/watch/try.sh --cases ': '` on a page written for this row — 37 spellings of a reference
and its near-misses, each read at 8 doors (the attribute, a rule, a sheet, `getPropertyValue`,
the computed `--x`, `margin-top` and `width`, and the `setProperty` door), **296 lines**, run on
the head that carries `main` against `main` itself:

```
vartoken: 296 lines; differ from the browser: main 102, with it 50; mended 52, LOST 0
vartoken: 37 cases; as the browser has them: main 0, with it 0; LOST 0 case(s)
```

The two lines below were taken on a page that lived in `/tmp/watch/pgs/1555/` and died with the
sandbox it was written in; the shapes it asked are in `docs/findings/1514-*.md` and were never in
the tree. **#1613 puts the instrument there**: `tools/computed/1555-var-token-page.py` writes
`tests/computed/1555-var-token.{html,js}` — the same 37 spellings at the same 8 doors, 296 lines —
and a re-run needs only `git worktree add /tmp/pre <main from before this phase>`, built once as
`$WATCH_STATE/pm/litebird`:

```
WATCH_STATE=/tmp/watch TRY_LOT=build/litebird \
  bash tools/watch/try.sh --cases ': ' tests/computed/1555-var-token
```

Measured that way on 29 December, with `pm` = `786f5e22e` (the `main` this phase landed into) and
the lot's binary from the tree that holds it, Chromium 158 as the third voice:

```
1555-var-token: 296 lines; differ from the browser: main 31, with it 9; mended 22, LOST 0
1555-var-token: 37 cases; as the browser has them: main 24, with it 34; LOST 0 case(s)
```

**LOST 0 again**, and the 9 that stay `left` are the same shapes the section below lists —
`url(var(--y))` at the four value doors (the browser refuses the declaration, which is why the
rule door still carries the previous case's value: a refused `setProperty` changes nothing), the
comment token stream at `rule` and `api`, and `.var(--y)`. It differs from the 296 lines above in
its two `differ` counts, because this page asks the attribute round-trip through
`getAttribute('style')` and holds no shape whose serialisation the two references split on; 31 and
9 are the numbers to re-take from the tree, 102 and 50 are what the lost page measured.

**LOST 0**, by the line and by the case, which is what task 847 row 14 asks the trial to prove:
nothing an agreement was keeps being given after the scan replaces it. The lines that stay
`left` are the shapes below, plus nine `txt` lines that differ because a `\7` in my own page was
eaten by JavaScript before either engine saw it — both engines were handed the same bytes, so
those lines say nothing about the row.

## The ten answers this row did not close

They are the same ten on the branch base, and each belongs to another row:

* `--x: url(var(--y))`, at five reads (the `style` attribute, the rule, `cssText`, the
  attribute, the serialised sheet): both references refuse the declaration and this engine
  keeps it. The question is what a url token is, which is the row `url(var())` belongs to in
  [finding 1514](1514-a-var-argument-list-was-stored-verbatim.md)'s list of what stays open.
* `--x: var(--y` unterminated, written to a `style` attribute: both references give the
  reference its value and this engine refuses the declaration — the other half of that same
  list.
* The serialisation of an escaped spelling at `getPropertyValue` and `cssText`
  (`\76 ar(--y)`, `var(--\79)`), at the script door only: the serialiser's rule, the one
  Phase 961 settled for `font` and `content` and Phase 1526 for a bare value.
* `--x: --var(a; b)` and `--x: --func(a; b)`, which both references refuse and this engine
  keeps: a dashed ident in front of a bracket, at a custom property's value door.
* `fill: <anything invalid>` on an SVG element, which answers the written text here and the
  initial `rgb(0, 0, 0)` in both references — for `nonsense` and `foo(1)` as much as for
  `1var(--y)`, so it is the presentation-attribute grammar and not the scanner.
