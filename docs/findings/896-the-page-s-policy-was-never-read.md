# Finding 896 — the page's policy was never read

**Severity:** a page that asks not to be leaked was leaked: Phase 878 sent a
`Referer` on every fetch and XHR under the default policy, because no page's
own policy was read — a page that sent `Referrer-Policy: no-referrer` had
its URL sent on its requests anyway. The landing session measured 12 of 31
requests under that header carrying the page's URL, which the page asked not
to be sent.

**Found by:** the task row itself, which Phase 878 wrote to keep the gap
open, with the leak measured on the branch the day the row was left; this
phase re-measured the same page before and after.

**What changed:** the document holds its policy twice — the
`Referrer-Policy` response header, read onto it at all four navigation
sites, and every `<meta name="referrer">` of the parse, read as inserted —
each through the Referrer Policy §6.6 parse (comma list, the last valid
directive wins, an unknown one ignored), the header outranking the meta
where both are present; a fetch or an XHR with no `referrerPolicy` of its
own works its `Referer` out from the document's policy instead of the
default, and a request's own `referrerPolicy` still wins.

**What this does not fix:**

- The element attribute `referrerpolicy` and the `noreferrer` link keyword
  are still unread.
- `document.referrer` still answers "".
- Subresource loads (scripts, stylesheets, images, modules) send no
  `Referer` at all, so they carry no policy either.
- A worker's `fetch()` has no document behind it; its requests keep the
  default policy.
