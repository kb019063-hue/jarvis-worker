# Phase 965 — Strict-mode legacy octals, untagged template escapes, and numeric separators

- **Finding:** [965 — The lexer collapsed strict octals, template octal escapes, and numeric separator boundaries](../findings/965-lexer-dropped-strict-octals-and-separator-rules.md)
- **Task:** [953 — A declaration in a single-statement body is refused](../tasks/953-a-declaration-in-a-single-statement-body-is-refused.md) (row 68)
- **Suite:** `tests/suites/965-strict-mode-octals-template-escapes-and-numeric-separators.cpp`
- **Pull request:** `#965`
- **Date:** 2026-12-08

## What was wrong

1. **Strict-mode tracking missing on legacy numeric and string literals (`include/litebird/js/JsLexer.hpp`, `src/js/JsLexer.cpp`, `src/js/JsParser.cpp`):**
   `JsLexer::scan_number` decoded `0`-prefixed octal integers (`01`..`07`) and non-octal decimal integers (`08`, `09`, `08.5`, `09e2`), and `JsLexer::scan_string` decoded `\0[0-7]+`, `\1`..`\7`, `\08`/`\09`, and `\8`/`\9` escapes without marking the resulting `JsToken`. Because `JsParser::parse_primary` and `JsParser::parse_property_name` accepted `Number` and `String` unconditionally, strict-mode programs, directive prologues (`"\1"; "use strict";`), strict class bodies, and strict object/class property keys silently accepted legacy octals and non-octal escapes. In addition, `scan_number` did not prevent `LegacyOctalIntegerLiteral` (`0[0-7]+`) from consuming trailing `.fraction` or `e`/`E` exponents (`01.5`, `07e1`).
2. **Permissive numeric separator scanning (`src/js/JsLexer.cpp`):**
   `scan_number` stripped `'_'` unconditionally in radix and decimal loops without enforcing ECMA-262 §12.9.3 boundaries: adjacent underscores (`1__0`), trailing underscores (`1_`, `1_.2`, `1_e2`, `0x1_`), leading-zero separators (`0_1`, `0_8`, `00_1`), separators after `.` (`1._2`), and separators inside or immediately after legacy octals or non-octal decimals (`01_2`, `08_9`) were accepted, while signed exponents containing separators (`12.34e+5_6`, `12.34e-5_6`) were rejected because the exponent loop only scanned plain ASCII digits.
3. **Untagged template escapes and `\0<digit>` (`src/js/JsLexer.cpp`, `src/js/JsParser.cpp`):**
   In `scan_escape` with `in_template == true`, `\1`..`\7` skipped octal decoding without recording an invalid escape, `\0` followed by a decimal digit (`\00`, `\08`, `\09`) was not flagged against `TemplateEscapeSequence :: 0 [lookahead ∉ DecimalDigit]`, and `\8`/`\9` were treated as valid identity escapes. `JsParser::parse_template` accepted untagged template literals containing those sequences.

## What changed

- **`include/litebird/js/JsLexer.hpp`:**
  - Added `bool is_legacy_octal{false}` (number: legacy octal or non-octal decimal; string: legacy octal or `\8`/`\9` escape) and `bool has_invalid_template_escape{false}` (template: `\0<digit>`, `\1`–`\7`, `\8`, or `\9`) to `JsToken`.
  - Extended `JsLexer::scan_escape` with `bool* out_legacy_octal = nullptr` and `bool* out_invalid_template_escape = nullptr`.
- **`src/js/JsLexer.cpp`:**
  - `scan_escape`: separated `\0`, `\1`–`\7`, and `\8`/`\9`. In strings (`!in_template`), `\0` followed by `0`–`7` decodes octal and sets `*out_legacy_octal = true`; `\0` followed by `8` or `9` yields `'\0'` (Annex B.1.2) and sets `*out_legacy_octal = true`; `\1`–`\7` decode octal and set `*out_legacy_octal = true`; `\8`/`\9` yield `'8'`/`'9'` and set `*out_legacy_octal = true`. In templates (`in_template`), `\0` followed by any decimal digit, `\1`–`\7`, `\8`, and `\9` set `*out_invalid_template_escape = true` without throwing during lexing so `parse_template` can distinguish untagged from tagged templates.
  - `scan_number`: enforced per-radix digit validation via `digit_val` and `read_decimal_digits` so every `'_'` must be preceded and followed by a valid digit of the active radix, rejecting leading-zero separators (`0_...`), `'__'`, trailing `'_'`, `'.'_'`, and `'_'` inside or immediately after `0[0-9]+`. Disallowed `.fraction` and exponent on `LegacyOctalIntegerLiteral` (`allow_fraction_and_exponent = false`, rejecting `01.5` and `07e1` while leaving `01.toString()` valid because `.` becomes the member-access token), allowed `.fraction` and exponent on `NonOctalDecimalIntegerLiteral` (`08.5`, `09e2`) while preserving `is_legacy_octal = true`, and switched the exponent mantissa to `read_decimal_digits` to support `e+5_6` / `e-5_6` while rejecting `1e+_2` / `1e2__3`.
  - `scan_string` and `scan_template`: wired the new `scan_escape` flags onto `JsToken::is_legacy_octal` and `JsToken::has_invalid_template_escape`.
- **`src/js/JsParser.cpp`:**
  - `parse_primary` and `parse_property_name`: throw `SyntaxError` when `is_strict()` holds and a `Number` or `String` token carries `is_legacy_octal`. Because `parse_statement_list` scans `"use strict"` directive prologues to set `m_functions.back().strict` before parsing statements in the prologue, directives like `"\1"; "use strict";` are caught automatically as well.
  - `parse_template`: when `!tag` (untagged template), throw `SyntaxError` on `TemplateNoSubstitution`, `TemplateHead`, `TemplateMiddle`, or `TemplateTail` tokens carrying `has_invalid_template_escape`.

## Verification

- **Engine suite:** `tests/suites/965-strict-mode-octals-template-escapes-and-numeric-separators.cpp` (`make suite SUITE=tests/suites/965-strict-mode-octals-template-escapes-and-numeric-separators.cpp`), included in `make test`.
- **Full unit & conformance checks (post-merge `origin/main` `0870c98d5` + Phase 965):**
  - `make -j2 test`: all `917` engine test suites + `114` cross-origin checks passed.
  - `make -j2 verify-bytecode`: `950/950` agree, `31/31` still refused, `0` failures.
  - `make js-conformance`: `1154/1158` (`99.7%`, everyday `90/90`).
  - `make dom-conformance`: `678/678` (`100%`, everyday `68/68`).
  - `make url-conformance`: `1188/1188` (`100%`).
  - `make wpt`: `9570/9824` (`0` unlisted failures).
  - `make conformance` & `make diff-trees`: all HTML tree-builder checks passed (`1500/1500`).
- **test262 (`2e58f87d8350`):**
  - Paired run (`/tmp/litebird-base` at `5ada25f` vs Phase 965 `build/litebird`) across `language` + `annexB`: **`22,418 → 22,483` (`+65`, `0` lost)** — `45` in `language/literals/numeric` (`11` strict legacy/non-octal + `34` numeric separators: `4` signed-exponent positives, `30` negatives), `16` in `language/literals/string` (strict legacy/non-octal string & prologue escapes), `3` in `language/expressions/template-literal` (`invalid-legacy-octal-escape-sequence{,-8,-9}`), and `1` in `annexB/language/expressions/template-literal/legacy-octal-escape-sequence-strict.js`.
  - Merged whole-suite run (`python3 tools/conformance/run_test262.py --jobs 2 built-ins language annexB` on `origin/main` `814a58c7f` + Phase 965): **`38,670 / 47,967` (`80.6%`)**, `fail 9289`, `skip 8` (exact sum of ledger `38,207` + `#958`'s `+398` + Phase 965's `+65`). Default 21 directories (`python3 tools/conformance/run_test262.py --jobs 2`): **`15,447 / 15,686` (`98.5%`)**, `fail 239`, `14` skipped (modules).
- **Differential probes vs Node `v22.22.3`:**
  - `173`-case `vm.Script` probe (`164/173` identical; the 9 mismatches are all `class C { 01() {} }` / `class C { static { 01; } }` / `class C { x = 01; }`, a known V8 class-body scanner quirk where ECMA-262 §11.2.1 and `test262` require `SyntaxError`), plus `47`-case `vm.runInNewContext` probe (`47/47` identical).
- **Sanitizer suite:** `make -j2 asan-suite SUITE=tests/suites/965-strict-mode-octals-template-escapes-and-numeric-separators.cpp` passed cleanly (and post-push re-run recorded below).

## Still open

- Tagged-template invalid `\x` / `\u` escapes (`language/expressions/tagged-template/invalid-escape-sequences.js`, where tagged templates produce `undefined` in `cooked` instead of failing to parse; `14/27` pass in `tagged-template`).
- Remaining slices of [Row 68](../tasks/953-a-declaration-in-a-single-statement-body-is-refused.md): sloppy async/generator block and switch redeclarations (`30` tests, claimed in `#968`), three `for`-head rules (`for (let x;;) { var x; }` head/body clash, `for (async of …)` lookahead), remaining expression crumbs (arrow ASI, `?.` before a template), `let` as an identifier in a block (`{ let = 1; }`), and `let undefined` global collision.
