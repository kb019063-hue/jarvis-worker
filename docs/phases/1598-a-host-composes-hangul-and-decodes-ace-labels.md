# A host composes Hangul and decodes its ACE labels

`url/`'s largest engine bucket was 93 rows listed as `idna-uts46-not-implemented`. The
subsystem was not missing. Three things inside it were, and Phase 1598 took all three, so
`IdnaTestV2.any.js` passes **2,697 of 2,697** and the suite reads **19,828 of 20,800** on the merged tree.

The write-up of the listing is in [finding 1598](../findings/1598-the-uts-46-table-was-a-version-behind.md);
this one is about the engine.

## What the pipeline is

WHATWG's *domain to ASCII* maps a host through the UTS #46 mapping table, normalizes, splits
into labels, and per label: decodes an `xn--` prefix, validates, punycodes. In this engine
that is `src/net/Idna.cpp` (548 lines) over tables generated into `src/net/IdnaTables.cpp`
by `tools/gen_idna_tables.py`, called from `UrlParser.cpp:386`. `IdnaTestV2.any.js` drives it
through `new URL("https://<input>/x").hostname` against 2,676 corpus cases, 1,115 of which must
throw. The corpus is generated with `--exclude-std3: True --exclude-bidi: True`, so the rows
that failed were never about STD3 or the bidi rule.

## One: the generated table was a Unicode version behind

`src/net/IdnaTables.cpp` said `idna package 15.1.0` and carried
`idna_tables_unicode_version() = 150100`. The corpus in the tree is built from Unicode 18.0.0.
So every code point assigned or re-statused between those revisions was refused outright —
which is why 2,582 cases passed and 93 did not: the failures were not spread over IDNA, they
were clustered on new assignments.

`tools/gen_idna_tables.py` reads `uts46data.uts46data`, and modern `idna` (3.22) no longer
ships that list: it ships `uts46_starts` / `uts46_statuses` / `uts46_replacements`, and it
keys `idnadata.joining_types` by letter with packed integers whose meaning the package does not
document. The generator therefore broke in two places at once, and this phase fixed both:

- **The mapping table** is now rebuilt from the package's own `uts46_remap()`, queried twice per
  code point — once with `std3_rules=False` and once with `True` — which separates the six
  statuses without needing to decode the compressed arrays. `uts46_remap` is the same data the
  arrays hold, read through the path the package maintains and tests. The classifier was
  validated by reproducing the existing 15.1.0 table: of 20 spot-checked code points, 18 matched
  and the two that differed (U+10A0, U+115F) were precisely the ones the corpus complained about.
  One trap is worth naming: in the generator's `STATUS` map **"D" is *deviation* and "X" is
  *disallowed***, the opposite of what the letters suggest. Writing them the natural way round
  moved 941,465 unassigned code points to DEVIATION and turned U+00DF into DISALLOWED, which the
  corpus would have caught loudly and nothing else would have.
- **The joining types are carried over from the previous table** rather than decoded from the new
  arrays. Reading them as `(lo, hi)` ranges contradicts ArabicShaping.txt on U+0628 ARABIC LETTER
  BEH — it comes out R, and it is D — and guessing at an undocumented packing would corrupt the
  `contextJ` rule, which is exactly the ZWJ/ZWNJ rows of this very test. When the carry-over was
  left out, 7 Persian cases (`نامه‌ای`, ZWNJ) that had passed began to fail, so the fallback is
  load-bearing, not laziness: `Joining_Type` for the Arabic block has not changed in any UTS #46
  revision since 2008, and what Unicode 16 to 18 added to the mapping table were assignments.

The result: `kUts46Ranges` 8,011 → 8,317 entries, `kJoiningTypeRanges` 501 kept, and every other
array (`kMarkRanges`, `kCombiningClassRanges`, `kDecompEntries`, `kCompositionPairs`,
`kBidiRanges`) byte-identical, because they come from `unicodedata`, which is still Unicode 14.0.0.
The status changes are 22,816 DISALLOWED→VALID, 226 DISALLOWED→MAPPED, 24 DISALLOWED→IGNORED —
Georgian capitals mapping to Nuskhuri (`Ⴀ` → U+2D00), the Hangul fillers and the invisible
operators becoming ignored. This accounts for **72 of the 93 rows**, with no regressions anywhere.

## Two: NFC had no Hangul composition

`nfc_normalize` decomposes recursively, orders by canonical combining class, then composes using
`kCompositionPairs` — 941 entries, every one a starter plus a mark with a non-zero ccc. Hangul is
not in any pair table: Unicode 3.12 composes it arithmetically, `L + V → LV` and `LV + T → LVT`
over a fixed block. So a precomposed syllable decomposed on the way in and never came back:

```
new URL("https://\u1109\u1169\u11BE/x").hostname
  was  xn----55g9xkll00az75a      # three jamo, encoded apart
  is   xn--xm4b                   # U+C1A3, as the corpus says
```

`composition_hangul()` adds the arithmetic, reached when the table lookup misses. The strides are
the part to get right: `SIndex = LIndex * NCount + VIndex * TCount + TIndex` with **NCount =
VCount × TCount = 588**, not `LCount × VCount` — the first version of this function used the
wrong product and produced plausible-looking wrong syllables (`U+ACC5` where `U+C1A3` was wanted),
which is exactly the kind of bug a table cross-check catches and a glance does not. A syllable
whose `SIndex % TCount != 0` already has a final consonant and takes no more; `TIndex == 0` means
no trailing consonant. **13 rows**, and each expected value was computed with Python's
`unicodedata.normalize('NFC', …)` and `encode('punycode')` before it was asserted.

## Three: an `xn--` label was never decoded

WHATWG decodes a label that begins with the ACE prefix and turns a failed decode into a validation
error. The engine had `punycode_encode` and no decoder, so `xn--a-Ä.pt` was treated as text and
punycoded again — accepted, where the standard wants `new URL` to throw. Those are the 8 rows the
corpus comments `P4`.

`punycode_decode()` is RFC 3492 §6.3 with each failure the standard names: a digit outside
case-insensitive base 36, an insertion position past the end, an overflow of delta or weight, a
decoded value that is not a code point, an empty result. Non-ASCII in the body fails at the label
level, because only digits and the delimiter may appear there. Wired in before `check_label`, so
the checks and the re-encoding run on the decoded string, which is what makes a real ACE label
round-trip (`xn--fa-hia.de` in, `xn--fa-hia.de` out).

**8 rows**, and one deliberate non-change: an all-ASCII host never reaches IDNA at all, so
`xn--a*b` and `xn--` still pass through as themselves. That is the standard's ASCII path and
Chrome's behaviour; `tests/suites/1598-…cpp` asserts it so that a future reading-tighter cannot
break the corpus's ASCII round-trips quietly.

## Measured

| tree | subtests | listed | unlisted |
| :--- | :--- | ---: | ---: |
| `main` `786f5e22e` | 19,721 / 20,800 | 1,079 | 0 |
| `main` `5a58280e1`, after Phase 1572's lone surrogate | 19,735 / 20,800 | 1,065 | 0 |
| **this head** | **19,828 / 20,800** | **972** | **0** |

`url/` alone: **7,577 of 8,032 subtests in 31 files, 455 failing subtests in 397 rows**, and its
word table is six words summing to 455 — `send-beacon-no-url-check` 225, `no-window-open` 225,
`variant-not-run` 2, `anchor-reflection-url-data` 1, `no-idlharness` 1, `no-browsing-context` 1.
`lone-surrogate-in-fragment` and four of the anchor rows went with Phase 1572, not with this one.
`WPT_FLOOR` 19,735 → **19,828**.

Verified with `make wpt` (0 unlisted, so nothing outside `url/IdnaTestV2` moved), the whole unit
suite, `make check-numbers`, `check_docs`, `check_suites`, and
`run_wpt.py --self-test`. The command anyone can run:

    python3 tools/conformance/run_wpt.py --binary build/litebird --filter url/IdnaTestV2 \
      --expectations /dev/null --min-pass 0 --max-pin-age 999

prints 2,604/2,697 without this phase's engine changes and 2,697/2,697 with them, on either base.

## Still open

- **`NFKC` vs `NFC`.** WHATWG says NFKC; the engine normalizes NFC. It gets away with it because
  the UTS #46 mapping table already carries most compatibility folding, and no row in this corpus
  now needs more. A strict reading wants a compatibility-decomposition table, which the generator
  can derive from `unicodedata.decomposition()` entries tagged `<compat>` and friends. Left alone
  deliberately: with 0 unlisted, an NFKC step here could only break rows.
- **The other two buckets in `url/`** are 225 + 225 rows of `sendBeacon`/`window.open` not
  throwing on an invalid URL, which is neither IDNA nor a listing problem.
- `make asan` and the sanitizer build of the new suite are CI's, per AGENTS.md.
