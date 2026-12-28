# Phase 848 — a computed `display` is the pair, and the pair has a name

CSS Display 3 §2 makes `display` two keywords: an *outside* one and an *inside*
one. `inline flex` is not a spelling of `inline-flex`; both are ways to write the
same pair, and §2.7 says a pair that has a legacy name is serialised as that one
name. Phase 806's differential grades this engine's computed values against
jsdom 31.0.0's cssstyle and Chromium 158.0.0 where the two agree, and nine of
its ledger's answers were this:

```
                          both references      this engine, before
display: inline flex        inline-flex          block
display: inline grid        inline-grid          block
display: inline flow-root   inline-block         block
```

## What was actually wrong — one layer lower than the row said

The row this phase closes was written from the answers, and its "still open"
said the trouble was the read-back: *"the read-back, which has a single keyword
to answer with and picks the outside one."* Measuring it first showed something
plainer. The declaration was **not stored at all**:

```
d.style.setProperty('display', 'inline flex')
d.style.getPropertyValue('display')      ->  ""      (both references: "inline flex")
getComputedStyle(d).display              ->  block
```

`css_keyword_value_is_valid`'s table for `display` held the single-keyword
names — `inline-flex`, `inline-grid`, `flow-root` — and no pair. A value that is
not in it is not a declaration, so the whole declaration was dropped and
`display` answered its initial value. `block` was not the outside keyword being
picked; it was the initial value, which is the answer you get when the page's
declaration has been thrown away.

So the fix had three parts, and the read-back was the smallest of them.

## What was changed

1. **The grammar** (`src/css/CssParser.cpp`): the fourteen pairs of §2 —
   `block`/`inline` × `flow`, `flow-root`, `flex`, `grid`, `table`, `ruby`, and
   `list-item` — are added to `display`'s keyword set, so the declaration is
   stored. The set holds `string_view`s: the first attempt built each pair in a
   local `std::string` and stored a view into it, so every entry dangled and the
   property took **nothing**, pairs and legacy names alike. The suite's last
   two assertions (a made-up inside keyword, and a three-keyword value, both
   refused) are there because that failure mode accepted nothing and looked,
   from the property, like a stricter grammar.
2. **The serialisation** (`display_serialisation`, `src/js/DomStyleBindings.cpp`):
   a computed `display` is mapped through the §2.7 table — `inline flex` →
   `inline-flex`, `block flow-root` → `flow-root`, `block flow` → `block`,
   `inline flow` → `inline` — with `block ruby` and `inline list-item` keeping
   two keywords, because they have no legacy name.
3. **The layout** (`src/css/StyleResolver.cpp`): the pair is mapped to the same
   `Display` enum the legacy name already reached, so `inline flex` is a flex
   box and not merely a string that reads correctly. `flow-root` and `block
   ruby` are block-level (`flow-root`'s formatting context is not modelled, and
   the box is what layout needs); `inline ruby`, `inline list-item` and `ruby`
   are inline-level, which is the half layout acts on.

## What was measured

Nineteen answers, engine against reference, **19 of 19 equal, 0 mismatches** —
the fourteen pairs, `contents`, `list-item`, `table`, `flex` and `inline-block`,
the last five being the values that already agreed and had to keep agreeing (the
row's own note named them).

```
                       disagreements of 2,646 graded answers
before                 83
after                  74
```

The lane reported **exactly the nine lines** this row names as stale, with no
regression anywhere: 0 answers moved that were not one of the three
declarations, and the eight remaining `display` disagreements are `all:`
declarations — **cause 3**, `all` resets nothing, which is #817's row and not
this one. That the split came out 9 and 8, not "some", is the control that says
the fix is this cause.

`tests/suites/848-display-reads-back-its-two-keyword-pair.cpp` holds what the
ledger cannot: all fourteen pairs, the legacy names unchanged, the five
agreeing values still agreeing, the two refusals, and that `inline flex`
reaches layout as a flex box rather than only reading like one.

## What is not here

The remaining `display` disagreements are `all:`'s (cause 3). Ruby does not
generate ruby boxes — it is inline-level or block-level, which is the outside
half, and the inside keyword is answered but not acted on. `flow-root` is a
block, so the formatting context §2.7 describes is not established; nothing in
this engine measures one.
