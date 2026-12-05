# Finding 806 — what three implementations answer

Status: **open**. The lane is Phase 806's
(`docs/phases/806-a-computed-style-differential.md`): 200 generated pages, 2,646
graded `(element, property)` answers, 36 excluded because the two references
disagree. Its first run found 193 answers this engine gave that both references
refused. Phase 809 closed the logical margin/padding longhand cause and its
axis-shorthand follow-up. The current ledger has 83 disagreements: Phase 809
reduced it to 95, and independent computed-keyword fixes in Phase 818 reduced
it further. The other seven original causes remain open.

## Where the lane came from

Before the pull request existed, a hand-written probe asked the same three
implementations 72 declarations. Sixty-six were graded and the engine answered
every one of them: lengths in `px`, `em`, `rem`, `in`, `pt`, `pc` and `cm`,
`border-top-width` as `0px` with no style beside it, `outline-width`,
`caret-color` with alpha, `aspect-ratio: 16 / 9`, `gap: 3px` reaching
`row-gap` and `column-gap`, `inset-block-start: 7px` copied onto `top` (Phase
789, landed), and the whole of the shorthand expansion for `margin`, `padding`,
`border`, `font`, `list-style`, `flex`, `text-decoration`, `gap`, `overflow` and
`inset`.

Six were excluded, and the hard half of the probe — 52 declarations plus 15
inherited properties on a child, `all: initial`, an `@media` block and an
`@supports` block — found five defects: `all` resetting nothing, `display: inline
flow-root` read `block`, `transition` and `place-items` expanding to nothing, and
`var()` answered as the text that was written. The lane was then built to ask
those questions on purpose, 200 pages of them, and found the eighth.

Five of the eight were found by the probe and three by the lane: the logical
*margins and paddings* with no physical partner (Phase 789 took the insets), the
zero serialised `0`, and `text-decoration` expanding too far. That is the
argument for the oracle, in numbers: a hand-written probe of 124 declarations
found five causes; 200 generated pages found eight.

## What the two references agree about

jsdom 31.0.0 and Chromium 158.0.0 agree on 2,646 of 2,682 asked answers.
Phase 809 left the engine giving their answer for 2,551 of those; after the
independent computed-keyword fixes in Phase 818, the current ledger has 2,563
matching answers. Where the references agree, they agree exactly, as text: not
"within a pixel" but the same string.

- every absolute length in `px`, `in`, `pt`, `pc`, `em` and `rem`, including a
  `calc()` of two of them (`calc(10px + 2em)` is `42px` at a 16px font);
- a colour in every form the parser takes, `#abc` included, `rgb(1 2 3 / 50%)`
  and `hsl()`, with alpha, and `transparent` as `rgba(0, 0, 0, 0)`;
- `currentcolor` resolved to the inherited colour, in a border and an outline;
- a border or outline width with no style beside it as `0px`, and with `none`
  beside it as `0px` (Phase 781 and Phase 790, landed);
- the shorthands `margin`, `padding`, `border-width`, `border-style`,
  `border-color`, `border-radius`, `gap`, `overflow`, `inset`, `flex`,
  `list-style-position`, `grid-template-columns`, `grid-auto-flow`, and
  `background`'s colour and `repeat` longhands when the shorthand set them;
- `display: inline flow-root` as `inline-block`, `flex-basis: content`,
  `min-width: max-content`, `z-index: auto`, `line-height: normal`,
  `font-weight: bolder`, `opacity: 0`;
- fifteen inherited properties on a child that inherits them, and the eight
  `all`/`unset`/`inherit`/`initial` questions' *own* values (the defect is what
  `all` does to the *other* properties);
- an id rule over a class rule, `!important` over an id, `!important` over the
  `style` attribute, a rule inside a matching `@media` and inside a matching
  `@supports`, and no rule from a query that does not match.

## What the two references do not agree about

Thirty-six questions out of 2,682 are excluded, and each one is a reason the
vocabulary is what it is:

| declaration | jsdom 31 | Chromium 158 | why |
| :--- | :--- | :--- | :--- |
| `margin-top: 10%` (and every percentage margin, padding and inset) | `10%` | `78.3906px` | Blink resolves it against the containing block; jsdom leaves the text. Not asked at all. |
| `width: 40q`, `height: 40q` | `37.7953px` | `37.7812px` | Blink quantises a length to its 1/64px layout grid and jsdom does not. `cm`, `mm` and `q` left the vocabulary; `in`, `pt` and `pc` are exact. |
| `outline-offset: 3.5px` | `3.5px` | `3px` | the same grid, on a property that does not lay out |
| `letter-spacing: 0` | `0px` | `normal` | jsdom keeps the number, Blink snaps to the keyword |
| `list-style: none` | `none` | `outside none none` | the shorthand is serialised from different longhand sets |
| `background: red no-repeat` | `no-repeat rgb(255, 0, 0)` | `rgb(255, 0, 0) none no-repeat scroll 0% 0% / auto padding-box border-box` | jsdom stops at what was written, Blink writes every longhand |
| `border: medium none currentcolor` | `0px rgb(0, 0, 0)` | `0px none rgb(0, 0, 0)` | Blink writes the style, jsdom omits it |
| `outline: 1px solid red` | `1px solid rgb(255, 0, 0)` | `rgb(255, 0, 0) solid 1px` | the shorthand's order is not the same |
| `flex-flow: column` | `column` | `column nowrap` | Blink writes the initial `flex-wrap` |
| `all: inherit`, ask `margin-top` | `0px` | `8px` | jsdom does not inherit the UA margin |

The shorthand rows are the useful ones: the *question* is excluded and the
*longhands* beside it are graded, which is why `background-repeat` appears among
the causes below even though `background` never does.

## The eight causes

1. **A logical margin or a logical padding computes no physical partner** — 84
   answers in the original run; **closed in Phase 809**. `margin-block-start: 12pt`
   read `0px` where both references read `16px`, and the same for the other
   logical margin/padding longhands in the lane. CSS Logical Properties 1
   §2.2 makes them the same declaration written on another axis. Phase 809 maps
   each longhand to its physical side and back for horizontal, vertical and
   sideways writing modes; inline sides also follow `direction`. Both
   references choose one cascade winner for simultaneous logical and physical
   declarations, and the engine now does too. Phase 789's inset mapping remains
   a separate horizontal-tb path.
2. **Three shorthands expand to nothing** — 33 answers. `transition: opacity 1s`
   leaves `transition-property` and `transition-duration` unanswered (their
   initial values read back as the empty string), `place-items` leaves
   `align-items` and `justify-items` unanswered, and `background` leaves
   `background-repeat` unanswered. `src/css/StyleResolver.cpp` *does* expand
   `place-items` (line 4072) and `transition-property` (line 4906) for a
   stylesheet; the read-back path, `resolved()` in
   `src/js/DomStyleBindings.cpp`, decomposes only the shorthands in its own
   table. CSS Transitions 1 §2.4, CSS Box Alignment 3 §6, CSS Backgrounds 3 §2.3.
3. **`all` resets nothing** — 20 answers. `all: unset` leaves `margin-top` at the
   `5px` a rule gave it, `all: inherit` leaves `color` at the element's own, and
   `display` stays `flex` through all three keywords. CSS Cascade 5 §2: `all`
   sets every property it covers to the keyword's value, and it covers
   everything but `direction` and `unicode-bidi`.
4. **A zero length is read back `0`, not `0px`** — 17 answers. `perspective: 0`
   and a logical property declared `0` come back as the number the source wrote
   and both references write `0px`. CSSOM §6.2: a computed length is serialised
   with its unit, and a zero length has one.
5. **Two keywords are echoed as written** — 12 answers.
   `text-rendering: geometricPrecision` reads `geometricPrecision` where both
   references read `geometricprecision`, and `quotes: '«' '»'` reads back with
   single quotes where both write `"«" "»"`. CSSOM §6.2: a keyword is serialised
   as its canonical (lower-case) form, and a string with double quotes.
6. **`var()` is answered as the text that was written** — 11 answers.
   `margin-top: var(--x)` with `--x: 7px` reads `var(--x)`; with a fallback,
   `var(--nope, 3px)` reads the fallback expression. CSS Variables 1 §3: a
   `var()` is substituted before the value is computed, so no computed value
   ever contains one.
7. **`display`'s inline-`*` keywords read `block`** — 9 answers. `inline flex`
   reads `block`, `inline grid` reads `block`, `inline flow-root` reads `block`.
   CSS Display 3 §2: `display` is two keywords, and the outside one is what the
   value starts with.
8. **`text-decoration` expands too far** — 7 answers. `text-decoration: none`
   reads `none solid rgb(0, 0, 0)` where both references read `none`. CSS Text
   Decoration 3 §2: the shorthand sets the longhands, but its computed value is
   serialised from what it set.

## Why the first ledger was 193 lines

The lane records an answer only when the two references agree *and* the engine
differs, so the ledger is a debt of exactly the answers that are wrong, one line
per `(case, element, property)`. The first run had 193 such answers; Phase 809's longhand fix reduced the
ledger to 95, and the current ledger has 83 after the independent computed-
keyword fixes in Phase 818. The original logical longhand cause accounted for
84 answers across the lane's vocabulary.
The alternative — one line per cause — would hide which answers moved, and the
point of the ledger is that a fix which repairs some of a cause and breaks
another answer cannot pass.

It is also why the corpus is pinned to seed 1 and 200 cases: a different corpus
is a different set of questions, and every line would go stale at once. A line
whose answer starts agreeing fails the run until it is deleted, which is how a
fix to any remaining cause will announce itself.
