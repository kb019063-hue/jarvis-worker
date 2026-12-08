# Finding 965 — The lexer collapsed strict octals, template octal escapes, and numeric separator boundaries

- **Phase:** [965 — Strict-mode legacy octals, untagged template escapes, and numeric separators](../phases/965-strict-mode-octals-template-escapes-and-numeric-separators.md)
- **Task:** [953 — A declaration in a single-statement body is refused](../tasks/953-a-declaration-in-a-single-statement-body-is-refused.md) (row 68)
- **Date:** 2026-12-08

## Root causes

1. **Contextless numeric/string tokens (`src/js/JsLexer.cpp`, `include/litebird/js/JsLexer.hpp`, `src/js/JsParser.cpp`):**
   `JsLexer` runs without knowledge of parser strict mode, because `"use strict"` directive prologues and `class` scopes live in `JsParser`. `JsToken` previously carried no flag indicating whether a `Number` was a `LegacyOctalIntegerLiteral` or `NonOctalDecimalIntegerLiteral`, or whether a `String` contained a `LegacyOctalEscapeSequence` (`\0[0-7]+`, `\1`–`\7`, `\08`, `\09`) or `NonOctalDecimalEscapeSequence` (`\8`, `\9`). `JsParser::parse_primary` and `JsParser::parse_property_name` therefore accepted them inside strict functions, strict directive prologues, and class bodies.
2. **Legacy octal float conflation (`src/js/JsLexer.cpp`):**
   `scan_number` decoded `0[0-7]+` only when neither `.` nor `e`/`E` followed, so `01.5` and `07e1` fell into `std::strtod` as valid decimal floats instead of failing to parse (`LegacyOctalIntegerLiteral` cannot carry a fractional or exponent part), whereas `01.toString()` must remain valid sloppy syntax because `.` followed by an identifier start is property access, not a decimal point.
3. **Unchecked `'_'` numeric separators (`src/js/JsLexer.cpp`):**
   The radix and decimal loops treated `'_'` as noise to skip, accepting invalid boundaries (`0_1`, `01_2`, `08_9`, `1__0`, `1_`, `1._2`, `1_.2`, `1_e2`, `0x1_`) while ignoring `'_'` inside exponents (`12.34e+5_6`).
4. **Template escape collapse (`src/js/JsLexer.cpp`, `src/js/JsParser.cpp`):**
   `scan_escape(..., in_template = true)` ignored `\0<digit>` (`\00`, `\08`, `\09`), `\1`–`\7`, and `\8`/`\9` instead of flagging them on the template token so `parse_template` can reject untagged templates containing them while keeping tagged-template raw/cooked behavior separated.
