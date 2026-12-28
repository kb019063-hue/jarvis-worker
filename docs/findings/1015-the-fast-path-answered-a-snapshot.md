# The iterator asked the binding; the fast path answered a snapshot

`js_iterate` (and `iterate_with_method`, and array destructuring's
`IterationCursor`) take a shortcut for a built-in iterable: when the value is
an array, and the `@@iterator` found on it is the function object this realm
installed, and `%ArrayIteratorPrototype%.next` is still the one install()
wrote, the walk reads `length` and each index off the value directly instead
of running the protocol. That is worth a great deal — the protocol allocates a
result object per step — and it is sound for every array, because the array
iterator's step is `Get(O, ToString(index))` and `js_array_get` is that read.

It is not sound for a mapped `arguments` object, which passes every one of
those tests:

- `make_arguments_object` builds it with `make_array`, so `is_array()` is
  true and it has dense elements;
- §10.4.4.7 gives it the *same* function object as
  `%Array.prototype.values%`, so the installed-method test is true;
- `next` is on `%ArrayIteratorPrototype%`, where nobody had replaced it.

But a mapped object's place is not its element. Phase 950 made the two one
binding — `object → name → JsEnvironment::binding` — and the element vector is
the value the place held when the call was entered, kept because it is what
`Object.keys`, the dense read path and enumeration use. `MappedArguments::get`
is what makes a **name** read answer the binding; the shortcut never asks a
name. So the loop and the object disagreed about what `arguments[1]` is:

```
(function (a, b) {
    for (var v of arguments) { log(v); if (v === 1) b = 9; }
})(1, 2)
    Node v22.22.3:  1, 9
    here:           1, 2
```

`b = 9` is the same write as `arguments[1] = 9` — `set` mirrors it into the
binding and, where the place has been unmapped to a table entry, into that
too — but never into `array_elements`, because the mapping exists precisely
to stop the element being the place. The step after the write therefore saw
the entry-time `2`.

The protocol has no such problem, and needed no change:
`MappedArguments::get` answers the binding for a mapped index, and the
unmapped case falls through to the element. That is why the fix is a refusal
and not a repair — `reads_places_directly` says no for an
`ObjectClass::Arguments` that carries a `MappedArguments` exotic, and the walk
takes the long way round, which is the answer.

Two things the predicate deliberately does not do:

- **An unmapped `arguments` object keeps the fast path.** A strict function's
  arguments, and a sloppy function's with non-simple parameters, have no
  exotic and no mapping — their places *are* their elements — so nothing is
  wrong there and nothing changes. `[...arguments]` in a strict function is
  still read off the vector, and the suite pins that line.
- **A plain array is not affected**, including one whose `@@iterator` a script
  replaced: that array failed the identity test before this and still does.
  Two controls in the suite are exactly those lines.

How it was found: `make`-free, by running test262's
`language/statements/for-of` over the binary — 854 of 868 passed, and three
of the fourteen failures were `arguments-mapped-aliasing`,
`arguments-mapped-mutation` and `arguments-unmapped-mutation`. The first was
this defect; the other two are the `length` defect the task file records as
still open.

## The suite

`tests/suites/1015-a-mapped-arguments-is-walked-by-its-iterator.cpp`, thirteen
assertions against Node v22.22.3: the write through the parameter and through
the place, the write after the first step, `[...arguments]` and
`Array.from(arguments)`, the unmapped lines in both modes, and the two array
controls. Reverting the patch fails it at its first assertion, which was run
(the suite against `main`'s `JsOps.cpp` aborts at line 31).
