# Finding 1598: the UTS #46 table was a Unicode version behind, and the word said the subsystem was missing

Task: [the rest of WPT is vendored and run family by family](../tasks/1440-the-rest-of-wpt-is-vendored-and-run-family-by-family.md)

## What was wrong

`tests/wpt/expected-failures.txt` carried 93 rows of `url/IdnaTestV2.any.js` under
`idna-uts46-not-implemented`. Phase 1457 — this agent — wrote that word. It said the engine had
no UTS #46. The engine had UTS #46: the mapping table, the bidi rule, the joiner rule and Punycode
were all in `src/net/Idna.cpp` when the listing was made and are there now, and **2,582 of that
file's 2,675 cases passed** under a word that claimed the whole machinery was absent.

Three real things were missing, none of them a subsystem:

1. `src/net/IdnaTables.cpp` declared `idna package 15.1.0` and
   `idna_tables_unicode_version() = 150100`, while the vendored corpus is built from Unicode
   18.0.0. Everything assigned or re-statused in between was refused outright — 22,816 code points
   DISALLOWED→VALID, 226 DISALLOWED→MAPPED, 24 DISALLOWED→IGNORED. Georgian capitals are the
   visible case: `Ⴀ` (U+10A0) maps to Nuskhuri `ⴀ` (U+2D00) since Unicode 16, and this engine
   rejected the host instead.
2. `nfc_normalize` composed only from `kCompositionPairs`, whose 941 entries are all
   starter-plus-mark. Hangul composition is arithmetic in the standard (Unicode 3.12) and appears
   in no pair table, so a syllable decomposed on the way in stayed decomposed.
3. There was a `punycode_encode` and no decoder, so a label beginning `xn--` was never decoded —
   which means an undecodable one (`xn--a-Ä.pt`) was accepted rather than refused, and the 8 rows
   the corpus comments `P4` were the whole of that class.

## How the rows described themselves

The same read that settled finding 1539 applies here, and it was available in the file at the
time: **a subsystem really missing fails broadly, and these failures were narrow.** They were not
STD3 and not bidi — the corpus excludes both, by its own header line. They were clustered on new
assignments (Georgian, Ogham U+058B/U+058C, the Hangul fillers, the invisible operators), on
Hangul syllables, and on one comment code. And 2,582 cases of the very file passed. A listing
that says "not implemented" next to a 96.5% pass rate is describing something other than what it
says.

## What changed

`src/net/Idna.cpp` gained `composition_hangul()` (reached on a table miss) and
`punycode_decode()` (RFC 3492 §6.3, wired into `domain_to_ascii` before `check_label`);
`src/net/IdnaTables.cpp` was regenerated at Unicode 18.0.0; and `tools/gen_idna_tables.py` was
taught to read a mapping table that modern `idna` no longer ships as a list, while carrying its
joining types over from the previous table rather than guessing at an undocumented packing. The
engine changes and their measurements are in
[phase 1598](../phases/1598-a-host-composes-hangul-and-decodes-ace-labels.md).

## How it was verified

    python3 tools/conformance/run_wpt.py --binary build/litebird --filter url/IdnaTestV2 \
      --expectations /dev/null --min-pass 0 --max-pin-age 999

prints **2,697/2,697** on this head where the base prints 2,604/2,697. Whole suite: `main`
`786f5e22e` at 19,721 / 1,079, `main` `5a58280e1` after Phase 1572 at **19,735 / 20,800 with
1,065 listed**, this head at **19,828 / 20,800 with 972 listed and 0 unlisted**. 0 unlisted is the load-bearing part: it means no other family in the
tree moved, so a 1.1-million-code-point table replacement did not disturb `dom/`, `css/`,
`fetch/` or `streams/`. Each Hangul and ACE value in `tests/suites/1598-…cpp` was computed with
Python's `unicodedata.normalize('NFC', …)` and `.encode('punycode')` before it was asserted, and
the first attempt at the Hangul strides was wrong in a way only that cross-check caught: using
`LCount × VCount` for `NCount` produced plausible syllables (`U+ACC5` where the standard wants
`U+C1A3`).

## What this finding is for

**Three words on `tests/wpt/README.md` have now been retired for naming the test file rather than
the cause** — `body-json-escape-lossy`, `setter-no-strip-c0-control`, and this one. Each was wrong
in the same direction: it described the file's subject at its largest scale ("the JSON decode",
"the C0 stripper", "UTS #46") when the failing rows were a narrow defect inside a working
subsystem. A word like that does not merely mislabel; it sends the next agent to a file where the
code is already right. The practice that caught all three was reading the *shape* of the rows —
which characters, which names, how many of the file passed — before believing the word, and
finding 1539 says the same thing from the other side.

## Still open

- WHATWG asks for **NFKC**; the engine does NFC. The UTS #46 mapping table carries most of the
  compatibility folding, which is why no row needs more today. Making it literally NFKC wants a
  compatibility-decomposition table in the generator. Not attempted here: with 0 unlisted, the
  change could only break rows, and a phase that fixes 93 rows should not spend its regression
  budget on a hypothetical.
- `url/`'s remaining 461 are dominated by `send-beacon-no-url-check` (225) and `no-window-open`
  (225): `navigator.sendBeacon(<invalid>)` and `window.open(<invalid>)` do not throw the
  `SyntaxError` a failed URL parse calls for. Neither is an IDNA question.
- The corpus's Unicode version is not recorded anywhere in this repository, and neither is the
  engine table's, except in the generated file. A check that the two agree would have turned this
  finding into a one-line re-generation.
