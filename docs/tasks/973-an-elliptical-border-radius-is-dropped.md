# An elliptical `border-radius` is dropped, and a rule loses the declaration

**Done in Phase 996** ([phase](../phases/996-a-two-axis-border-radius-is-kept.md), [finding](../findings/996-two-radii-on-every-corner.md)): the shorthand is parsed into the two lists of corner radii, the corner's longhand holds its pair, the shorthand is serialised `h-list / v-list` with the repeated forms collapsed, and the computed value keeps both axes. `make diff-values` fell by exactly the row's 402 answers.

`border-radius: 50% / 25%` gives every corner two radii — the horizontal ones before
the slash, the vertical ones after it. Both references accept it and hand it back
unchanged through every door; this engine deletes the declaration:

| door | jsdom 31.0.0 and Chromium 158.0.0 | this engine |
| :--- | :--- | :--- |
| `style.setProperty('border-radius', '50% / 25%')` | `50% / 25%` | `''` |
| `style.cssText = 'border-radius: 50% / 25%'` | `border-radius: 50% / 25%;` | `''` |
| `setAttribute('style', 'border-radius: 50% / 25%')` | the attribute stays, the style reads `50% / 25%` | attribute stays, the style is `''` |
| `insertRule('x { border-radius: 50% / 25% }')` | `x { border-radius: 50% / 25%; }` | `x { }` — the declaration is deleted |
| `getComputedStyle(el).getPropertyValue('border-radius')` | `50% / 25%` | `0px` |
| `border-top-left-radius: 50% 25%` (the longhand alone) | `50% 25%` | `''` |

Measured by Phase 973 at **402 graded answers**: `make diff-values`,
`tests/computed/values-ledger.txt`, questions `radius-slash`, `radius-slash-four`,
`radius-longhand-two`, `radius-slash-csstext`, `radius-slash-attribute`,
`radius-slash-rule`, `radius-slash-computed`.

`ARCHITECTURE.md` lists this under **Known gaps** — "two-axis elliptical
`border-radius` (`50% / 25%`) remains deferred" — so this row is the deferral, now
counted. The single-axis forms (`50%`, `10px`, `1px 2px 3px 4px`) are correct, which
is why it has hidden: the common case works, and only the elliptical one loses the
declaration outright — including, importantly, inside a rule, where the *declaration
disappears from the stylesheet* rather than merely failing to read back.

**Why it matters.** A circular avatar or a pill button written the elliptical way
(`border-radius: 50% / 25%`) is not merely unsupported here — it is silently
discarded, so the element renders square and a script reading the computed style is
told `0px`, which is a *different* answer from "I do not support this".

**The fix** is to keep the two radius lists in the declaration, serialize them as
`h1 h2 h3 h4 / v1 v2 v3 v4` with the repeated forms collapsed (one value for all
four, two for the corners in pairs), and set the four `border-*-radius` longhands to
their two-value forms. Until it lands, the ledger keeps the 402 and the finding
records that this is the deferral `ARCHITECTURE.md` already names.
