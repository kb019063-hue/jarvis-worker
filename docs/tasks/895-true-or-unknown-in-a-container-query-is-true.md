# In a container query, true `or` unknown is true, and since Phase 876 the rule does not apply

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

**Still open:** the first row of the table: an `or` with a true operand is
true whatever the other is, and an `and` with a false one is false.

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
