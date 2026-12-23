# `!important` loses to a later normal declaration in one block

**Done in Phase 879** ([phase](docs/phases/879-important-is-not-replaced-by-a-later-normal-declaration.md),
[finding](docs/findings/879-a-block-parse-let-a-normal-declaration-replace-an-important-one.md)): a later normal
declaration no longer replaces an `!important` one of the same property in a block that is parsed (a `style`
attribute, a `cssText` write, a sheet rule's own block). `setProperty` still replaces, as CSSOM says.

It was: `style="color: red !important; color: blue"` read back as `color: blue;` here, against
`color: red !important;` in jsdom 31 and in Chromium 158 (Phase 847's differential, 26 answers). The cascade
was right all along (the computed colour was red); the block that the read-back reports was not.

## Files

`src/js/DomStyleBindings.cpp` (`set_while_parsing`, `apply_declarations`, the rule block's load)

## Described in

CSS Cascade 4 §6.1 (importance), §6.4 (the cascade sort order),
`docs/findings/847-what-a-declaration-list-parses-to.md` (cause 6)

## Note

Phase 806's differential found the computed style of `all: initial` ignoring the cascade in
another way; this one is a single block's ordering, which is the smaller and more fundamental case.
