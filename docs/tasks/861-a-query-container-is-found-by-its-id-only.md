# Layout and paint find a query container by its id or its `style` attribute only, and `getComputedStyle` reads a container query another way [-]

**Fixed in Phase 1275, finding 1275.** The row's table — a container named
by a class, a compound or a type selector, the range syntax, the `container`
shorthand, and a width in percent or `auto` — reads one browser's answer
now, painted and `getComputedStyle` alike. What was wrong: the first
reader's `fast_container_type`/`fast_width_px` (the #820 nest's fast path)
matched only a selector carrying the element's id, so a class or a type
found nothing and the painted colour stayed the default where the script
told of the rule's; and a width that is not a plain length was read by
neither reader. The second reader had gained the range syntax and the
shorthand before this phase.

The id quick answer is kept (the nest stays fast), the selectors are asked
of the element after it, and a percentage and `auto` resolve against the
containing block's own width up the tree in both readers (the box's own
decoration is not subtracted from `auto`; the row's cases have none). The
suite asks both readers the same thirteen pages and the two negatives
(`tests/suites/1275-a-query-container-is-found-however-its-rule-names-it.cpp`);
the trial over the row's script readings reads `mended 2, LOST 0` against
`main` `0af84ba`, Chromium 158 the oracle. The row is struck in
`AGENTS.md` (the table was 77,476 bytes, room for the strike).
