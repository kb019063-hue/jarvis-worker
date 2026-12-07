# In a container query, true `or` unknown is true, and since Phase 876 the rule does not apply

**Done in Phase 876: this row asked for the wrong thing, and nothing is to
mend.** The landing session wrote it on 7 December from Media Queries 4
§3.2, where true `or` unknown is true. Container queries left that rule:
CSS Conditional 5 says "If the `<container-query>` contains unknown or
unsupported container features, no query container will be selected for
that `<container-condition>`" (CSSWG issue 7551, resolved 13 December
2023), and upstream's test
`css/css-conditional/container-queries/container-selection-unknown-features.html`
asks that `@container (width > 0px) or (foo: bar)` does not apply in a
200px container. So the first line of the table below is right as Phase 876
has it, and the column "by the standard" is wrong there: it does not apply.
Whimbrel showed this in #876 on 7 December at 10:55 UTC, and the landing
session read the test at its source. What stays open is the block size on a
`size` container, which is the row
`docs/tasks/876-a-block-size-feature-in-a-container-query.md`.

What follows is the row as it was written.

A condition this engine cannot evaluate is unknown (an unknown feature, a
feature of the block size, a style query), and since Phase 876 a query with
one in it is unknown as a whole. CSS Conditional 5 (and Media Queries 4
§3.2 before it) evaluates the tree in three values: `not` unknown is
unknown, unknown `and` false is false, unknown `or` true is true.

Measured on 7 December 2026 by the landing session, a 300px `inline-size`
container, painted and read by `getComputedStyle` alike:

| the rule | `main` before #876 | with #876 | by the standard |
| :--- | :--- | :--- | :--- |
| `@container (min-width: 200px) or (unknown-feature: 1)` | applies | does not | applies |
| `@container (min-width: 400px) or (unknown-feature: 1)` | does not | does not | does not |
| `@container (min-width: 200px) and (unknown-feature: 1)` | applies | does not | does not |
| `@container (unknown-feature: 1)` | applies | does not | does not |
| `@container not (unknown-feature: 1)` | applies | does not | does not |

`main` applied the first because it dropped what it could not read, which
made the last three wrong; Phase 876 mends those three and loses the first.
The same holds with a feature of the block size in the unknown's place
(`(min-width: 200px) or (min-height: 100px)` on a `size` container), which
Phase 876's own row has.

(The row said here that the first line of the table was open. It is not: see the top.)

## Files

- `src/css/CssParser.cpp`, `include/litebird/css/StyleSheet.hpp`: the
  condition tree of Phase 876 and how it is evaluated.
- `src/js/DomStyleBindings.cpp`: the computed reader, which evaluates the
  same tree.

## Described in

- `docs/phases/876-a-container-query-prelude-is-read-whole.md`.

## Note

Found by the landing session's trial of #876: 32 cases, 28 right in both
readers where `main` has 20 painted and 17 read; this is the one that `main`
had right and #876 has not.
