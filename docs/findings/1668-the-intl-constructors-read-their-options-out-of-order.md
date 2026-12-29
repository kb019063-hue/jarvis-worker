# Finding 1668 — the Intl constructors read their options out of order

**Severity:** conformance. Any page that hands an Intl constructor an
options object whose properties are not inert — a logging proxy, a
lazy bag, a getter that throws or counts — observes a different
program from every other engine: getters fire in the wrong order or
not at all, a throwing `localeMatcher` is swallowed by three
constructors that never read it, and option values the standard
rejects during their own read (`maximumSignificantDigits: null`, a
malformed `numberingSystem`, a miscased `roundingMode`) are silently
accepted and formatted around.

Measured on the claim base (`21b231cea`): `new Intl.NumberFormat`
with a recording options object reads `localeMatcher, style,
useGrouping, minimumIntegerDigits, minimumFractionDigits,
maximumFractionDigits, signDisplay` — seven of its twenty-one
options — and never touches `numberingSystem`, the currency/unit
block, `notation`, the significant-digit or rounding options, or
`compactDisplay`; `{maximumSignificantDigits: null}` constructs
without complaint where the standard throws RangeError.
`Intl.PluralRules`, `Intl.RelativeTimeFormat` and `Intl.Segmenter`
never read `localeMatcher` (a throwing getter there propagates in
Chromium and is ignored here; RelativeTimeFormat reads `style`
first). `Intl.DateTimeFormat` reads `hour12` in place of `calendar`
and `numberingSystem`. The cause was local to each constructor's
option reader in `src/js/BuiltinsIntl.cpp`: each read what its
formatting needed, in the order the formatting happened to ask, and
the standard's `GetOptionsObject`-then-`GetOption` sequence — whose
whole point is that the reads precede and outrank the use — was never
written down anywhere. Phase 1668 writes it: shared read helpers
carry the twenty-one-read NumberFormat sequence, PluralRules'
thirteen, DateTimeFormat's calendar/numberingSystem pair, and the
`localeMatcher` openings the three constructors lacked, with the
validations each read performs. Evidence: the twelve pinned test262
files naming the mechanism pass (intl402 excluding Temporal 587 →
609, differential 22 gained and 0 lost, ten of the gains being
invalid-value files the new validations flip behind the claimed
twelve), suite 1668 pins the sequences and propagation points red on
the base, and the adjacent `built-ins` Number/BigInt/Date differential
is unchanged. Node v22.22.3's Intl reads options in an order that is
not the standard's either, so the measure is the corpus's expected
sequences and ECMA-402's steps, not a second engine's habit.
