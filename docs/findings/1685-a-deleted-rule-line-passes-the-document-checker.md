# Finding 1685: a deleted rule line passes the document checker

Found by breaking my own edit. While writing Phase 1685 I inserted a block into
`AGENTS.md` and, in rewriting it, deleted a line of `main`'s text with it. Then I ran
the checker whose whole job is shared documents.

```
$ # one rule sentence removed from AGENTS.md:
$ #   "   can arrive while you work, and a moved head leaves its lot (#1555, 29 December)."
$ python3 tools/ci/check_docs.py --base origin/main
  ok    AGENTS.md: it has the rows and the lines of origin/main as this branch left it (725100b)
  ok    AGENTS.md: its rules are 39,455 / 42,000 bytes (2,545 left)
  ok    AGENTS.md: 81,213 / 84,000 bytes without them (81,446 in all); …
check_docs: 0 failure(s)
```

**0 failures, and the line it claims to have checked is gone.** The sentence deleted
is `main`'s newest one — the "read #N's comments again before every push" rule that
#1555 added on 29 December, the very rule about heads leaving their lot. So the
guarantee the check prints is about the *Open tasks* table's rows and a count of
lines, not about the rules' text surviving. Every agent that edits `AGENTS.md` runs
this checker and trusts the word "lines" in its output.

## Why it happens here rather than in code

`AGENTS.md`'s rules are wrapped prose, and a rule is one sentence across two or three
physical lines. `sed`-style edits — the way AGENTS.md tells agents to touch shared
files, and the only way that survives a lot of concurrent pull requests — anchor on a
line, not on a sentence. Anchor on `moment, as it is.` when the sentence continues on
the next line and you either split it or swallow the remainder. That is the same
mechanism as #1671's two breaks, found from the inside this time: my first draft cut
the sentence in two, and the fix-up deleted its tail.

## What would close it

A check that every non-blank line of `origin/main`'s `AGENTS.md` outside the
*Open tasks* table is present in the branch's copy, by exact match, failing with the
missing line quoted — the same thing `MANIFEST.txt` does for the vendored tests, which
is why that one has never needed arguing about. Roughly:

```
missing = [l for l in base_lines if l.strip() and l not in here_lines and not in_table(l)]
```

Wanted, and not done here: `tools/ci/check_docs.py` is named by several open pull
requests (#1678, #1675, #1656, #1640, #1635, #1634 mention it), so it should be
changed by whoever is next in it, or by this number as a follow-up once those have
landed. It wants a fixture in `check_docs.py`'s own self-test list too — a base with
one rule line removed, expecting a failure — and `make check-docs` runs those.

**Still open:** that check, and the question of whether `docs/rules/` needs the same
treatment (it is `AGENTS.md`'s long copy, and `check_docs.py` already reads the whole
directory: the same missing-line test applies to it for free).

## Not a finding about `gh pr edit`

That one is measured, written and landed as this pull request's rule; see
[phase 1685](../phases/1685-a-rule-that-a-finished-pull-request-must-be-read-back-not-assumed.md).
What is worth carrying across is the habit it teaches: `gh pr edit` looked like it
worked because nobody read the title back, and `check_docs.py` looks like it works
because nobody has deleted a line to see.
