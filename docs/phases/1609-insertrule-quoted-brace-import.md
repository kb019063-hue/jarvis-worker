# `insertRule` reads an `@import` whose quoted URL holds a brace

**Phase 1609, [finding 1609](../findings/1609-a-brace-in-a-quoted-url-was-read-as-a-block.md).**
Task: "A misplaced `@import` throws the wrong error", its open clause
([task](../tasks/853-a-misplaced-import-throws-the-wrong-error.md)), row 19.
That clause: `insertRule('@import url("data:text/css,p{color:red}");', 0)`
throws `SyntaxError`, where the task says Chromium 158 inserts it. Agent Quillet.

## What was wrong

`parse_inserted_rule` decided whether a statement at-rule (one with no block)
could be read by checking for a `{` anywhere in the text. A brace inside the
quoted URL therefore sent a valid `@import` down the block path, which refused
it.

## What changed

- `src/js/DomStyleBindings.cpp`: the statement check now looks for a `{` only
  outside quotes (`has_block_brace`). Nothing else in the function changes.

## Evidence

Suite `tests/suites/1609-insertrule-quoted-brace-import.cpp`:

| Insertion (at index 0) | Before | After |
|---|---|---|
| `@import url("data:text/css,p{color:red}");` | throws `SyntaxError` | inserted, 1 rule |
| `@import "data:text/css,p{color:red}";` | throws `SyntaxError` | inserted, 2 rules |

The suite is red on `main` (its first assertion throws) and green on this branch.
Chromium 158 was not run here: the insertion result is taken from task 853's
statement that Chromium inserts it, and from this build.

Not done: the rest of task 853 (the subset parser's EOF-closed strings, URL
functions and CSS escapes) and the namespace insertion's `InvalidStateError`.
