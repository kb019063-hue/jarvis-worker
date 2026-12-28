# A shorthand's longhands read as nothing, because the read path still said they could not be told

**Finding 910.** `transition: opacity 1s` read back its four transition longhands as
`""`, `place-items: center` read back `align-items` and `justify-items` as `""`, and
`background: #123456` read back `background-repeat` as `""`. In each case the
shorthand set those longhands, and the engine knew their values.

```cpp
// DomStyleBindings.cpp, declared_in, before
for (const auto& entry : block.entries) {
    if (!entry.value.empty() && covered_by(entry.name, name)) return Found::Unknown;
}
```

A covering shorthand made its longhands `Found::Unknown`, and an unknown answer is
`""`. The comment above `covered_by` gives the reason: a shorthand the engine does
not take apart says something about its longhands that cannot be told, so an
initial value would be wrong.

**Origin.** That rule is from `980da4af` (13 November 2026), and it was true then.
Phase 37 (`f5ed2391`, 16 November) gave the `style` object an expansion for
`transition` and `background` (`expand_inline_shorthand`), so those shorthands *could*
be taken apart by the time of this finding. The read path never consulted that
expansion, and `place-items` was in neither table. The rule was not updated when its
premise stopped being true.

**The fix** asks the same expansion the `style` object uses: a covering shorthand the
table can take apart answers for its longhand, and the longhands it leaves out take
their initial values, as CSS says. A `var()` is still unknown, which is right until
substitution exists.

**A second, smaller trap.** Writing a `background-color` into a `background` entry
overwrote the entry's text with the colour. That was harmless while the text was
never read, and it made the rest of the `background` value unreadable once the text
was. The text is now kept, and the one read that the overwrite was there for (the
colour) is answered by comparing the colours in canonical form.

The defect was found by the computed-style differential of Phase 806, which had
graded these answers as refused by both references. The differential's ledger
records what the engine still answers differently: 44 lines before this phase, 13
after, none added.

Task: `docs/tasks/806-three-shorthands-expand-to-nothing.md`. Phase:
`docs/phases/910-a-shorthand-read-back-answers-for-its-longhands.md`.
