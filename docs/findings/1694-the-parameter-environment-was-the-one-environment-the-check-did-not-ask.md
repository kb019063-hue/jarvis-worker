# Finding 1694: the parameter environment was the one environment the check did not ask

Finding 1694, from Phase 1694.

## What was wrong

`EvalDeclarationInstantiation` refused a sloppy direct eval's
declaration by walking the environments strictly between the eval's
lexical environment and its variable environment and refusing any
that held the name. For an eval in a parameter initializer of an
ordinary function, that walk asks exactly one environment — the
parameter environment — and in this engine's model that environment
never holds an `arguments` binding: the `arguments` object is bound
in the enclosing function environment, and only when the parser saw
the body use the name. So the one environment the standard's rule is
about was the one environment structurally guaranteed to answer no,
and `eval("var arguments")` in a default parameter declared the name
in the variable environment instead of throwing.

## Where it came from

The standard's model (§10.2.11) has one function environment; the
parameter environment is a child created for a non-simple parameter
list, and the function's `arguments` object binding is created in
that lineage before the initializers run — which is why reading
`arguments` inside an initializer yields the arguments object in
every engine. This engine splits the frame into a variable
environment, a parameter environment and a body variable environment
(row 93's chaining), and binds the `arguments` object in the outer
one. The split is invisible everywhere except an eval that asks
*which* environment it is running in — and the instantiation walk,
written against the split, asked the environments between its two
ends, never the lexical environment's own identity.

## Why it survived

Every neighbouring shape throws for a different, already-present
reason: a parameter named `arguments` is held by the parameter
environment the walk does ask; a lexical `arguments` between eval
and variable environment is caught the same way; strict eval text
never reaches instantiation, `var arguments` being a parse-time
SyntaxError there. The async templates in the same directory even
looked green: their promise fulfilled, so the rejection handler
holding the assertion never ran and the harness reported success.
Only a generated case that puts the eval in a default parameter of a
synchronous-flavoured function — plain, generator, async generator
or method — distinguishes the environments, and there are 88 of them
in one directory outside the graded set.
