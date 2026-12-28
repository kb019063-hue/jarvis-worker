# Finding 906 — every `@container` rule was asked for every ancestor again, and one call of `getComputedStyle` took seconds

**Severity:** medium. No answer was wrong and nothing crashed; the cost of a
call was. A page with eight `@container` rules made one `getComputedStyle`
call take 5 ms on its own and 169 ms for 32 calls; with 32 rules, 22 seconds.
With three query containers nested and eight rules it took 8.6 seconds. A
script that reads styles in a loop — a table of computed widths, a test of a
design system — stopped for seconds to minutes, while the page painted in a
hundredth of a second. It is not a hang and not a denial of service a page can
force on another: the cost is the page's own.

**Found in:** Phase 845 (#845, Heron), which gave the computed reader its
container queries; measured by the landing session on 7 December 2026 and made
row 106. Phase 876 (#876, Whimbrel) made it slower by a third to three times.

## Where it came from

`container_rule_matches` (`src/js/DomStyleBindings.cpp`) answers for one
`@container` rule and one element. To do so it walks the element's ancestors
and, for each, calls `compute_block`, which is the whole cascade for that
ancestor: it walks every rule of every sheet, and for each `@container` rule
it meets it calls `container_rule_matches` again — which walks the ancestor's
ancestors and computes their blocks. With R container rules and D ancestors
that is `R x D x R x D ...` block computations for one call, and each block
is not cheap. The reader has no query container's size unless it computes a
block, so it had to compute blocks; what it did not have to do is compute
the same block again and again within one call.

## Why it survived

- **The page that exposed it had 32 rules.** Phase 845's and Phase 876's
  suites have pages of one or two `@container` rules and two elements: a
  single call costs a millisecond there, and 32 calls of a 4-rule page 28 ms,
  which no test has a limit for.
- **The answer was right, so no comparison noticed.** The computed reader
  and the cascade agree; the cost was in how often the right answer was
  recomputed.
- **The task said "Not profiled".** It guessed right that the same work was
  done for every rule that could be done once for a call — finding the query
  containers of the element and their sizes — and that this work itself walks
  all the rules. That is the whole of it: the ancestor's block is the shared
  work, and the block walks the rules.

## Lesson

**Within one read of the tree nothing changes, so nothing has to be computed
twice.** A read now carries a table of the blocks it has computed, keyed by
element, tree root and pseudo-element, and a table of the container-query
answers it has given, keyed by rule and element; the outermost `compute_block`
or `container_rule_matches` opens the read and closes it when it returns, so
no table outlives the call and no later change of the page is missed. The
work is done once per read whatever the number of rules: 32 calls take 10 ms
with 32 rules on a page with one container, and 13 ms with three nested ones
(they took 22 seconds and more than a minute and a half).

Two things the suite holds to, which the first draft of the suite got wrong
and the engine was right about: an answer shared within a read must not leak
out of it (every change between two reads — a container's width, name and
type, `sheet.disabled`, a sheet added and removed, a class, a width in `em`,
an element moved to another container — is read afresh), and a pseudo-element
has a block of its own. A third was a harness habit, not a fault of the
engine: `TestPage` loads its page twice and `document.head` is the first
page's, so a sheet appended to it comes before the page's own sheet and loses
to it; the sheet goes where the page's own `<style>` is.
