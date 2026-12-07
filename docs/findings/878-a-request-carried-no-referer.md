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

## What is still open

The page's own policy is not read (its header, its `<meta name="referrer">`,
or an element's `referrerpolicy`). Every page uses the default. See the phase
document, which lists what is not in this change.
