# A style declaration's API, written and read back by three implementations

**A style declaration's API** since Phase 814 ([phase](docs/phases/814-a-style-declarations-api.md), [finding](docs/findings/814-what-a-style-declaration-does.md)): Phase 806's differential asks what a *declaration in a page* computes to. This asks the other half of CSSOM — the `CSSStyleDeclaration` a script writes with: `setProperty` and its `priority` argument, `removeProperty`, `cssText` both ways, `length`, `item()`, `getPropertyPriority()`, the camelCase accessors, what an invalid value does to all of them, and whether any of it reaches `getComputedStyle`. One page, one script, three implementations, graded only where jsdom 31.0.0 and Chromium 158.0.0 agree.

A probe run before the pull request was opened, over nineteen questions of that API, found the two references agreeing on **every one** — down to the order `cssText` writes the longhands a shorthand expanded into (`margin-left: 2px; color: red !important; margin-top: 7px !important; margin-right: 2px; margin-bottom: 1px;`) and to `setProperty('margin-top', '7px', 'IMPORTANT')` reading back `important`. That agreement is what makes the lane possible: two independent implementations produce the same text, so the text is the expectation.

**Still open:** whatever the first run finds, each cause as a row of its own.

## Files

`tools/computed/style_api.py`, `tools/computed/grading.py`, `tests/computed/style-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

CSSOM §6.2 (`CSSStyleDeclaration`, `setProperty`, `removeProperty`, `cssText`, the ordered map), the HTML `style` attribute's serialisation, `docs/phases/814-a-style-declarations-api.md`

## Note

`make diff-style-api` is the lane against its ledger; `python3 tools/computed/style_api.py --count 60 --verbose` prints every excluded question and every recorded one with the operations that produced it. The corpus is pinned: a different seed is a different corpus and every ledger line would go stale at once.
