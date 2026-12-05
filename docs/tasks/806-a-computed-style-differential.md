# A computed-style differential: the same declarations, read back by three implementations

**A computed-style differential, since Phase 806** ([phase](docs/phases/806-a-computed-style-differential.md), [finding](docs/findings/806-what-three-implementations-answer.md)): the selector differential (Phases 733, 751, 773, 781) asks what a *selector* selects; this one asks what a *declaration* computes to. A page of elements, each carrying one declaration of its own, is read back with `getComputedStyle` by Litebird, by jsdom's cssstyle and by Blink, and every `(element, property)` answer is graded only where the two references agree with each other. No expectation is recorded, so there is nothing to re-record when a value changes: the ledger may only fall.

The lane exists because computed style is where the engine's CSS answers become visible to a script, and the two places it was already measured are narrow. The DOM corpus asks jsdom seven hand-written computed-style questions; the selector differential reads computed style only for the one marker property a rule carries, and finding 781 had to *drop* three properties from that pool because the engine read them differently — a defect the lane found by accident. A differential whose corpus is declarations rather than selectors asks that question on purpose.

The first run of the prototype, before the lane existed, found five disagreements the unit suites do not have: `all: initial` does not reset, `display: inline flow-root` reads `block`, `transition` and `place-items` expand to nothing, and `var(--x)` is answered as literal text. Each is a row of its own, or recorded in the ledger while it stands.

## Files

`tools/computed/gen_cases.py`, `tools/computed/diff_computed.py`, `tests/computed/ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

CSSOM §6 (resolved values and `getComputedStyle`), CSS Cascade 5 §2 (`all`), CSS Display 3 §2 (two-value `display`), CSS Variables 1 §3 (`var()` substitution), CSS Transitions 1 §2.4 and CSS Box Alignment 3 §6 (`transition`, `place-items`); the references are jsdom 31.0.0's cssstyle and Chromium 158.0.0, run through `tools/conformance/jsdom_run.mjs` and `tools/selectors/select_ask.cjs`
