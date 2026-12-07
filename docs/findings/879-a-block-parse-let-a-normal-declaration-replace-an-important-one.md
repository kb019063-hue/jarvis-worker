# Finding 879 — parsing a block let a normal declaration replace an important one

Finding 879, from Phase 879.

## What was wrong

`style="color: red !important; color: blue"` read back as `color: blue;` in this
engine's `cssText` and `getPropertyValue`. jsdom 31 and Chromium 158 read it as
`color: red !important;`. CSS Cascade 4 §6.1 compares importance before order, so
within one block the important declaration wins however early it is.

The cascade already did this. The computed colour of the element was red. What
was wrong was the stored block that the script reads back, so a `cssText` write,
a `style` attribute and a sheet rule's own `style.cssText` all showed the normal
value, and a `cssText` write also computed blue.

## Where it came from

The storage routine in `src/js/DomStyleBindings.cpp`, `Block::store`, overwrote
an existing entry's `important` flag with the new declaration's flag. The
parser, `apply_declarations`, sent every declaration in a block through it in
order. Both were written in `5b2657c5` (2026-11-13), the first commit of the
CSSStyleDeclaration bindings, and were not changed by any later commit that
touched the same lines. Found with `git log -S` on the two lines.

## Why it survived

- **The cascade was right.** Every test that read the computed value passed,
  so the defect was visible only to a test that read the declared value.
- **The differential was the first to read the declared value of a block with
  two declarations of one property.** Its disagreements were recorded as a
  debt in `tests/computed/declaration-ledger.txt` and nothing asked why the two
  references agreed on a value this engine did not store.

## The fix

`set_while_parsing` (`src/js/DomStyleBindings.cpp`) is used only where a block is
parsed. It remembers the important entries before a normal declaration and puts
any of them the declaration displaced back where they were. `setProperty` still
replaces, as CSSOM says, so `el.style.setProperty('color', 'blue')` after an
important red is `color: blue;`.

## Lesson

A block is one object with one winner per property. Storing it as "the last
declaration for each name" is right for a script's own writes and wrong for a
parse. The two paths need to be told apart, and a check of the declared value
(not only the computed one) finds the difference.
