# Finding 848 — the `display` that was never stored

Status: **closed by Phase 848**. Nine answers of the computed-style
differential returned `block` for `display: inline flex`, `inline grid` and
`inline flow-root`, where both references answer `inline-flex`, `inline-grid`
and `inline-block`. Cause 7 of finding 806's eight, and the second of them to
fall after cause 5 (Phase 818).

## The answer was not the bug; the missing declaration was

The row this phase closes was written from the answers alone, and its own
"still open" guessed that the read-back was at fault: the engine "has a single
keyword to answer with and picks the outside one". That is a reasonable reading
of `block` and it is wrong. `block` was not the outside keyword of a pair the
engine had understood and half-serialised; it was the **initial value**, which
is what `display` answers when the page's declaration was dropped.

```
d.style.setProperty('display', 'inline flex')
d.style.getPropertyValue('display')   ->  ""           (references: "inline flex")
o.style.getPropertyValue('display')   ->  "inline-block"   (references agree)
getComputedStyle(d).display           ->  block        (references: inline-flex)
```

`css_keyword_value_is_valid` is the door every `ValueKind::Keyword` declaration
must pass (`normalize_value()` in `src/js/DomStyleBindings.cpp`), and its set for
`display` held the legacy single-keyword names. CSS Display 3 §2 says `display`
is a pair — outside and inside — and that the legacy names are one spelling of
a pair, not the other way round. A grammar with the names and not the pairs
refuses the more explicit spelling of the same value.

## Why the ledger recorded it as a serialisation fault

Because a dropped declaration and a mis-serialised one present identically
through `getComputedStyle`: both give an answer the declaration did not ask for.
The difference is only visible one layer down, in `el.style.getPropertyValue`,
which shows the stored text — `""` here, where a real serialisation fault would
have shown `inline flex` stored and `block` computed. **A computed-style
differential can say an answer is wrong; it cannot say which of the three layers
in `parse → store → serialise` is responsible.** That is a limit of the lane
worth writing down, and it cost this row a wrong guess in its "still open".

## What it took

Three places, because the value had to survive all three:

- the keyword set gains the fourteen pairs of §2 (`src/css/CssParser.cpp`);
- `display_serialisation` maps a computed pair onto its §2.7 name, and leaves
  `block ruby` and `inline list-item` as two keywords, since no legacy name
  exists for them (`src/js/DomStyleBindings.cpp`);
- `StyleResolver` maps the pair onto the same `Display` enum the legacy name
  reaches, so the box is a flex box and not only a correctly-worded string
  (`src/css/StyleResolver.cpp`).

The first attempt stored `string_view`s pointing into a `std::string` built per
loop iteration, so every entry dangled and `display` refused **every** value,
pairs and legacy names alike — a worse state than before, and one that would
have passed a suite that only checked that pairs were refused before and
accepted after. The suite checks the legacy names too, and checks that two
nonsense values are still refused; that second half is what catches a grammar
that has stopped accepting anything.

## The measurement

Nineteen values against the reference, **19 of 19 equal**, and the lane from 83
disagreements to 74 — the nine lines stale, no regression. The eight `display`
lines that remain are `all:` declarations, which is cause 3 and another row's
work (#817).

## What is not fixed

Ruby generates no ruby boxes: the inside keyword is answered and either
`inline` or `block` is laid out, which is the outside half. `flow-root` is a
block, so the formatting context is not established — the engine models no
formatting-context boundary to establish. Both are answered by
`getComputedStyle` and neither by the renderer, which is the same shape of gap
finding 818 recorded for `text-rendering`.
