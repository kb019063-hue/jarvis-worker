# Finding 870 — the unknown feature is not negatable

Phase 870 measured the corners before mending `matchMedia`, and Chromium
158.0.0 drew a line the row's table could not show: **an unknown media type
and an unknown media feature look alike in §3's prose and behave the
opposite under `not`.**

## 1. The two unknowns

Media Queries 4 §3 says of both: "unknown" makes the query false. But
negation acts on what the *query* evaluates to, and the two unknowns sit at
different heights of the grammar:

- `bogus` is a **type**: the query `bogus` evaluates to false, and
  `not bogus` evaluates to true. Chromium answers exactly that, and so does
  the engine's `@media` rule path — which had always parsed.
- `bogus-feature` inside `(bogus-feature)` is a **piece of a query that is
  not a query**: §3.2 says a query with an unknown feature must be treated
  as *not matching*, and "not matching" here is the whole query's answer,
  not a value `not` gets to negate. So `screen and (bogus-feature)` is
  false, and `not all and (bogus-feature)` is *still* false — Chromium
  answers both false, and so the engine must. A malformed value
  (`(min-width: bogus)`, `(orientation: sideways)`, `(hover: maybe)`) is
  the same thing: outside the feature's grammar, the whole query is false,
  negation included.

The old evaluator had the first half right by accident and the second half
wrong in the same direction: it dropped `not` on the floor and matched any
unknown, so `not bogus` was true (right answer, wrong reason — it negated
nothing) and `not all and (bogus-feature)` was true too (wrong answer, and
the reason was the same dropped `not`). Parsing is what separates them:
until a query is parsed into type, features and negation, "unknown" has no
place to land.

## 2. Environment booleans are truths, not bugs

The corner probe also fixed what the boolean features mean. Chromium
headless answers `(script)` false, `(hover)` false, `(pointer)` false — and
this engine, which runs scripts and has a mouse on a colour screen, answers
them true. Both are right: `scripting`, `hover` and `pointer` describe the
environment, and the two environments differ. The same honesty goes for the
width pins — `(min-width: 801px)` is true on the engine's 1024×768 window
and false on the 800 px probe window of Chromium — and for `(color)` true
here and `(monochrome)` false. The mend encodes them as *this environment's*
answers, not as constants copied from a reference binary: jsdom, whose
window is also 1024×768, agrees with the engine on every sheet pin, which
is why the corpus can ask them.

## 3. One prefix, and any-of across negation

Two grammar corners worth their own lines: the grammar prefixes a query
once, so `not only screen` is not a query and is false outright — Chromium
says false, and `not` there negates nothing because there is no query to
negate. And the comma list is any-of *at the top*: `not print, screen`
matches because its second alternative matches, though its first is false.
Both were free once the evaluator became the parser's — which is the
finding's practical half: the row said "the parser's own evaluation of
`@media` is right and could be the one", and making it the one is what
ended the sheet path and `matchMedia` disagreeing with each other (on
`all and (max-width: 10px)` and `(max-width: 800px)`) before either could
disagree with a reference.
