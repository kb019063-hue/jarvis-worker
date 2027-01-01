# One place knows how to call gh

`ghjson.exec_gh` is now the only code in the fleet's tools that runs `gh`. **Seven** call sites across
six tools were doing it themselves — my survey in the pull-request body said five, and it was wrong
until a grep found the rest — and the drift had already produced one bug that #1670 believed it had
fixed.

## What the survey showed

| tool | error shape | timeout | parse |
| :--- | :--- | :--- | :--- |
| `check_pr.gh` | `sys.exit` with the command and stderr | **none** | `ghjson.loads` |
| `gate.gh` | returns `(code, stdout-or-stderr)` | 60 s | `ghjson.loads` |
| `record.gh` | `sys.exit` prefixed `record:` | 180 s | `ghjson.loads` |
| `vendor.gh` | raises `RuntimeError` | **none** | `ghjson.loads` |
| `run_report.gh_json` | prints, `sys.exit(2)`, or returns a `missing` default | **none** | **bare `json.loads`** |
| `ghjson.gh` | raises `RuntimeError` | 300 s | `loads` |
| `rule.ask` | returns `None` on anything | 40 s | **bare `json.loads`** |
| `ghpost.gh` | returns the process | **none** | — |

`run_report.py` is the one that contradicts #1670's premise. It reads check-runs and job lists —
payloads that carry run titles, annotations and step names, all text a person or a tool wrote — with
an unguarded `json.loads`. The repair existed and simply had not reached it, which is exactly the
failure mode #1747's finding describes, arriving a second time in the same module family.

Three of the six had **no timeout**, so a `gh` that hung in `landed N` left an agent waiting forever
with neither an answer nor an error, and in CI it parks a job until GitHub's own limit.

## What changed

- **`exec_gh(*arguments, timeout=DEFAULT_TIMEOUT)`** — the single `subprocess.run`. It returns the
  completed process; it does not exit and does not raise for a non-zero code, because those six
  contracts disagree on purpose. It raises only when `gh` cannot run or never answered, which are the
  two conditions no caller can meaningfully handle as data. `DEFAULT_TIMEOUT = 600`.
- **`read_pages(path, per_page=100, limit=None)`** — a page walk on top of `read()`. Used by
  `record.fetch_board` and `record.answered`, which were both hand-rolled.
- `MAX_PAGES = 200` — see below.
- Each tool keeps its own adapter over `exec_gh`. Nothing about their error behaviour changed, except
  that `run_report` gained the repair and a timeout.

## The restraint that mattered

The obvious next step was to delete `check_pr.all_pages` and call `read_pages` everywhere. I did not,
because those two functions disagree deliberately: `read_pages` **raises** when a page will not read,
and `all_pages` returns **nothing at all**, on the reasoning written in its docstring — half a thread
is worse than none, since `written_since` prints what stands after the agent's last word and a partial
list would be presented as a complete one. That contract is depended on by `merge N` and `landed N`.

So `all_pages` stays, and now carries a comment saying that the difference is the contract and not
an oversight, and what else would have to change if someone unified them. `record`'s two walks, which
have no such agreement with a caller, did move to `read_pages` — verified live, not just in tests.

## Two defects this phase found in its own code

**`read_pages` could loop forever.** A first draft of its test keyed the fake on the substring
`page=1`, which also appears inside `per_page=100`, so every page looked full: the suite built a list
without end and the kernel killed the process. My test was wrong, but the code under it was wrong too
— nothing in `read_pages` capped the walk, so an endpoint that ignored `page` would hang any caller
forever, which is the same fault as the missing timeout and the reason both are in this change rather
than one of them. Hence `MAX_PAGES = 200` and a case asserting that an always-full page **raises with
the count it reached** rather than returning a list nobody asked to be truncated.

**A timeout with no message is worse than none.** `TimeoutExpired` is translated into a `RuntimeError`
naming the seconds used, so the next person sees `did not answer within 7s` instead of a traceback
about `subprocess`.

## Verified

- `ghjson --self-test` **30/30** — nine new: a failed call returns the process rather than raising;
  a hung one raises naming its timeout; a missing `gh` raises instead of returning empty;
  `read_pages` walks to the short page; honours a limit; raises on an unreadable page; raises on a
  page that is not a list; and stops an endpoint that never ends.
- Every other suite passes **unchanged**, which is the actual test of "contracts preserved":
  `check_pr` 326/326, `gate` 18/18, `record` 16 cases, `annotate_failure` 19/19, `ghsanity` 12/12,
  `ghpost` 8/8, `check_ci_parts` 29/29.
- Live: `run_report.py --run 52909333462` reported a real run through the new transport;
  `record.fetch_board()` returned **2,500 comments, byte-identical** to the hand-rolled walk it
  replaced, run side by side in one script.
- `check_docs` 0, `check_srcs` 144 sources 0 problems, and `ghsanity` finds nothing hazardous added —
  which it did at first, in a fixture string, the same trap as #1747.

## Still open

- `check_pr.py` still calls `subprocess.run` directly for its local tools (`next_ids.py`), which is
  correct — that is not `gh` — but means the file has two exec styles by design, and a reader should
  not "helpfully" merge them.
- `gate.gh` keeps its 60 s on purpose. If a lander needs a different number, it belongs on that call,
  not on the shared default.
- Nothing outside this module enforced the shape until now; this phase does. `ghjson --self-test`
  walks every `tools/*/*.py` and fails, naming the file, if any of them runs `gh` through
  `subprocess` itself. Negative-controlled: a planted offender makes the case FAIL with its path, and
  the suite returns to 30/30 when it is removed. The drift cannot resume quietly, which was the whole
  objection to writing this up as prose.
