# The computed `content` url was the text as written, so an escape was never decoded and an address never encoded

**Finding 1760.** Measured on Chromium 158.0.0 with `tools/watch/chrome.sh` and on this engine with
`build/litebird --run-script`, on the branch whose base is `4383fab`. The page, the probe and both outputs are
in `docs/probe-1760/` (`page.html`, `probe.js`, `chrome.out`, `engine.out`). The phase doc has the rule and
the fix.

**What was wrong.** A `url()` inside a computed `content` was the declaration's text with the function name
around it: `url("` + the argument + `")`. Three things a browser does were therefore absent:

- **An escape was not decoded.** `url(https://a.test/a\ b.png)` computed to itself, and
  `url("a\(b.png")` to itself, where Chromium writes `url("https://a.test/a%20b.png")` and
  `url("a(b.png")`.
- **An absolute address was not percent-encoded.** `url("https://a.test/é.png")` stayed `é`, where the
  browser writes `%C3%A9`; `url("https://a.test/a\"b.png")` stayed `\"`, where the browser writes `%22`.
- **A relative address that needs quotes did not get them.** `url(é.png)` stayed unquoted, where the browser
  writes `url("é.png")`.

That the engine answered three of these *correctly* before the phase was a coincidence of the fallback: a
value the serializer refused was not rewritten, and for `url("a b.png")`, `url("é.png")` and `url(#frag)`
the declaration's own text is what the browser computes.

**Where it came from.** `git log -S` on this shallow clone (`git fetch --deepen=400`) names
**`4f69394d6`**, 11 December 2026, "Resolve plain content URLs among computed strings" — Phase 1056. That
commit added the url branch and, with it, the choice to resolve only a plain address and refuse the rest:
`// Escaped/non-ASCII/whitespace-bearing URL syntax needs a CSS URL-token parser, not the document URL
parser.` The same commit's `function_end` refuses a backslash anywhere inside a function
(`// escaped identifiers are not this grammar`), so an escaped character did not merely go unresolved — it
stopped the value from being rewritten at all. Refusing was the conservative half of a phase whose subject
was plain URLs; this phase supplies the parser that comment asks for, for `url()` alone.

**What the finding does not say.** A relative address still resolves against nothing, so it cannot be
percent-encoded as a browser encodes it. The declaration door is not this phase either: since Phase 1752
`style.setProperty('content', 'url(a\ b.png)')` is dropped where Chromium keeps it, while the `style`
attribute keeps it here — the computed serializer is right on the text it is handed, which is what this
finding is about, and the door is `docs/tasks/1760-the-declaration-door-refuses-an-escaped-url-token.md`. No
other property's `url()` serialization is measured or changed by this phase.
