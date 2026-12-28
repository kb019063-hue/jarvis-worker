# Finding 1275: a query container is found by its id or its style attribute only, and getComputedStyle reads a container query another way

A query container named by a class, a compound or a type selector was found by neither reader's agreement — the first reader's fast path matched only a selector carrying the element's id (the #820 nest's speed), and a width in percent or `auto` was read by neither reader at all, so the painted page and the script's answer disagreed row by row.

The id quick answer is kept and the selectors are asked of the element after it (the matcher), and a percentage and `auto` resolve against the containing block's own width up the tree in both readers — the same rule stated at the two doors.

The row's nine pages read alike in painted and `getComputedStyle` and match Chromium 158, the two width negatives stay unapplied, and the trial reads `mended 2, LOST 0` (`tests/suites/1275-a-query-container-is-found-however-its-rule-names-it.cpp`).
