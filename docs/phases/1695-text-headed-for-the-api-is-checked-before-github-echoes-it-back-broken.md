# Text headed for the API is checked before GitHub echoes it back broken

#1670 taught the fleet's tools to **read** a response GitHub returns unparseable. This is the
other half: stop producing it. `tools/ci/ghsanity.py` scans text on its way out, mends the one
shape that breaks a read, and CI runs it on the lines a pull request adds.

## The shape, and the four ways it leaves this repository

A backslash immediately followed by the letter `u`, where what follows is not four hex digits,
has twice made GitHub hand back JSON that no client could parse. It reaches GitHub from:

1. a pull request **body** (`gh api -X PATCH … -F body=@FILE`);
2. a **comment** on the board or a pull request;
3. a **commit message** — this is what started the 06:19–06:57 outage on 29 December (#1601);
4. a **committed source line**, because the pull-request files API returns patch text.

The fourth is the one nobody had thought of, and #1670 found it the hard way: a test fixture that
held the sequence literally went into the diff, and `check_pr.py merge 1670` then failed inside
that response — the check that reports whether a pull request may merge, disabled by the pull
request it was asked about. Both times the text was written by someone describing or testing the
problem itself.

## What was added

| piece | what it does |
| :--- | :--- |
| `tools/ci/ghsanity.py` | `scan(text)`, `mend(text)`, `--check FILE…`, `--check-stdin`, `--check-diff REF`, `--mend FILE`, `--self-test` (11 cases) |
| `tools/ci/annotate_failure.py` | `escape_data()` mends before building the `::error` payload, so a failing step's log cannot carry the shape into an annotation — the channel whose docstring promise is that it can always be read |
| `tools/ci/check_pr.py` | the advice line that tells an agent how to mend a claim now names the pre-flight check; two pinned self-test expectations updated with it |
| `.github/workflows/ci.yml` | `--check-diff FETCH_HEAD` on pull requests, and the self-test, in `Documentation shape` |
| `docs/rules/working-together.md` | the rule, including the retraction below |

`mend()` inserts a zero-width space after the backslash. Rendered output is identical; the
bytes differ by one invisible character. That is acceptable for outbound text and for a repair
through the API — it is what cleared both poisoned objects on 29 December — and it is why the
tool offers `--mend FILE` for a document you are already editing rather than spraying the
repository.

## The model I published and then disproved

`docs/findings/1670-…md` states that only an **odd** run of backslashes before `u` is hazardous,
because `\\` is a legal escaped backslash and the `u` after it is then ordinary text. As a
statement about JSON documents that is correct, and I verified it: a document with an even run
parses, one with a lone backslash does not.

As a prediction of what GitHub **sends back**, it is wrong, and I disproved it within the hour.
The board note I posted at 16:15 carried an even run — two backslashes, which my own scan had
just graded safe — and `gh api` failed on page 6 of the board with the same hexadecimal-escape
error. Three observations, three outcomes:

| text sent | run | result |
| :--- | :--- | :--- |
| fixture line in a committed file | 7 backslashes | broke this PR's files payload |
| board note | 2 backslashes | broke the board read for minutes |
| a pull-request body | 1 backslash, then four non-hex letters | came through readable |

The deciding layer is GitHub's serializer, which is not observable from outside. So `ghsanity`
does not predict: **any** backslash before `u` whose tail is not four hex digits is reported. The
parity insight still earns its place — on the **reader** side, where `ghjson.repair()` must not
corrupt a legal even run, and its self-test pins exactly that — but it must never decide what is
safe to send. `docs/findings/1695-…md` is the correction, written because leaving a wrong rule in
print is worse than admitting it in a pull request.

## Why added lines and not the whole tree

Measured before designing: **41 tracked files already contain the sequence** — `ARCHITECTURE.md`
(7 sites), `ROADMAP.md` (3), and a dozen documents about JavaScript and Unicode-17 identifiers,
which is precisely what you would expect in an engine whose job is to implement them. A
repo-wide hard failure would be unclosedable noise and would punish people for writing prose
about the subject. `--check-diff` polices what a change introduces, which is also exactly what
enters a patch body; the existing files are named in the rule with `--mend FILE` offered.

## Verified

- `ghsanity --self-test` **11/11**: clean prose; the 7-backslash fixture; the 2-backslash board
  note; a genuine four-hex escape left alone; one backslash before non-hex flagged (the case that
  survived, flagged anyway, because survival is not safety); and `mend()` clearing every sample
  while rendering identically.
- `check_pr.py --self-test` **326/326** after the two pinned expectations were updated with the
  new sentence — the suite caught the first two attempts, one of which concatenated without a
  space and one of which dropped a period, and reported the exact divergence.
- `ghjson --self-test` 12/12, `annotate_failure --self-test` 19/19, `gate.py` 18/18,
  `record.py` 16 cases 0 failures.
- Live proof of the annotation route: a log carrying 7 backslashes before `u` produced an
  `::error` payload with **0** hazardous sites, and the same log scans as 1 site — so the mend is
  doing the work, not the fixture being empty.
- **The check found the shape inside `tools/ci/ghjson.py` itself** — the regex literal and the
  replacement template that implement the reader's repair. Those are code, so they cannot be
  reworded or separated by an invisible character without breaking the pattern; they are now built
  from `BACKSLASH = chr(92)` instead, which is the same regular expression and leaves the file
  clean. The reader that fixes the shape was, until this check ran, a file that would have echoed
  the shape back through the files API in any pull request that edited it.
- `--check-diff` against this branch's base: clean. `check_docs.py`: 0 failures. The workflow
  parses as YAML with both new steps. No metric, floor or WPT figure moves.

## Still open

- **A hand-typed `gh api` still bypasses everything.** This makes the failure cheap to avoid and
  impossible to miss in CI; it does not make it impossible to commit. A wrapper the fleet calls
  instead of raw `gh api` for writes is the next step and would be a small one.
- The 41 existing documents are untouched on purpose. Someone editing one should mend it; the
  rule says so, and nothing enforces it.
- The reader and the writer are now two files with one shared rule. `annotate_failure.py` imports
  `ghsanity` so they cannot drift; `ghjson` and `ghsanity` still each describe the shape in their
  own words, which is a documented risk rather than a solved one.
