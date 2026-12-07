# A request carried no `Referer`, and a redirect could not get one

**Finding 878.** `fetch()` and `XMLHttpRequest` sent no `Referer` header, so a
page's request to another origin told that origin nothing about the page. The
loader had a field for a request's referrer (`RequestObject::referrer`), and
`fetch()` set it, but nothing read it, and the request carried no header.

## Why a header added once would have been wrong

The loader sends a request through a redirect loop, and each hop starts from the
caller's header list and copies it. A `Referer` added to that list at the start
would therefore follow the request to every later hop, including one at another
origin. The standard says the referrer is worked out again for each hop, from
the same document and the hop's own URL. The fix is to compute it inside the
loop, and to remove any `Referer` that a hop copied in.

## The oracle

The oracle is the Referrer Policy's table, not Node. Node's `fetch()` was
checked first, and it disagreed with the table on one case: a request with
`referrerPolicy: "no-referrer"` still carried the origin of the referrer. The
other policies it was asked about matched the table, but since Node is not
right on that case, this finding does not treat it as the reference. The 22-row
table and the wire tests in the suite are written from the standard.

## A script could forge the Referer

The landing session found that `new Request(url, {referrer: other})` kept any
referrer it was given, so a page could send `Referer: http://other/` from its
own origin. Fetch §5.4 step 20 replaces a referrer from another origin with
`client`. The constructor now does that (`src/net/Fetch.cpp`), and the suite
checks it.

## A page that asks for privacy now has its origin sent

Before this change nothing was sent. After it, the default policy sends the
origin for a cross-origin request even when the page's response says
`Referrer-Policy: no-referrer`, because the page's own policy is not read. This
is measured in the phase document. It is a regression in what a page that asked
for privacy gets, and the reason the page's policy is the next task.

## What is still open

The page's own policy is not read (its header, its `<meta name="referrer">`,
or an element's `referrerpolicy`). Every page uses the default. See the phase
document, which lists what is not in this change.
