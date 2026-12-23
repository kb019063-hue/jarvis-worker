# A style declaration's API, written and read back by three implementations

**A style declaration's API** since Phase 814 ([phase](docs/phases/814-a-style-declarations-api.md), [finding](docs/findings/814-what-a-style-declaration-does.md)): Phase 806's differential asks what a *declaration in a page* computes to. This asks the other half of CSSOM — the `CSSStyleDeclaration` a script writes with: `setProperty` and its `priority` argument, `removeProperty`, `cssText` both ways, `length`, `item()`, `getPropertyPriority()`, the camelCase accessors, what an invalid value does to all of them, and whether any of it reaches `getComputedStyle`. One page, one script, three implementations, graded only where jsdom 31.0.0 and Chromium 158.0.0 agree.

A probe run before the pull request was opened, over nineteen questions of that API, found the two references agreeing on **every one** — down to the order `cssText` writes the longhands a shorthand expanded into (`margin-left: 2px; color: red !important; margin-top: 7px !important; margin-right: 2px; margin-bottom: 1px;`) and to `setProperty('margin-top', '7px', 'IMPORTANT')` reading back `important`. That agreement is what makes the lane possible: two independent implementations produce the same text, so the text is the expectation.

**The first run:** 200 cases, 212 operations in the vocabulary and 4,340 graded answers, 73 excluded because the two references disagree, **69 answers this engine gives that both of them refuse**, over four causes — each a row of its own, and none of them fixed by the phase that found it. The references agree on 4,267 of the 4,340 answers, so what the lane measures is a small sharp debt in the *grammar* of what may be written, not in the map or its serialisation.

**The controls:** five judgements in `--self-test` about this lane's own corpus, and the grading itself is Phase 806's eleven. `--mutation` moves one written value on the script the engine runs while the references run it as written: 200 cases perturbed, the engine's answer moved in 160, every moved answer reported and nothing else — except that a question the two references disagree about is excluded and owes no report, which the control learned the hard way and the computed-style lane's control now does too.

## Files

`tools/computed/style_api.py`, `tools/computed/grading.py`, `tests/computed/style-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

CSSOM §6.2 (`CSSStyleDeclaration`, `setProperty`, `removeProperty`, `cssText`, the ordered map), the HTML `style` attribute's serialisation, `docs/phases/814-a-style-declarations-api.md`

## Note

`make diff-style-api` is the lane against its ledger; `python3 tools/computed/style_api.py --count 60 --verbose` prints every excluded question and every recorded one with the operations that produced it. The corpus is pinned: a different seed is a different corpus and every ledger line would go stale at once.
