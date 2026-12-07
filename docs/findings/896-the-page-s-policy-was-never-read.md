# Finding 896 — the page's policy was never read

**Severity:** a page that asks not to be leaked was leaked: Phase 878 sent a
`Referer` on every fetch and XHR under the default policy, because no page's
own policy was read — a page that sent `Referrer-Policy: no-referrer` had
its URL sent on its requests anyway. The landing session measured 12 of 31
requests under that header carrying the page's URL, which the page asked not
to be sent.

**Found by:** the task row itself, which Phase 878 wrote to keep the gap
open, with the leak measured on the branch the day the row was left; this
phase re-measured the same page before and after. The landing watch's
matrix (7 December 2026: two origins, 24 pages, 168 requests against
Chromium 158) caught the first push answering the shell's navigations but
not the command-line page load the row's measure came through, the legacy
meta keywords, and the precedence.

**What changed:** the document holds its policy twice — the
`Referrer-Policy` response header, read onto it wherever a document is
built from a navigation response (`BrowserShell`'s four navigation sites
and the command-line one-run mode, the `--run-script` path the row's leak
was measured through), and every `<meta name="referrer">` of the parse,
read as inserted — each through the Referrer Policy §6.6 parse (comma list,
the last valid directive wins, an unknown one ignored), with the meta
outranking the header where both are present, in both orders, as Chromium
158 answers (the landing watch measured it; the row's "the header takes
precedence" was wrong there). The meta's list also takes HTML §4.2.5's
legacy keywords — `never` is `no-referrer`, `default` is
`no-referrer-when-downgrade`, `always` is `unsafe-url` — and a meta whose
list names no policy leaves an earlier meta's policy standing. A fetch or
an XHR with no `referrerPolicy` of its own works its `Referer` out from the
document's policy instead of the default, and a request's own
`referrerPolicy` still wins.

**What this does not fix:**

- The element attribute `referrerpolicy` and the `noreferrer` link keyword
  are still unread.
- `document.referrer` still answers "".
- Subresource loads (scripts, stylesheets, images, modules) send no
  `Referer` at all, so they carry no policy either.
- A worker's `fetch()` has no document behind it; its requests keep the
  default policy.
