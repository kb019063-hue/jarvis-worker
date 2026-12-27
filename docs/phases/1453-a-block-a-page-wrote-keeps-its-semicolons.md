# A block a page wrote keeps its semicolons

**Phase 1453** closes the custom-property block boundary of row 8: the doors a
page writes a declaration list through now read it at the nest level CSS Syntax
3 §5.4.2 defines, so `--x: { a: b; c: d }` is one declaration whose value is
the block, at every door and in the cascade, as both references read it.

The change is in `src/js/DomStyleBindings.cpp`, where the list is parsed.
`parse_declarations` takes a fifth argument, `inline_list`, and the delimiter
scan counts on a `shield` that is `block_shield || inline_list`: a semicolon
ends the declaration only at zero nest, and `(`, `[` and `{` are one nest
together. The two doors that had been reading at the shallower level now pass
the flag — `apply_declarations`, which is the `style` attribute, a `cssText`
write on an element's or a rule's `CSSStyleDeclaration` and
`setInlineCSSStyleDeclaration`, and the cascade's own read of the attribute at
`src/js/DomStyleBindings.cpp:11232`. Both go through one new function,
`parse_inline_declaration_list`, so the second cannot drift from the first
again; in the first draft only the first was routed through it, and the
computed answers stayed short.

`inline_list` is not another spelling of `block_shield`, and the difference is
one branch. A `}` with nothing open ends a declaration in a sheet — it is the
rule's own closer, which is why `#r { --x: a} b; color: red }` serialises as
`--x: a;` — while in a written list it is the parse error §5.4.4 hands back to
the list, so the declaration is dropped and the scan resumes after the brace:
`--x: a} b; color: red` answers `color: red;` in both references and now here.
The branch is `inline_list && open.empty()`, and it clears the half-read
declaration, the url depth and both stray flags before going on.

The five lists the corpus had been holding back for this reason —
`--x: { a: b; c: d }`, `--x: {a; top: 7px}`, `--x: [a; b]`, `--x: {{a; b}}` and
`--x: a} b; color: red` — joined `CUSTOM_BOUNDARIES` in
`tools/computed/declarations.py`, which is now 18 custom-boundary lists, 131
lists in all and 655 answers over the whole vocabulary where Phase 1203 recorded 126. The comment that held them out says what
remains held out, and why: a comment inside a custom value (row 9), and the
`setProperty` value parser's refusals.

## Measurement

`make diff-declarations` on this tree: 200 cases, **5,982 graded answers, 143
excluded, 0 disagreements, 0 unanswered, 0 refusals**, ledger 0 lines, `ok`.
The expanded runs the lane asks for: `--count 400 --seed 3` grades 11,760 with
335 excluded and 0 disagreements; `--count 1000 --seed 2` grades 29,639 with 771
excluded and 0 disagreements. `make diff-declarations-mutation` perturbed all
200 cases, moved the engine's answer in 200 and reported every move; `make
diff-values` is unchanged at 5,626 graded answers and 0 disagreements.

The ledger's header line still records main's 200-case run at 5,937 graded and
188 excluded, measured before these five lists joined the corpus; adding to the
vocabulary shifts which answers the generator draws, so the two runs are not a
before-and-after. The clean one is the same corpus against both binaries:
`tools/computed/diff_declarations.py --binary <parent build>` on `625bc86c4`
grades the same 5,982 answers and finds **116 disagreements** — spread over the
`cssText`, `length`, `value` and `computed` questions of the cases that drew one
of the five lists — where this tree finds none. The debt ledger therefore holds
0 lines before and 0 after; what fell is the count of answers that owed a
report.

`make test` runs 1,246 suites, all passing, and the cross-origin harness its
114 checks. `tests/suites/1453-a-block-a-page-wrote-keeps-its-semicolons.cpp`
holds the row: the written list (a block, a bracket block, a block inside a
block, a block holding a declaration, an empty block, a paren and a function as
controls, `!important` inside a block, three neighbours kept in order, and an
empty value); a non-custom property's block dropped with its neighbour intact;
the attribute and the cascade's read of it, including `color: red` written
after a block computing to `rgb(255, 0, 0)`; the unmatched `}` at both doors
with the answers that differ; and the same list read through the attribute, a
`cssText` write and `setProperty`. Every expectation was measured on jsdom 31
and Chromium 158 and the two agree on all of them.

What is deliberately not here is the parser behind layout,
`src/css/StyleResolver.cpp:8788`, which wraps the attribute as `* { … }` and
hands it to `CssParser::parse`, whose value scan ends a value at a `{`. That
door applies `width: 30px` from `style="--x: {color: red; width: 30px}"`, which
neither reference does, and loses the `width: 25px` written after
`style="--x: {a; b}"`. Both answers measured the same on the parent commit: this
phase neither mends nor breaks them, and they are the next return's door. Also
open, and named in the finding: the `setProperty` value parser, and a comment
inside a custom value (`docs/tasks/1315-comment-token-boundaries.md`).

Finding: `docs/findings/1453-a-block-a-page-wrote-was-cut-at-its-first-semicolon.md`.
Task: `docs/tasks/847-a-declaration-list-parsed-and-serialised.md`.
