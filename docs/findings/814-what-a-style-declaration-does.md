# Finding 814 — what a style declaration does

Status: **open**. The lane is Phase 814's
(`docs/phases/814-a-style-declarations-api.md`): 200 generated pages, a script of
operations on `element.style`, 4,340 graded answers, 73 excluded because the two
references disagree, 69 answers this engine gives that both of them refuse. Four
causes, each a task row of its own; none of them is fixed here.

## The surprise is how much agrees

`element.style` is not a thin wrapper over the computed style: it is an ordered
map with a serialisation of its own, and the two references agree about
**4,267 of the 4,340 questions** — to the character. What they agree about, the
engine also gets right:

- `setProperty(name, value)` on 12 properties and 5 values each, read back
  through `getPropertyValue`, `cssText` and `length`, and through
  `getComputedStyle` after the write;
- `setProperty(name, value, 'important')`, `'IMPORTANT'`, `'nonsense'` and `''`:
  the priority is read back as `important` or as nothing, and a priority that is
  neither leaves the declaration on the element exactly as an important one does
  not;
- `removeProperty` returning the value it removed, and the map closing up after
  it;
- `cssText` written and read: the same declarations in the same order, `!important`
  kept, an unknown declaration inside it dropped with the rest of the list intact;
- `length`, `item(0)` and `item(length - 1)` after an insertion, an override and a
  removal;
- the camelCase accessors (`style.marginLeft`, `style.backgroundColor`,
  `style.zIndex`, `style.cssFloat`) writing what the dashed name reads;
- a shorthand written with `setProperty` landing as its longhands, in the order
  the references use, with `cssText` identical to theirs;
- the `style` attribute written as the same text `cssText` gives, for every
  operation that asked both;
- setting a property to `''` removing it, and a property nobody knows doing
  nothing — for a name with no vendor prefix;
- the two-way conversion: `setProperty` then `getComputedStyle` agrees with both
  references for every physical property the corpus writes.

That is why the lane is worth having: 69 answers out of 4,340 is a small, sharp
debt, and it is all in the *grammar* of what may be written rather than in the
map or its serialisation.

## The four causes

1. **A value the property's grammar does not take is stored** — 41 answers.
   `setProperty('width', 'content')` leaves `width: content;` where both
   references refuse it (jsdom's `getPropertyValue` is `''` and `length` is 0);
   `setProperty('flex', 'display')` leaves `flex: 1 1 display;`; and
   `setProperty('text-decoration-line', 'underline dotted red')` — a shorthand's
   whole value given to one of its longhands — is stored whole. Three faces of
   one rule: CSSOM §6.6.1 says a declaration whose value does not parse for its
   property is not added to the declaration block, and `normalize_value()`
   (`src/js/DomStyleBindings.cpp:1102`), which is where a value is checked against
   `property_rules()`, stores an identifier it does not recognise instead of
   refusing it. `content` is `flex-basis`'s keyword, not `width`'s; `display` is
   no `flex-basis` at all.
2. **A vendor-prefixed property is stored, and its value never checked** — 18
   answers. `setProperty('-moz-appearance', '7px')` and
   `setProperty('-webkit-box-shadow', '7px')` both leave a declaration behind
   (and the second serialises as `box-shadow: 7px;`), where both references
   refuse the property. `setProperty` guards with `is_css_property(name)`
   (`src/js/DomStyleBindings.cpp:5510`), whose list holds the `-moz-`/`-ms-`
   aliases because `el.style.MozAppearance` and its like are real accessors, so a
   prefixed name gets past the guard — and then the *value* is never checked
   against the property the alias stands for, which is why `7px` survives as
   `appearance`'s and as `box-shadow`'s.
3. **The `font` shorthand sets six longhands where both references set nineteen**
   — 7 answers. After `setProperty('font', 'italic 12px serif')`, `length` is 6
   here and 19 in both references. The longhand table at
   `src/js/DomStyleBindings.cpp:1404` holds `font-style`, `font-variant`,
   `font-weight`, `font-size`, `line-height` and `font-family`; CSS Fonts 4 §6
   makes `font` also set `font-stretch`, `font-size-adjust`, `font-kerning`,
   `font-optical-sizing`, `font-feature-settings`, `font-variation-settings`,
   `font-language-override` and the `font-variant-*` longhands, which the
   references write out and this engine does not.
4. **`text-decoration` sets three longhands where both references set four** — 3
   answers. The table at `src/js/DomStyleBindings.cpp:1406` holds `-line`,
   `-style` and `-color`; `text-decoration-thickness` (CSS Text Decoration 3 §2)
   is a property this engine knows — it is in the known-property list at line 94 —
   but it is not one the shorthand sets.

## What the two references disagree about

Seventy-three questions are excluded, and they are all shapes in which jsdom and
Blink are answering different questions rather than the same one differently:

| question | jsdom 31 | Chromium 158 |
| :--- | :--- | :--- |
| computed `width` of a `div` (36 answers) | `auto` | `784px` |
| computed `margin-top: auto` (5) | `auto` | `0px` |
| `length` after `text-align: justify` (11) and `item(0)` (4) | `2`, first `text-align-all` | `1`, first `text-align` |
| `length` after `background: red no-repeat` (6) | `11` | `9` |
| `cssText` of `color: red !important; margin-top: 7px` (9) | important first | source order |

The first two are jsdom leaving a keyword where Blink writes a used value; the
middle two are two different longhand sets; the last is jsdom moving an
`!important` declaration to the front of the serialisation and Blink keeping the
order it was written in. A lane that graded any of them would be recording one
implementation's opinion as the expectation, which is the thing a differential
exists not to do.

## The ledger is 69 lines, and four of them are the whole story

The ledger records an answer only where the two references agree and the engine
differs, so it is one line per `(case, element, question)` — 69, over 4,340. Each
of the four causes reaches several questions per case: `width: content` alone is
counted three times in an operation (the value, the serialisation and the count),
which is why 41 answers come from 15 operations.

The corpus is pinned to 200 cases at seed 1: a different corpus asks different
questions, and every line would go stale at once. A line whose answer starts
agreeing fails the run until it is deleted, which is how a fix to any of the four
will announce itself.
