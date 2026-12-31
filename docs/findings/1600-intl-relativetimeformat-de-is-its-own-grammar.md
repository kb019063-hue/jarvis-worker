# Finding 1600: `de` is its own grammar, and the auto-word tie is not the one we had

**Date:** 2026-12-28
**Phase:** [`1600`](../phases/1600-intl-relativetimeformat-de.md)

`Intl.RelativeTimeFormat` built `en`, `en-US` and `en-GB`. Against Node v22.22.3, `de`
differs in its structure, not only its words.

## What Node writes

- The word comes before the number: `vor 2 Tagen` (past), `in 2 Tagen` (future).
- Unit forms are German and depend on number: `Tag`/`Tagen`, `Quartal`/`Quartalen`.
  Short and narrow have their own forms (`Sek.`, `Std.`, `Quart.`; `s`, `m`, `Wo.`, `Q`).
- The auto words have grammatical endings: `letzte Woche`, `letzten Monat`,
  `letztes Quartal`; and the day words run to two days either side: `vorgestern`,
  `gestern`, `heute`, `morgen`, `übermorgen`.
- Numbers use `.` for grouping and `,` for the decimal: `1.234,5`.
- Past short plural and narrow singular `Monat` put a no-break space before the unit
  (`vor 2\u00a0Monaten`); every other form uses a plain space.

## The auto-word tie

The earlier rule (round the 17-digit value to two fraction digits, half to even) fits
`en` but gets `de` wrong at 2.005: Node writes `in 2,005 Tagen`, with no word. The
binary value of 2.005 sits just below the tie, the same as 1.005, which Node does
write as `tomorrow`/`morgen`.

The rule that fits both is `floor(|v| * 100 + 0.5)`: take the magnitude times 100 in
double arithmetic and round half up. 2.005 gives 200.5, which rounds to 201, so no word;
1.005 gives 100.4999..., which rounds to 100, so the word. This agrees with Node on
20,000 random values in both `en` and `de`, with zero mismatches.

## Still open

`ja`, `fr`, and `supportedLocalesOf`.
