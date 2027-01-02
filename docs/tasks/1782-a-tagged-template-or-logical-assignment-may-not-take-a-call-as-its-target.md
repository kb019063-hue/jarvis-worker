# A tagged template or logical assignment may not take a call as its target

**A call expression as an assignment target is a runtime
ReferenceError in sloppy code — evaluate the call, then throw —
except where the grammar forbids it outright: a tagged template is
never a target, and a logical assignment's target must be simple.**
Litebird's parser desugars every call-shaped target (`Call` and
`TaggedTemplate` alike) to the runtime throw, for every operator,
so the shapes Chromium 158 refuses at parse time run here instead.
Probed differentially: `f()`` = 1`, `o.f`` = 1` (parenthesized or
not), `f()`` += 1`, `++f()```, `f()``++`, `for (f()`` in o) {}`,
`f() &&= 1`, `o.f() ||= 1`, `f() ??= 1` are all SyntaxErrors there
and runtime ReferenceErrors here. `f() = 1`, `f() += 1`, `f() ^= 1`,
`++f()`, `for (f() in o) {}` are runtime ReferenceErrors in both —
the desugar is right for plain calls, and in strict code every one
of these shapes is already a SyntaxError here. Measured on the
pinned test262 (2e58f87d8350): the templateliteral cases of
`language/expressions/assignmenttargettype` (direct and
parenthesized, call-tagged and member-tagged) and the
`*-non-simple-lhs` cases of `language/expressions/logical-assignment`
fail — nine cases where the statement executes instead of the parse
refusing it. The `topropertykey-once` cases in the same directory
expect one conversion where Chromium performs two, exactly as here;
that family (Phase 586's deferral) is Chromium-matching and stays.

## Files

`src/js/JsParser.cpp` (the call-target desugar in `parse_assignment`,
`parse_unary`, `parse_postfix` and `parse_for_statement`)

## Described in

Phase 1782 / finding 1782; ECMA-262 §13.15.5 (early errors: logical
assignment requires a simple target; a tagged template's
AssignmentTargetType is invalid), §14.7.5 for the for-in/of head;
test262 `language/expressions/assignmenttargettype/*templateliteral*`
and `language/expressions/logical-assignment/*-non-simple-lhs*` at
the pinned commit.
