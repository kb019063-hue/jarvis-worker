# Finding 876 — a `not` and a container's name were dropped from a container query, and the rule applied where the page excluded it

**Severity:** medium. Valid CSS painted the wrong colour: `@container not
(min-width: 400px)` applied in a 500px container, and `@container side
(min-width: 400px)` applied in a container that had no name. A page that says
"not in a wide container", or names another container, got the rule it
excluded. `getComputedStyle` answered the same wrong colour, so a script that
reads the style was misled as well. No crash, no leak, nothing a page could
not see for itself.

**Found in:** Phase 845 (#845, Heron), which made `@container` apply its
rules; measured by the landing session on 6 December 2026 on `main` with
#845 merged, and made row 101.

## Where it came from

Phase 845 reused the media query parser for container queries: the prelude
was cut from its first `(` to its last `)` and handed to
`parse_media_query` (`src/css/CssParser.cpp`), and `Rule::container_queries`
was a `vector<MediaQuery>`. A media query has no `not` in front of its
condition, no container name, no `or`, no `style()`; what the parser did not
know, it dropped, so the at-rule's rules did not apply. What stood in front
of the first `(` was dropped by the cut itself, so `not` and a name were read
as if they were not written. Before Phase 845 the at-rule was skipped whole,
which for a `not` or a name was the right answer by accident.

## Why it survived

- **The suite checked what the phase changed, and pinned the fault.** Case 7
  of `tests/suites/845-container-queries-evaluate-inline-size.cpp` asserted
  that `@container sidebar (min-width: 400px)` applied to a container with no
  name. It passed on `main` and aborted on the fixed tree, which is how the
  second reader's own faults were found.
- **The second reader was written twice.** `getComputedStyle` answers from
  `src/js/DomStyleBindings.cpp`, which had its own reading of the at-rule.
  Its `known_properties()` had neither `container-name` nor `container`, so a
  declaration of either was filtered out before the reader saw it — the
  reader answered `rgb(0, 0, 0)` where paint showed the rule applied — and a
  list of conditions answered false at the first one that did not apply.
- **The task named the 2022 Working Draft, and the answer had moved.** CSS
  Containment 3 §4.4 (18 August 2022) has the condition grammar but no list
  of conditions and no word on a feature the engine cannot evaluate. CSS
  Conditional 5 §5.4 (30 October 2025) has both: a query with an unknown or
  unsupported feature selects no query container, so the whole condition is
  unknown; a name with no query is true of any ancestor of that name.
- **The first model of this phase was wrong in the same family.** It made
  each operand three-valued, so `true or unknown` was true. That contradicts
  §5.4 and WPT `container-selection-unknown-features.html`, where
  `(width > 0px) or (foo: bar)` does not apply. Unknown is a property of the
  condition, not of an operand.

## Lesson

A rule with two readers needs one parser: both now call
`parse_container_prelude`, and the container's type and names are read the
same way in both. A suite case that asserts what the standard contradicts is
corrected with the fix, and the correction is named in the phase. And a
combination is measured, not reasoned: `not` of the unknown was checked from
the first, `or` beside it only after the standard was read again.
