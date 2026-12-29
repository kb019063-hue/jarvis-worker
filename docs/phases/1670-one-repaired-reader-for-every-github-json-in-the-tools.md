# One repaired reader for every GitHub JSON in the tools

`tools/ci/ghjson.py` parses GitHub's JSON and survives a body that makes the response
invalid. Four tools now read through it. It exists because one comment blinded the fleet
for 38 minutes on 29 December, and because the repair that was written that morning covered
one of the twelve places that needed it.

## What was wrong, and what #1637 had already done

A comment or commit message can hold a backslash immediately followed by the letter `u`,
with fewer than four hex digits after it. GitHub then serializes that object into JSON that
is not valid, and anything parsing it dies. Between 06:19 and 06:57 UTC on 29 December the
board (#1378) was in that state: `gh api` failed on an invalid hexadecimal escape,
`check_pr.py landed N` answered *"the board could not be read, three times over"* for every
agent waiting, and nothing could land. I bisected all 458 comments page by page to one
poisoned comment (`8176557480`) — which was itself a report of this failure, whose own body
carried the sequence — and repaired it in place with an invisible separator so it renders
unchanged. Reads came back inside a minute; #1598 landed at 11:06 under a watch that could
see again.

The same morning, `check_pr.py`'s `gh_json()` gained an `except json.JSONDecodeError` arm
that doubles the offending backslash and parses again (#1637, on the watch branch). That
repair is right. It was also **the only one**: eleven other parses in `check_pr.py`, three in
`gate.py`, four in `tools/watch/record.py` and one in `tools/reftests/vendor.py` were bare.
A board that one agent can poison from a comment box is a shared resource, and a repair
inside one caller is a rumour about a fix.

## What was built

| piece | what it does |
| :--- | :--- |
| `tools/ci/ghjson.py` | `loads(text)`, `lines(text)`, `gh(...)`, `gh_json(...)`, and `--self-test` over eleven payload shapes |
| `tools/ci/check_pr.py` | `gh_json` delegates to it; nine more GitHub reads go through it. Two reads of `tools/next_ids.py --json` stay plain, because that output is produced here, not by GitHub |
| `tools/ci/gate.py` | the board read, the per-PR read, and the webhook payload |
| `tools/watch/record.py` | the board and the pull-request list; `fetch_board` no longer uses `--paginate --jq` (see below) |
| `tools/reftests/vendor.py` | `gh(path)` |
| `.github/workflows/ci.yml` | `ghjson reads a response GitHub returns unparseable` in the `Documentation shape` job, beside the other self-tests |
| `docs/rules/working-together.md` | the rule, including the `--jq` trap |

`repair()` doubles a backslash that falsely opens an escape and nothing else:

```python
BAD_ESCAPE = re.compile(r"\\u(?![0-9a-fA-F]{4})")   # in the file: one backslash, then u
```

## The trap that decided the design: `--jq` parses inside gh

Half the fixes were useless before I measured this. `gh api --jq ...` and
`--template` filter the response **inside gh**, so an invalid body fails there and no
Python-side repair ever runs. `--paginate` is worse, because it must parse to concatenate the
pages. Measured on 29 December against a body carrying the sequence:

- `gh api --method POST ... --jq .id` → failed with the hexadecimal-escape error, although
  the comment had been created;
- `gh api <the same comment>` with **no** `--jq` → exit 0, bytes passed through, and
  Python's `json.loads` then failed with the production error at `column 1424`;
- `ghjson.loads` on that same output → parsed.

So `record.fetch_board()` — which read the board with `--paginate --jq ".[] | {at, ...}"` —
was exactly the call that could never be saved by a Python repair. It now pages by hand
(`?per_page=100&page=N`, no `--jq`) and maps in Python. Checked against the old
implementation on the live board: **2500 comments, byte-identical output**, so the change
buys immunity at no cost in behaviour.

## Two faults in the guard, both found by running it

The first commit of this branch was wrong twice, and neither wrongness would have shown up in
a test I had written myself.

**`repair()` could break valid JSON.** It doubled any backslash it found before a `u`. But a
payload holding an escaped backslash and then a literal `u00` is *already valid* — two
backslashes are one escaped backslash, and the `u` after them is ordinary text — and doubling
the last one of that even run makes the run odd, which **manufactures** the invalid escape
instead of mending it. That shape is not exotic: it is precisely what GitHub emits when it
escapes a source line into a patch body, so the guard would have corrupted the very reads the
fleet makes of a pull request's files. The fix sets every legal pair aside behind a sentinel
byte first, doubles only a backslash that stands alone, and restores the pairs. Two self-test
cases pin it: the legal even run parses and keeps its literal, and `repair()` returns three
valid documents byte-for-byte unchanged.

**The fixture poisoned this pull request.** The malformed sequence was written literally, so
that the test could feed it in. Committed, it entered the diff — and the diff is what
`GET repos/.../pulls/N/files` returns. So #1670 made its own files payload unparseable, and
`check_pr.py merge 1670` failed at column 33061 of that response with the exact error this
branch exists to survive. `python3 tools/ci/check_pr.py merge 1670` was the command that found
it; nothing in the test suite could have. The fixture now builds the sequence at runtime from
`chr(92)`, and every file in the commit was scanned for an odd run before a `u` — zero.

The second of these widened the finding, and is the reason the rule is written the way it is:
**the vector is not the comment box.** A commit message started the 29 December outage (#1601),
a comment body blinded the board itself, and a single line of committed source blinds the files
API — which is on the path of every claim check in the repository, because `check_pr.py` lists
a pull request's files before it says anything about whether it may merge. Any of the three can
be produced by accident, by text that nobody meant as an attack, and in two of the three cases
the author had no idea the shape was dangerous. Reading tolerantly is the only defence that
covers all three.

## Refusing loudly is half the job

`loads()` repairs one specific malformation and otherwise **raises**. It does not return
`None`, `[]` or a half-read object: an empty body, an HTML error page and a truncated
response all fail loudly. That property is the one that changes fleet behaviour for the
better. `check_pr.py:706`'s board read said `except ValueError: return found` — which its
docstring defends as graceful degradation for the claims listing, and there it is fine — but
the same file's *verdict* paths must not guess, and `landed N` already distinguishes "the
board could not be read" from "there were no notes". The self-test pins the distinction, with
a truncated body, an error page and whitespace all expected to raise.

`lines()` names the offending line number, because a dropped line off the board is a dropped
note addressed to somebody.

## Verified

- `python3 tools/ci/ghjson.py --self-test` → **11/11**, including: poisoned body parses; the
  backslash survives as a backslash; a *legal* four-hex-digit escape still decodes to its
  character; an escaped backslash before `u` is not rewritten; valid documents are returned
  unchanged by `repair()` (the property that makes it safe in front of every read).
- Every affected tool's own self-test passes on the changed files: `check_pr.py --self-test`
  **326/326**, `gate.py --self-test` **18/18**, `record.py --self-test` **16 cases 0
  failures**.
- Live: the board (2500 comments), a pull-request thread, and `check_pr.py`'s bare run all
  read correctly through the new path. `check_pr.py claim 1670` and `merge 1670` run green.
- `.github/workflows/ci.yml` parses as YAML with the new step; `check_docs.py` 0 failures.
- No engine change: `docs/metrics.json`, `Makefile`'s floors and every WPT figure are
  untouched.

## Still open

- The repair fixes reads. It does not stop a *write* from producing the malformation — an
  agent can still post the sequence, and the next poisoned comment will be GitHub's
  serializer's fault, not anybody's carelessness. A guard in `tools/ci/annotate_failure.py`,
  which puts tool output into job annotations from the same payloads, is the next place to
  look and I have not looked at it.
- `gh pr view --json` and `gh run view --json` also parse inside gh. The reads that matter are
  now raw; a fully gh-free reader (urllib with `gh auth token`) is the complete version of
  this and is a small step from `ghjson.gh()`.
- Fourteen tools in `tools/` still parse `gh` output their own way for endpoints that carry no
  free text (releases, contents, checks). They are safe today and unowned tomorrow.
