# A computed-style differential: the same declarations, read back by three implementations

**A computed-style differential** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md), [finding](docs/findings/806-what-three-implementations-answer.md)): the selector differential (Phases 733, 751, 773, 781) asks what a *selector* selects; this one asks what a *declaration* computes to. One page holds a handful of elements, each carrying one declaration of its own; one program asks `getComputedStyle` about every element and the properties its declaration touches; the page and the program go to Litebird, to jsdom 31.0.0's cssstyle and to Blink 158.0.0, and every `(element, property)` answer is graded only where the two references agree with each other. No expectation is recorded, so there is nothing to re-record when a value changes: the ledger (`tests/computed/ledger.txt`) may only fall.

The lane exists because computed style is where the engine's CSS answers become visible to a script, and the two places it was already measured are narrow. The DOM corpus asks jsdom seven hand-written computed-style questions; the selector differential reads computed style only for the one marker property a rule carries, and finding 781 had to *drop* three properties from that pool because the engine read them differently — a defect the lane found by accident. A differential whose corpus is declarations rather than selectors asks that question on purpose.

**The first run:** 200 cases, 619 questions of vocabulary and 2,646 graded answers, 36 excluded because the two references disagree, **193 answers this engine gives that both of them refuse**, over 20 properties from eight causes. Each cause is a row of its own; none is fixed by the phase that found it.

**The controls:** eleven judgements in `--self-test`, made on answers written by hand, plus `--mutation` — one declaration of the first question of each case moved to another value its property accepts on the page the *engine* sees, while the references read the page as written: 173 cases perturbed, the engine's answer moved in 170, every moved answer reported and nothing else reported.

**Still open:** seven of the original eight causes remain (the logical margin/padding longhand cause and its axis-shorthand follow-up were closed in Phase 809), and the parts of the question the lane does not ask — `el.style` writes, pseudo-elements, and any value that needs a layout (a percentage length, a viewport unit, an `ex` or a `ch`), which the DOM corpus and the layout lane measure instead. The pinned 200-case lane currently records 83 disagreements, down from its original 193: Phase 809's longhand fix brought it to 95, and independent computed-keyword fixes in Phase 818 reduced it further.

## Files

`tools/computed/corpus.py`, `tools/computed/diff_computed.py`, `tests/computed/ledger.txt`, `Makefile` (`diff-computed`, `diff-computed-write`, `diff-computed-mutation`, `computed-selftest`), `.github/workflows/ci.yml` (job `computed-style-differential`)

## Described in

CSSOM §6 (resolved values and `getComputedStyle`), CSS Cascade 5 §2 (`all`), CSS Display 3 §2 (two-value `display`), CSS Variables 1 §3 (`var()` substitution), CSS Transitions 1 §2.4 and CSS Box Alignment 3 §6 (`transition`, `place-items`); the references are jsdom 31.0.0 and Chromium 158.0.0, run through `tools/conformance/jsdom_run.mjs` and `tools/selectors/select_ask.cjs`, which `tools/selectors/diff_selectors.py` owns

## Note

`make diff-computed` is the lane against the ledger (18 seconds once the two references are installed); `python3 tools/computed/diff_computed.py --count 200 --verbose` prints every excluded question and every recorded one with the declaration that asked it. The corpus is pinned to 200 cases at seed 1: a different seed is a different corpus, and every ledger line would go stale at once. `python3 tools/computed/corpus.py --case N --show` prints one page and its program.
