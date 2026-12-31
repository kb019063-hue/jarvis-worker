# Finding 1722: The revert took the pages with it, and nothing said a word

`3cd387b45` reverted the merge of pull request #1691 and "restored the tree of
74a938c", because that merge had carried an unlanded tree into `main` and broken
the run. The revert was right about what it was fixing. What it also did was
delete every commit that had landed on top of the merge it undid — the three
canvas pages a first attempt at this row (pull request #1680) had added to
`tests/render/reftests.json`, its phase file, its finding, its task file, and
its clause in `ROADMAP.md` row 8.

Nothing failed. `make render-conformance` went from 101 pages to 95 and stayed
green, because a corpus with fewer pages is a corpus that matches fewer pages;
`check_docs.py` was happy, because the phase's links went away with the files
that held them. A whole phase can be reverted out of `main` and the scoreboards
will not twitch.

Two things worth carrying forward:

- **A revert that restores an older tree is not a small operation.** It removes
  everything that landed after that tree, not only the change it names. Whoever
  runs one owes the repository a list of what else it takes, and a re-land of
  what still stands.
- **Counts that only go up hide losses.** "N pages match" cannot tell 101/101
  from 95/95. A row's number belongs beside its total — this phase's finds
  itself in `ROADMAP.md` row 8 as *54 assertions over six pages … 101/101* —
  and the phase file exists so the six pages can be found again.

Phase [1722](../phases/1722-the-canvas-corpus-restored-and-extended.md)
restores the four things the revert took and adds the three pages this phase
was claimed for, all six under this phase's number, since a file this repository
adds where every pull request adds its own is called by its own number.
