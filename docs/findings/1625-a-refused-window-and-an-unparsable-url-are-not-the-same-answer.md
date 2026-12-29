# Finding 1625: a refused window and an unparsable URL are not the same answer

`url/failure.html` takes the 225 inputs that the URL standard says do not parse and asks the
same question of everything in the engine that can be handed a URL: does `new URL()` throw,
does `url.href =` throw, does `XMLHttpRequest.open()` throw, does
`frame.contentWindow.location =` throw, does `navigator.sendBeacon()` throw, does
`window.open()` throw. The first four answered yes. The last two answered *something else*:
`sendBeacon()` returned `false` and `open()` returned `null`, for every string, valid or not.
That is 392 lines of the listing and 450 subtests, under two words that read as two absent
features — `send-beacon-no-url-check` and `no-window-open`.

They were not absent features. They were one order-of-operations mistake, and it is a mistake
that only a conformance suite thinks to make, because the two answers look alike from the
outside:

- HTML §7.3 lets a user agent refuse to open a window. `window.open()` returns `null`, and a
  page must cope: popups are blocked, the browser has run out of tabs, the embedding is
  disapproved. **An engine with no chrome to open a window in is entitled to that answer**, and
  this one is: it has iframes and their nested browsing contexts, and nothing top-level to put a
  new document into.
- HTML §7.3 *also* says that before any of that, `open()` encoding-parses its argument, and a
  failure is **thrown** — a `DOMException` whose name is `SyntaxError`. A parse failure is not a
  refusal; it is the caller having written something that is not a URL, and no policy about
  popups has been consulted yet.

Returning `null` for both collapses the two into one, and the collapse is invisible to the
engine's own tests because the engine had no test for a URL argument of `open()` at all. It is
visible to the suite because the suite asks for the exception and gets, instead, the `TypeError`
of `.close()` on `null`.

The other half is that `sendBeacon()` is a *fetch*, and every fetch in the engine goes through a
URL parse: the method had been written as the smallest possible honest-seeming answer — "we do
not send anything, so return false" — which is a lie with a boolean shape. `false` is reserved
by the standard for a request the user agent did not queue: an empty body, a page over budget.
Answering `false` to a bad URL means the page never learns it mistyped the endpoint, and
`sendBeacon` is precisely the API that is called during `visibilitychange` and `pagehide`, when
nothing is watching and a typo is invisible until the analytics are missing.

## The parse that had to be used is not the parse at hand

Fixing the ordering needs a URL parse, and this file has two. The one a navigation uses —
`parse_url(realm, document, reference, out)` — *resolves a relative path even where the URL
standard fails*, because a navigation from a file page must be able to name a sibling file.
Handed the first, `new URL('file://example:1/')` threw (as it must) while
`window.open('file://example:1/')` did not: the two disagreed about the same string, in the same
build, three screens apart in the code. So both methods now parse against the *document's base
URL* with the same entry point the URL constructor uses, and the suite holds that agreement
rather than the outcome: for every input, `new URL()`, `open()` and `sendBeacon()` either all
three throw or all three do not.

That is the general lesson. When an interface is added as a stub that declines, the decline
swallows the error paths that the real algorithm would have had to reach before it could decline
anything. A stub should parse first and refuse second; if it cannot say which of the two it is
doing, it cannot be tested for either.
