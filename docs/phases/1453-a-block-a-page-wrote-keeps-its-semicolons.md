# A block a page wrote keeps its semicolons

**Phase 1453** closes the custom-property block boundary of row 8: the doors a
page writes a declaration list through now read it at the nest level CSS Syntax
3 §5.4.2 defines, so `--x: { a: b; c: d }` is one declaration whose value is
the block, at every door, in the object model's cascade and in the one behind
layout, as both references read it.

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

The same cut ran a second time behind layout, and the first patch left it
there. `src/css/StyleResolver.cpp:8788` hands the attribute to
`CssParser::parse` wrapped as `* { … }`, and `CssParser::parse_declaration`
tracked `paren_depth` and `bracket_depth` and broke its value on a `{`. So
`style="--x: {a; b}; width: 25px"` computed no width where both references
compute `25px`, and `style="--x: {color: red; width: 30px}"` computed `30px`,
which neither does; the same pair read through a `<style>` rule answered the
same. That parser now counts a `block_depth` beside the other two and ends the
value at a `;` or a `}` only where all three are zero — the rule that the
declaration-list doors above already read, and the shape `declaration_end` in
that file has always had without being called. It is not a general repair of
`CssParser`: a `}` with nothing open still ends a value there, since in the
wrapper that brace closes a rule — and measured, the answers for such a list are
the references' anyway (`--x: a} b; color: red` computes `rgb(255, 0, 0)` with
`--x` empty, and `--x: a} b; margin-top: var(--x)` computes `0px`).

A third reading of the same text sat in the door that decides what a rule
*holds*. `split_nested_style_rules` marked an item nested as soon as it found a
`{` and resolved the prelude afterwards, so `#r { top: {a; b}; color: red }` —
whose prelude ends in a colon, which no selector does — was taken for a nested
rule and `color: red` went off into a rule of its own: the object model
answered an empty `cssText` where jsdom 31 and Chromium 158 both answer
`color: red;`. `#r { .9x { color: red }; width: 5px }` answered empty too, and
`#r { @nope { color: red }; color: blue }`, and
`#r { color: green; .9x { color: red }; width: 5px }` answered only
`color: green;`. The mark is now set once the item is known to be a rule: after
the at-rule's name is recognised, after `SelectorList::parse` succeeds, and with
the same reorder in `CssParser::parse_rule_body`, which reads the same sheet for
the cascade. Nothing painted changed, and that is the lesson in it — a run
pushed out of a rule keeps the rule's own selectors and matches anyway, so the
cascade had been right while the object model misreported what the rule held. A
prelude that *is* a selector still takes the following run out of the rule, and
`#r { a:hover { color: red }; width: 5px }` is the control that holds it.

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

`make test` runs 1,268 suites, all passing, and the cross-origin harness its
114 checks, with the layout door shut in `CssParser` — a parser every sheet in
the engine goes through, which is why the suite and the three other lanes are
run beside it: `make diff-values` 5,626 graded answers and 0 disagreements,
unchanged; `make diff-style-api` 4,340 graded and 73 excluded and 0
disagreements; `make diff-selectors` ok on its own shape checks. The count of
suites is main's, not this row's: the branch was merged with `origin/main`,
which brought Phases 1423, 1428, 1445 and 1446, after these lanes first ran.
One of those touched the same lines — Phase 1423 decided a block's order when its
parse ends, and gave `apply_declarations` a `partition_always` argument and a
plain `parse_declarations(text)` call where this branch had put
`parse_inline_declaration_list`. The merge keeps both: main's ordering and
argument, this branch's boundary scan. Everything above was then re-run on the
merged tree and reported here, including the layout lane against Chromium, whose
36 pages and 321 graded boxes still disagree with it on none.
The rule door was measured the same way, four bodies against both references
before and after, and the suite holds all four with the `a:hover` control
beside them.
`tests/suites/1453-a-block-a-page-wrote-keeps-its-semicolons.cpp`
holds the row: the written list (a block, a bracket block, a block inside a
block, a block holding a declaration, an empty block, a paren and a function as
controls, `!important` inside a block, three neighbours kept in order, and an
empty value); a non-custom property's block dropped with its neighbour intact;
the attribute and the cascade's read of it, including `color: red` written
after a block computing to `rgb(255, 0, 0)`; the unmatched `}` at both doors
with the answers that differ; the same list read through the attribute, a
`cssText` write and `setProperty`; and the layout cascade, read both from a
`style` attribute and from a `<style>` rule. Every expectation was measured on
jsdom 31 and Chromium 158 and the two agree on all of them.

The layout half was measured the same way, against the tree one commit back.
`style="--x: {a; b}; width: 25px"` computed `784px` there where jsdom 31 and
Chromium 158 both compute `25px` — the width was lost to the cut — and the same
list read from a `<style>` rule answered the same. `style="--x: {color: red;
width: 30px}"` computed `30px`, a width written inside a block: Chromium answers
the paragraph's own `784px` and jsdom `auto`, so that pair is not an expectation
the lane could grade; the suite holds it as the equality of two paragraphs, one
styled only by such a block and one not styled at all. What the row does not
close, and what the finding names: the `setProperty` value parser, a semicolon
inside a `var()` fallback, a comment inside a custom value
(`docs/tasks/1315-comment-token-boundaries.md`), and the nested rules a style
rule holds, which `cssRules` does not expose — `#e { a:hover { color: red };
width: 5px }` is two rules in both references and none here, which is row 10's
ledger rather than this row's.

Finding: `docs/findings/1453-a-block-a-page-wrote-was-cut-at-its-first-semicolon.md`.
Task: `docs/tasks/847-a-declaration-list-parsed-and-serialised.md`.
