# Phase 1625 — a window API that is handed a URL parses it before it decides anything

`ROADMAP.md` wave 7 row 37, "The rest of web-platform-tests is vendored and run family by
family". [Phase 1549](1549-the-windows-clock-is-a-performance-object.md) took the last two
`dom/events` words that were one clock; the bigger half of what `url/` still lists was two words
of one file, and they are one rule too: **`no-window-open` (196 rows, 225 subtests) and
`send-beacon-no-url-check` (196 rows, 225 subtests), 392 lines of `tests/wpt/url/failure.html`,
and now none of them** — `url/failure.html` reads 1,387 of 1,387.

## What was wrong

`url/failure.html` takes the 225 inputs the URL standard says do not parse and asks each of the
engine's URL-taking entry points to throw on all of them. Four did — `new URL()`, `url.href =`,
`XMLHttpRequest.open()`, `Location`'s href setter. Two did not, because neither looked at its
argument:

- `src/js/DomWindowBindings.cpp` had `I.method("open", 0, [](Realm&, Args) { return null(); })`,
  beside `alert`, `confirm` and `prompt` — a window that opens nothing, always;
- and `I.method("sendBeacon", 1, [](Realm&, Args) { return boolean(false); })` on the Navigator —
  a beacon that never queues anything, whatever it is given.

HTML §7.3 puts two different decisions in that method, in this order: **encoding-parse the URL
argument** against the incumbent settings object's API base URL, and if it is a failure **throw
a `SyntaxError` `DOMException`**; only then decide whether to create a browsing context, and if
the user agent will not, return `null`. The engine answered the second question to the first.
WebSockets §sendBeacon is the same shape with the other exception type — parse, or throw a
`TypeError`; then build the body from `data`, where a blob of no bytes is the one case that
legitimately answers `false`; then run the fetch with `POST`, `keepalive` and the
document's `connect-src`, and answer `true` because a request was queued.

`false` and `null` are the answers a page can only get by *being refused*. Returning them for a
malformed URL makes a caller's mistake look like the browser's policy, which for `sendBeacon` —
the API called from `visibilitychange` and `pagehide`, where nobody is watching a console — is
how analytics go missing quietly.

## What changed

Only `src/js/DomWindowBindings.cpp`, in three places:

- **`window.open()`** now resolves the argument against the document's **base URL** (not its
  address, and not through the navigation parser — see the finding for why that mattered) with
  the same `Url::parse` the URL constructor uses, throws `SyntaxError` on failure, and then
  returns `null` for everything else: the engine has no chrome for a top-level browsing context,
  which is the refusal the standard permits. The window it should return is the row left open.
- **`navigator.sendBeacon()`** parses the same way and throws a `TypeError` on failure, applies
  HTML's empty-body rule (`body_is_empty`: a `USVString` with no characters, a `Blob` of size 0,
  a buffer of no bytes, `URLSearchParams` that serialise to nothing — each answered `false`
  without an exception, which is what the standard says a request with nothing in it is), and
  otherwise queues the fetch: `POST`, `no-cors`, `keepalive`, the document as referrer under the
  document's own policy, the document's CSP in the context with `connect-src` as the directive to
  enforce.
- The promise of that fetch belongs to nobody — a beacon has no response a page can see — so it
  is taken here and marked handled, so a send that fails is not *also* an unhandled rejection.

## Measured

| check | result |
| :-- | :-- |
| `url/failure.html` | **1,387 of 1,387** subtests, 0 listed, 0 unlisted |
| `url/` | **8,027 of 8,032** in 31 files, **5** fail as listed, 0 unlisted — the family listed 548 before Phase 1539 and 455 after Phase 1598 |
| `make wpt` | **20,314 of 20,837** in 513 files, **523** listed in 517 rows, 0 unlisted; `WPT_FLOOR` 19,864 → 20,314 |
| the listing | 392 lines out, none added, none renamed: every line `url/failure.html` had is gone, and the file has none |
| `tests/suites/1625-…cpp` | 19 sentences; with `src/js/DomWindowBindings.cpp` back at `main` it stops at its `openBad` sentence, so it holds this phase |

The 450 subtests are the whole of both words and no other line moved, which for a corpus this
size is the sign that the change is the rule and not the measurement: `dom/events` still lists
254, `dom/abort` 1 since Phase 1688, `dom/nodes` 1, the CSS suites still list 255, and `domparsing` still lists 7 —
523 together, counted by `--filter` family by family rather than added up from prose. The figures
here are from the merged tree: this phase was sent back for conflicts with the six shared
number files, and `make wpt`, `--filter` per family and `make -j2 test` were all run again after
Phase 1598's IDNA bucket, Phase 1616's `dom/abort` family and Phase 1688's detached-frame timer had landed on it.

## What is left of `url/`, and of the rule

Five rows remain, all of them Phase 1598 having taken the 93 of `idna-uts46-not-implemented`
first: `variant-not-run` (2), and one each of `anchor-reflection-url-data`, `no-idlharness` and
`no-browsing-context`. What is left of *this* rule is the other half of `window.open()`, which
the listing has never had a word for because no test in the copy asks it:

- **The window `open()` returns.** A valid URL is answered `null`, which the standard allows a
  user agent to answer, but an engine that can host a page should eventually host a second one:
  that needs a top-level browsing context, its own document and its `close()`, and the named-target
  lookup (`_blank`, and a name reused) that comes with it. `no-browsing-context`, the single row
  this family keeps for a related absence, is where that starts.
- **`sendBeacon`'s budget.** HTML lets a user agent cap the bytes in flight and answer `false`
  past it; this phase sends what it is given and measures only whether the body is empty. A
  beacon that the page assumed was queued is then distinguishable from one that was dropped for
  size only by the number, which is why the budget belongs with a counter of in-flight beacons
  and not before it.
- **A `ReadableStream` body** is a permitted `sendBeacon` argument; the engine's fetch takes
  strings, buffers, blobs, `FormData` and `URLSearchParams`, so a stream falls through to
  whatever fetch makes of it.
