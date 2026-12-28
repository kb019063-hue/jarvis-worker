# A declared `content` kept text that is not `content`, and wrote its alternative text without the spaces

**Finding 1274.** Measured on Chromium 158 with `tools/watch/chrome.sh` and on this engine with
`build/litebird --run-script`, on `0af84ba` (the base of this branch). The probe and its outputs are in
`docs/probe-1274/` (`page.html` and `probe.js`; the Chromium output is `chrome.out`). The phase doc has the
rule and the fix.

**What was wrong.** For a declared `content`, two things the browser does were not done:
- The alternative text of a value is written with a space either side of its slash: `\"a\"/\"alt\"` reads back
  `\"a\" / \"alt\"` in Chromium 158; here it read back `\"a\"/\"alt\"`, in the style attribute, through the setter,
  in a rule's `cssText` and computed.
- A declaration that is not a `content` value is dropped. `\"a\" b` and a bare `a` are invalid, and Chromium
  leaves the declaration out of the style attribute, the setter and the rule (its `style.content` is empty and
  its computed value is `normal`, or the value before it stays). Here both were kept, and computed as
  `\"a\" b` and `a`.

**Where it came from.** `git log -S`, on `main` at `0af84ba`:
- The keeping is from **5b2657c51** (13 November 2026, \"DOM bindings: CSSStyleDeclaration (the style attribute
  as a list, value checks, shorthands, the computed style)\"): `content` was a known property with no grammar
  entry, and a value of such a property was kept as written. The first `content` string-serialiser,
  **b9ec7c594** (task 847), took only the string lists.
- The string-only serialiser **60c2786b3** (\"Serialize string-only content values\") is the only
  `content`-specific branch of `normalize_value`. It refuses a `/` and a bare word, which left both to the
  branch that keeps the text.

So the defect is not one commit's: a value of `content` that the string serialiser refuses falls through to a
branch that never checked it.

**What the finding does not say.** Relative URLs, escaped and non-ASCII URLs, counter arguments, alternative
text of an `attr()`, and uppercase SVG names are not measured here again; they are as the task file records
them, and open. The rule for a `content` that a `var()` carries is unchanged: it is kept as written, as
before.
