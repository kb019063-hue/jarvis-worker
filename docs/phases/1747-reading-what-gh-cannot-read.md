# Reading what gh cannot read

`tools/ci/ghjson.py` can now fetch an API object directly, with the token `gh` already holds, and
`ghjson.read(path)` uses `gh` when it can deliver the bytes and the raw route when it cannot.
`check_pr.py`'s two thread reads and `record.py`'s board reads go through it.

## The gap #1670 described and did not close

`ghjson.loads()` mends text: a backslash that falsely opens an escape is doubled, and the parse
succeeds. That fix assumes the bytes reach it. They do not always. `gh` parses the response before
printing anything — for `--jq` and `--template` obviously, but also for a plain `gh api` whose
response body is invalid JSON — so when a **stored** comment or commit message holds the shape, the
failure happens a layer above the client-side repair, and every caller sees an exception about a
parse that never ran or, worse, an empty answer.

`ghjson`'s own docstring says this, in the section I wrote for #1670: "`gh api --jq ...` parse the
response **inside gh**, before anything of ours sees it." Then it told callers to drop `--jq` and
parse the body themselves — which fixes the case where *we* ask gh to filter, and leaves the real
outage untouched: on 29 December the board became unreadable to a plain, unfiltered `gh api`. That
week I found the poisoned comment with `urllib.request` and `gh auth token`, in a shell, by hand,
because nothing in the repository could do it.

## What was added

| piece | what it does |
| :--- | :--- |
| `ghjson.raw(path, method, payload)` | one request to `https://api.github.com/…`, parsed by `loads` so the repair applies to unparsed bytes |
| `ghjson.read(path)` | `gh` first, raw route if that yields nothing usable; prints which route answered |
| `ghjson.expand(path)` / `slug_from_url(url)` | fills `{owner}`/`{repo}` the way `gh api` does, from the clone's origin |
| `ghjson.py fetch PATH` | the one-off verb for an agent staring at a thread nothing can read |
| `check_pr.py` | the board tail that `landed N` walks, and the per-pull-request thread, use `read()` |
| `record.py` | the board page uses `read()`; `answered()` is paged by hand instead of `--paginate --jq` |

Stdlib only: `urllib.request`. No dependency added, nothing installed in CI, no token stored or
printed.

## Why `gh` still goes first

The raw route is not strictly better. `gh` owns the authentication edge cases, the retries, and the
way the fleet's other calls are written; replacing it everywhere would be a wider change than the
fault requires, and it would trade a tested path for a hand-rolled one to fix a case that occurs
when an object is already corrupt. So `read()` prefers `gh` and falls back, and says out loud that it
fell back — a silent fallback is how a fleet ends up trusting a read it cannot explain, which is the
same objection #1717 made about a silent mend.

Both routes raise. A refused request, an unparsable body and a missing token each fail with the
reason, because the whole rule of this module is that "nothing happened" and "I could not look" must
not arrive as the same answer.

## A leftover the reading turned up

`record.answered()` was still calling `gh api --paginate … --jq '.[] | {at, .created_at, body}'` on
comment bodies — precisely the shape #1670's docstring warns about, and the pattern #1717 removed
from the board read. So a corrupt comment on a pull request thread would have failed inside gh and
been reported as no answer. It is paged by hand now, like `fetch_board`. That was found by reading
the call sites rather than by any test: no case existed, because the fault only shows with a live
corrupt object.

## Tested

`ghjson --self-test` is **20/20**, six of them new, on fakes for both layers so nothing is fetched
and no token is used: a clean `gh` answer never reaches the raw route; an object `gh` cannot deliver
is fetched raw; an empty `gh` answer falls back rather than reading as empty data; the raw route
parses the malformed body and keeps the visible text; a refused fetch raises; a missing token raises
rather than sending an unauthenticated request. Plus `slug_from_url` on both remote shapes
(`git@host:o/r.git` and `https://host/o/r`) and a garbage remote raising.

Two real defects surfaced while writing those cases, both mine: `raw()` assumed `HTTPError.read()`
returns bytes, which is only true when there is a body; and `read()`/`raw()` did not expand
`{owner}`/`{repo}`, so a raw request would have sent the braces literally and failed with a 404 that
looks like a missing object. The second is why the expansion is a function with its own cases rather
than an inline split.

Full battery: `ghjson` 20/20, `ghpost` 8/8, `ghsanity` 12/12, `check_pr` 326/326, `check_ci_parts`
29/29, `gate` 18/18, `annotate_failure` 19/19, `record` 16 cases 0 failures, `check_docs` 0,
`check_srcs` 144 sources 0 problems.

## What was proven live, and what was not

A reader for a state nobody has exercised is an assertion, so this was run against GitHub on this
pull request's own thread — never the board — with post, test, delete and a readable-again check in
one script that cleans up whether the test passes or fails.

Proven live, three times over, with the thread verified readable and the probe gone after each: the
raw route authenticates with the token `gh` holds, fetches a real thread, parses the body through
`loads()`, and deletes an object — which is also how the 204-with-no-body defect was found, since a
delete succeeds by returning nothing.

**Not proven live: `gh` refusing the body.** Three probes were posted, carrying one, two and seven
backslashes before `u` followed by non-hex digits — the last being the length that appeared in the
comment that broke the board on 29 December. All three were stored, and `gh api` served the thread
back without error every time. So the fallback path could not be demonstrated against a live corrupt
object, and this document does not claim it was.

What that leaves is honest rather than tidy. The outage was real and observed — `gh api` on
`issues/1378/comments?page=454` and on a single comment both failed with an invalid hexadecimal
escape, twice, and the object was repaired through the raw route that day — but the emission is not
reproducible on demand from a comment body authored now. Either GitHub's serializer changed in those
two days, or the trigger was not the comment at all: the first failure that morning came from a
**commit message** (`#1601`'s head, read through `commits/…`, which is what the poisoned comment was
itself reporting), and that route goes through the files and commit payloads rather than a thread.
Testing it would mean putting the shape into a commit on this branch, which is the fault that
disables `check_pr.py merge` for the pull request that carries it — a poor way to prove a reader.

So the fallback is covered by the fake-transport cases, which assert the behaviour that matters —
that when `gh` yields nothing usable the raw route answers, and that neither route ever reads as
empty — and the live work establishes everything about the route except the trigger. The
discrepancy is recorded here because the alternative, quietly describing a demonstration that did not
happen, is the failure this branch keeps tripping over.

## Still open

- `check_pr.py` still has its own `gh()`; routing it entirely through `ghjson.gh` would be cleaner
  than two wrappers, and the remaining reads that carry no free text do not need the fallback. Not
  done here to keep the change to the fault.
- Pagination in `read()` is the caller's business, as it already was: `record` and `check_pr` page by
  hand. A `read_pages(path)` helper would be a small addition if a third caller needs it.
- A poisoned object can still be *written* by hand with raw `gh api`; #1717 covers the verbs agents
  are told to use, not the ones they invent.
