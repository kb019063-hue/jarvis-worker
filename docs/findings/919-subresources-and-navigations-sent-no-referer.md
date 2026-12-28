# Finding 919 — subresources and navigations sent no referer

**Severity:** after Phase 896 the page's policy container was read, but only
`fetch()` and `XMLHttpRequest` used it. Every other load the page originates
sent no `Referer` at all — an `<img>`, a stylesheet, a font, a classic or
module script — and every navigation sent none, so the page a navigation
built answered `document.referrer` with `""` (the getter was hardcoded to
that string, whatever the navigation had carried). A page under
`Referrer-Policy: no-referrer` leaked nothing through `fetch()` since Phase
896 but still told other origins nothing of itself while loading them; the
worse half is the reverse: a page that wanted its URL sent — or the origin
alone — sent nothing, and `document.referrer`, the one API a page uses to
see where its reader came from, always answered empty. An anchor's
`referrerpolicy` attribute and its `noreferrer` keyword were unread, so a
link that asked to send its whole URL sent nothing and a link that asked to
send nothing had its wish never granted on a navigation.

**Found by:** the task row itself, which Phase 896 left open with the four
remaining pieces named (`referrerpolicy`, `noreferrer`, `document.referrer`,
subresource `Referer`); the suite's first run measured the wire directly, a
loopback server recording each request's `Referer`.

**What changed:** the element's `referrerpolicy` attribute is read wherever
that element originates a load — the seven canonical names of the Referrer
Policy's table, ASCII-trimmed and case-insensitive, an absent or unknown one
falling to the document's effective policy (the meta's legacy keywords are
not the attribute's) — and an anchor's or area's `noreferrer` is read as a
token of its `rel` list. Every page-originated subresource load sends a
`Referer` worked out from the document: image (with background images),
stylesheet (with fonts and `@import`s), classic and module script, each
under the document's policy and each overridable by its own element's
attribute. Every navigation sends one per redirect hop under the policy:
anchor click and keyboard activation (the anchor's `noreferrer`, else its
`referrerpolicy`, else the document's), reload (the page's referrer under
its policy), back and forward (each history entry keeps the referrer and
policy its navigation carried and the traversal re-sends them), a child
frame's `location` navigation, and a form submission (the submitting
document's URL and policy, captured before `location` moves). A typed
address sends none. `document.referrer` answers with what the page's own
navigation carried after the policy — the full URL same-origin, the origin
alone cross-origin under the default, `""` where the policy refused or no
referrer was behind the navigation.

**What this does not fix:**

- An `<area>` click is still not a navigation in this engine (the shell's
  link walk and its interactive ring are `<a>`-only), so an area's
  `noreferrer` has no navigation to act on yet.
- No browser-equivalence claim is made beyond the specification's
  structure.
