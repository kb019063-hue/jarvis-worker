# Phase 876 — a container query's prelude is read whole: its name, `not`, `and`, `or`, and what is unknown

Task: "A `not` or a container's name in a container query is dropped, and the
rule applies where it must not" (`docs/tasks/861-a-not-or-a-name-in-a-container-query-is-dropped.md`;
its row is struck in this pull request). Found in Phase 845 (#845, Heron),
measured by the landing session on 6 December 2026. Finding 876; agent
Whimbrel.

## 1. What was wrong

Phase 845 made `@container` apply the rules inside it. It cut the prelude from
its first `(` to its last `)` and handed that to the media query parser, which
reads `and` and the size features it knows. What stood in front of the first
`(` was lost, and so was everything that parser did not know:

- a **`not`** in front of the condition: `@container not (min-width: 400px)`
  was read as `(min-width: 400px)`;
- a **container's name**: `@container side (min-width: 400px)` was read as
  `(min-width: 400px)` and applied to whatever container was nearest;
- **`or`**, **`style()`**, a feature of the block size, a value that is not a
  length: the at-rule's rules did not apply, where some of them must.

In a container `#c { container-type: inline-size; width: 500px }` (300px in the
second row) with a `div#a` in it and the rule `#a { color: rgb(1,2,3) }`, as
the task's table has it — painted, and as `getComputedStyle` reads it:

| the rule | must | before | after |
| :--- | :--- | :--- | :--- |
| `@container not (min-width: 400px)`, 500px | not apply | `#010203`, `rgb(1, 2, 3)` | `#222222`, `rgb(0, 0, 0)` |
| the same, in a container of 300px | apply | `#222222`, `rgb(0, 0, 0)` | `#010203`, `rgb(1, 2, 3)` |
| `@container side (min-width: 400px)`, no name | not apply | `#010203`, `rgb(1, 2, 3)` | `#222222`, `rgb(0, 0, 0)` |
| the same, `container-name: side` | apply | `#010203`, `rgb(1, 2, 3)` | `#010203`, `rgb(1, 2, 3)` |
| `@container (min-width: 400px) or (min-width: 9000px)` | apply | `#222222`, `rgb(0, 0, 0)` | `#010203`, `rgb(1, 2, 3)` |

The first and the third are the step back the task names: a page that says
"not in a wide container", or names another container, got the rule it
excluded.

`getComputedStyle` has a second reader of the same at-rule, in
`src/js/DomStyleBindings.cpp`, and it had two faults of its own. The list of
properties it knows (`known_properties()`) had neither `container-name` nor
`container`, so a declaration of either was filtered out before the reader
saw it; and a list of conditions answered false at the first condition that
did not apply.

## 2. What the standard says

The rule moved from CSS Containment 3 §4.4 (Working Draft 18 August 2022,
which the task names) to **CSS Conditional 5 §5.4** (Working Draft 30 October
2025). The condition grammar is the same in both; the list is new:

```
@container <container-condition># { <block-contents> }
<container-condition> = [ <container-name>? <container-query>? ]!
<container-name>      = <custom-ident>          /* not none, and, not, or */
<container-query>     = not <query-in-parens>
                      | <query-in-parens> [ [ and <query-in-parens> ]*
                                         | [ or <query-in-parens> ]* ]
<query-in-parens>     = ( <container-query> ) | ( <size-feature> )
                      | style( <style-query> ) | scroll-state( <scroll-state-query> )
                      | <general-enclosed>
```

and, in the words of §5.4:

- the query container "is selected from among the element's ancestor query
  containers that are established as a valid query container for all the
  container features in the `<container-query>`. If the `<container-query>`
  contains unknown or unsupported container features, no query container will
  be selected for that `<container-condition>`."
- "The `<container-name>` filters the set of query containers considered to
  just those with a matching query container name."
- "Once an eligible query container has been selected for an element, each
  container feature in the `<container-query>` is evaluated against that
  query container. If no ancestor is an eligible query container, then the
  container query is unknown for that element. As with media queries,
  `<general-enclosed>` evaluates to unknown. If the `<container-query>` is
  omitted, the query container is eligible as long as the `<container-name>`
  matches."
- "If a container query includes multiple `<container-condition>`s, each
  condition will select its own query container, and evaluate independently.
  A container query is true if _any_ of its component `<container-condition>`s
  are true, and false only if _all_ of its component `<container-condition>`s
  are false."

§6.1: a size feature queries the query container's content box, and is unknown
when the container does not support size queries on that axis.

Four things follow, and they are the model this phase implements:

1. **Unknown is not true, and it is the condition that is unknown, not the
   operand.** A query with a feature the engine cannot evaluate selects no
   container, so the condition is unknown as a whole: `not` around it does not
   make it true, and an `or` beside an operand that is true does not either.
   WPT `container-selection-unknown-features.html` holds this to the letter:
   `@container (width > 0px) or (foo: bar)` does not apply in a 200px
   container.
2. **A name filters the ancestors.** The nearest query container of that name
   decides; a farther one is not tried when it does not apply. Names are
   case-sensitive, a container may have several, and `none` is no name.
3. **A name with no condition asks for any ancestor of that name**, whatever
   its `container-type` (WPT `query-container-name.html`: `@container --foo`
   matches an element whose only container property is `container-name:
   --foo`). Neither a name nor a condition is not valid CSS.
4. **A list applies when any condition does**, each against its own container.

## 3. What changed

- **`include/litebird/css/StyleSheet.hpp`**: `Rule::container_queries` is
  `std::vector<ContainerPrelude>` (it was `std::vector<MediaQuery>`). New:
  `ContainerResult {False, True, Unknown}`; `ContainerCondition`, a tree of
  `Feature` / `Not` / `And` / `Or` / `Unknown` whose leaves keep the bounds
  `MediaQuery` already reads; `ContainerQuery {name, has_condition,
  condition}`; `ContainerPrelude {conditions, valid}`;
  `container_condition_known` (whether every feature is one a reader can
  evaluate) and `container_condition_result` (what the condition answers for
  a container of a given inline size).
- **`src/css/CssParser.cpp`**: `parse_container_prelude` reads the prelude
  whole — `ContainerCursor`, `parse_container_length`, `set_container_bound`,
  `container_inner_is_condition`, `container_plain_feature`,
  `container_range_feature`, `parse_container_query_in_parens`,
  `parse_container_condition`, `parse_container_query`. The `@container` branch
  drops an at-rule whose prelude does not parse (and one nested deeper than
  64), so its rules are not in the sheet at all. Lengths: `px`, `em`/`rem`,
  `pt`, `pc`, `in`, `cm`, `mm`, `q`; plain, range and boolean feature forms;
  keywords case-insensitive; comments skipped.
- **`src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`**:
  `fast_container_names` (an element's `container-name`, or the name in its
  `container` shorthand), `query_container_inline_size(element, name)` (the
  nearest container of that name; a farther one is not tried),
  `has_named_container_ancestor`, and `container_queries_match`, which asks
  `container_condition_known` before it looks for a container.
- **`src/js/DomStyleBindings.cpp`**: `SheetRule::container_text` keeps the
  prelude; `container_rule_matches` reads it with the same
  `parse_container_prelude`, and `inline_query_container` and
  `query_container_has_name` read the container's type and names as the
  cascade does, `container` shorthand included. `known_properties()` gains
  `container` and `container-name`. `extract_container_query` is gone.
- **`tests/suites/876-a-not-or-a-name-in-a-container-query-is-read.cpp`**:
  58 cases, each read by both readers.
- **`tests/suites/845-container-queries-evaluate-inline-size.cpp`**: two cases
  asserted what this phase corrects, and now assert the standard. Case 7
  expected `@container sidebar (min-width: 400px)` to apply to a container
  with no name; it must not. Case 11 expected a bare `@container` to apply
  inside any container; it is not valid CSS and is dropped.

## 4. Verification

- `make -j2 all`: exit 0.
- `make -j2 suite SUITE=tests/suites/876-a-not-or-a-name-in-a-container-query-is-read.cpp`:
  PASSED, 58 cases, in the cascade and in `getComputedStyle`.
- `make -j2 suite SUITE=tests/suites/845-container-queries-evaluate-inline-size.cpp`:
  PASSED.
- Both suites were made to fail first: with the six engine files of this phase
  (`src/css/CssParser.cpp`, `include/litebird/css/CssParser.hpp`,
  `include/litebird/css/StyleSheet.hpp`, `src/css/StyleResolver.cpp`,
  `include/litebird/css/StyleResolver.hpp`, `src/js/DomStyleBindings.cpp`)
  taken back to `main` and the engine rebuilt, suite 876 prints 33 wrong
  answers and stops at its `assert(wrong == 0)`, and suite 845 stops in case 7.
- The page probe behind the table of §1 (`build/litebird --dump-paint` and
  `--run-script` with `getComputedStyle`): 70 pages in five rounds; the two
  readers answer the same on every one, and every answer is the standard's
  but two, the block size on a `size` container (§5).
- The gates, on the merge of `main` `81c583a2` into this pull request's head
  (the engine and the suites as they are here; this file and the other
  documents came after): `make test` — all 857 engine test suites, and the
  cross-origin suite's 114 checks with 0 failures; `make conformance` — DOM
  tree construction 1973/1973; `make js-conformance` — 1154/1158, everyday
  90/90, 0 crashes and 0 timeouts; `make dom-conformance` — 678/678, everyday
  68/68; `make url-conformance` — 1188/1188; `make wpt` — 9570/9824 subtests
  in 190 files, 254 failing as listed; `make diff-trees` — 1500/1500, 0
  differ; `make reftests` — 502 pairs from 808 pages, 333 agree, 169 disagree,
  0 ungraded; `make security-websocket` — 66 checks, 0 failures; `make
  diff-selectors` — 18/18 controls, 5542 questions, 0 disagree. Every one of
  them exits 0.
- `main` moved on to `112d2156` (three merges, no file under `src/` or
  `include/` among them) and was merged in. All ten gates were run again on
  that merge, with the same numbers, and the two suites pass on it.
- `main` moved again, to `0c8089e4` (#875, which changes
  `src/js/DomStyleBindings.cpp` at lines 6347 and 6732, far from this phase's
  65 and 5176-5260), and was merged in. All ten gates were run a third time
  on that merge — `make test` now 858 engine test suites, the rest with the
  same numbers — the two suites pass, and so does the sanitizer suite.
- `python3 tools/ci/check_docs.py --base origin/main` and
  `python3 tools/ci/check_suites.py`: 0 failures.
- `make -j2 asan-suite SUITE=tests/suites/876-a-not-or-a-name-in-a-container-query-is-read.cpp`:
  PASSED, exit 0 — the sanitizer build of the engine, the same 58 cases in
  both readers.

## 5. What is still open

- **A feature of the block size is not evaluated, even on a `container-type:
  size` container.** No reader here has the container's block size, so such a
  feature is one "this engine cannot evaluate", and the condition it is in is
  unknown: `@container (min-height: 100px)` does not apply in a `size`
  container of 500px by 500px, where the standard says it does, and neither
  does `@container (min-width: 400px) or (min-height: 100px)` there. On an
  `inline-size` container the answer is the standard's. Row "A feature of the
  block size in a container query is not evaluated, even on a `size`
  container" (`docs/tasks/876-a-block-size-feature-in-a-container-query.md`).
- **Style queries and scroll-state queries** are unknown, as they were.
- **`em` and `rem` in a condition** are read against 16px, not against the
  query container's computed `font-size` (§6.1), and `var()` in a condition
  makes the condition unknown rather than being substituted.
- **The `container` shorthand** is read as Phase 845 read it: `name / type`,
  and without a `/` a type alone, where the standard reads `container: side`
  as a name. Where one block declares both `container-name` and `container`,
  both readers take the longhand whichever was declared last.
- **The container's size and names come from Phase 845's fast path**: the
  declared `width` of an element whose inline style or an author rule naming
  its id sets it. The content box, percentages, layout, `!important` and
  layers are not consulted, so a container whose width is not a plain length
  is unknown. Names in a shadow tree are not looked for.
