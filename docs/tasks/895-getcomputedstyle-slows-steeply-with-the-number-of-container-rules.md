# `getComputedStyle` slows steeply with the number of `@container` rules: 32 rules and 32 calls take 28 seconds

Every call of `getComputedStyle` evaluates every `@container` rule of the
page, and the cost of one evaluation grows with the number of rules as well.
Measured on 7 December 2026 by the landing session, a page of 32 small boxes
in three query containers (declared by class rules), one `@container` rule
for each box, and a script that reads the `color` of each box once:

| `@container` rules on the page | 32 calls on `main` (`0c8089e`) | with Phase 876 |
| :--- | :--- | :--- |
| none (the same declarations outside any rule) | 2 ms | 2 ms |
| 1 | 2 ms | 2 ms |
| 2 | 5 ms | 5 ms |
| 4 | 21 ms | 28 ms |
| 8 | 141 ms | 446 ms |
| 32 | 27,998 ms | 51,514 ms |

Doubling the rules from 4 to 8 costs seven times as much on `main` and
sixteen times with Phase 876; `getBoundingClientRect` on the same boxes
takes 3 ms throughout, and `--dump-paint` of the page 0.01 s. A page with
one or two container rules does not feel it. A design system with a dozen
does: a script that reads styles in a loop stops for seconds, and with
thirty rules for most of a minute.

**Done in Phase 906** ([phase](../phases/906-getcomputedstyle-shares-one-reads-work.md),
[finding](../findings/906-every-container-rule-asked-for-every-ancestor-again.md)):
one read of the styles of a tree computes each block and each answer of a
container query once and shares them with every rule that asks. The 32 calls
of the table below take 10 ms with 32 rules (21,693 ms before), and 13 ms
with 32 rules on a page of three nested query containers (88,434 ms with 12
rules before). The answers are the same as before: the suite
`tests/suites/906-getcomputedstyle-with-many-container-rules.cpp` reads every
box in both readers and after every kind of change a page makes between two
reads.

**Still open:** nothing of it. It is on `main` since Phase 845, which gave the
computed reader its container queries, and Phase 876 made it slower by a
third at 4 rules, three times at 8 and 1.8 times at 32: its condition tree
is evaluated the same way, once for each rule at each call. Not profiled.
What the numbers say is that something is done again for every rule that
could be done once for a call (finding the query containers of the element
and their sizes), and that this something itself walks all the rules.

How it was measured:

    var t0 = Date.now();
    for (var i = 0; i < 32; i++) getComputedStyle(document.getElementById('t' + i)).color;
    console.log(Date.now() - t0);

on a page whose sheet is `.card{container-type:inline-size;container-name:card;width:300px}`,
two more containers like it, and for each `i` a rule
`@container (min-width: 200px) { #t<i> { color: rgb(0, 128, 0) } }`, the
conditions varied (`not`, `and`, `or`, a name, an unknown feature).

## Files

- `src/js/DomStyleBindings.cpp`: where the computed reader decides whether
  an `@container` rule applies to an element (Phase 845's fast path for the
  container's size and names, Phase 876's condition tree).

## Described in

- `docs/phases/876-a-container-query-prelude-is-read-whole.md`, "What is
  still open", the last paragraph: where the container's size comes from.

## Note

Found by the landing session's trial of #876, whose page of 32 cases took a
minute to answer. Older than #876; made slower by it.
