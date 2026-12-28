# A `not` or a container's name in a container query is dropped, and the rule applies where it must not

**Done in Phase 876** ([phase](../phases/876-a-container-query-prelude-is-read-whole.md),
[finding](../findings/876-a-not-and-a-name-were-dropped-from-a-container-query.md)):
the prelude is read whole by one parser, `parse_container_prelude`, which
both readers call. A `not`, a name, `and`, `or`, parentheses and a list of
conditions are read; a condition with a feature the engine cannot evaluate is
unknown as a whole and does not apply, as CSS Conditional 5 §5.4 says; a name
with no condition asks any ancestor of that name; a prelude that does not
parse drops the at-rule. The five rows of the table below are right in
painting and in `getComputedStyle`; what is left of the size features is the
row "A feature of the block size in a container query is not evaluated, even
on a `size` container" ([task](876-a-block-size-feature-in-a-container-query.md)).

**Still open, and a step back from `main` as it was before Phase 845** in
the two cases where applying no container rule at all, which is what `main`
did, was the right answer. Phase 845 (#845, Heron) applies the rules of
`@container`; it reads `(min-width: …)`, `(max-width: …)`, their
`inline-size` names and `and`, and drops the rest of the condition.
Measured on 6 December 2026 by the landing session, on `main` with #845
merged, in a container `#c { container-type: inline-size; width: 500px }`
(300px in the second row) with a `div#a` in it:

| the rule | must | painted, and read back by `getComputedStyle` |
| :--- | :--- | :--- |
| `@container not (min-width: 400px) { #a { color: rgb(1,2,3) } }`, 500px | not apply | applies: `#010203` |
| the same, in a container of 300px | apply | does not |
| `@container side (min-width: 400px) { … }`, the container has no name | not apply | applies |
| the same, the container has `container-name: side` | apply | applies: right |
| `@container (min-width: 400px) or (min-width: 9000px) { … }` | apply | does not (as before 845) |

The first and the third are the step back: a page that says "not in a wide
container" or names another container got its plain look before, and now
gets the rule it excluded. The second and the last are as they were.

How it was seen:

```
printf '<!doctype html><style>#c{container-type:inline-size;width:500px} @container not (min-width: 400px) { #a { color: rgb(1,2,3) } }</style><div id=c><div id=a>a</div></div>' > /tmp/cq.html
build/litebird --dump-paint /tmp/cq.html     # DrawText … "a" Color: #010203, where #222222 is right
```

## Files

`src/css/CssParser.cpp` (the `@container` branch: the condition is cut from
its first `(` to its last `)`, so a `not` and a name in front of it are
lost before `parse_media_query` sees them), `include/litebird/css/StyleSheet.hpp`
(`Rule::container_queries` has no place for a name),
`src/css/StyleResolver.cpp` (`container_queries_match`,
`query_container_inline_size`: the nearest container, whatever it is
called), `src/js/DomStyleBindings.cpp` (the second reading, for
`getComputedStyle`), the suite of Phase 845.

## Described in

CSS Containment 3 §4 (`@container`: `<container-name>`, `not`, `and`, `or`);
Phase 845 and its finding; the line of 6 December in #845.
