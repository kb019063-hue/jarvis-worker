# Finding 1714: the default role was a function of the tag alone

Phase 1641 computed an element's role from its tag name (and, for `input`,
its type). That is wrong for the elements whose HTML-AAM default role depends
on where they sit in the tree: a `<header>` inside an `<article>` is not a
banner, a bare `<li>` is not a list item, and an unnamed `<section>` is not a
region. Answering from the tag alone made every such element claim a landmark
or structural role it does not have.

`computed_role()` now walks the element's ancestors for the sectioning-root
test, checks the parent for the list test, and reads the name-bearing
attributes for the landmark test, so each of these elements answers with the
role it actually presents. The suite's 23 checks pass against independent
Chromium 158 answers, and the Phase 1641 suite still passes.

Scope note: the landmark test reads `aria-label`/`aria-labelledby` only. The
full accessible name (accname 1.2 — `<label>`, `alt`, `<caption>`, contents,
`title`) is step 4 of the accessibility-tree task and stays open, as do the
tree itself and handing it to `--gui`.
