# Finding 1525: a handler forwarded to the window still needs the element it was written on

An event handler has two halves that are easy to collapse into one: the **value** a script
assigns, and the **program text** that a content attribute supplies. HTML keeps them apart
and then pulls them together differently for one pair of elements: for a `<body>` or a
`<frameset>`, the handler's value lives on the Window while the attribute that supplies it
lives on the element. The engine had the first half and assumed the second: forwarding a
body element's `on…` to the window was implemented as *also* moving where the attribute is
looked for, from the element to `document.body`.

That assumption is only harmless while "the element" and "`document.body`" are the same
object. They are not:

- `document.createElement("body")` — which is what `Body-FrameSet-Event-Handlers.html`
  measures, twenty-four rows of it, and what any page does when it assembles markup before
  adopting it;
- a `<body>` element of another document, e.g. a template's content or
  `document.implementation.createHTMLDocument()`, where the two are different objects in
  different realms: the element's attribute write went out to *this* window's store, and the
  element's own read found no source at all.

So the lesson is about where a forwarded handler keeps its state. Forward the *value* to the
window, and you must still remember **which element's attribute the value came from** —
because "the document's body" is a different answer from "the body element I was writing",
and it is the second one that the standard is about.

The record cannot be a plain pointer, either. The element is script-collectable: nothing in
the DOM keeps a detached `<body>` alive once the page drops it, and a handler slot on the
window outlives it. The record is therefore weak and dropped on the read that finds it dead,
with the document's own body falling back into place — which is also the right answer, since
a body element nobody holds any more has stopped being anyone's source.

And it must be *per attribute*, not one element per store: a page can write `onload` on one
body element and `onfocus` on another, and each handler has its own source. `attribute_owner`
is keyed by the event type for exactly that reason, and a removal clears only the entry whose
element matches, so a second element losing its attribute does not silently restore the
document's body under a handler that was never its business.

## Why the compile stayed lazy, and the registration did not

An attribute write has two effects that can be timed apart: the object gains a handler of that
type, and the handler gains a function. The write does the first at once
(`ensure_handler_listener`), because a page is entitled to write `<body onload=…>` and see it
run on the window's `load` without having read `window.onload` first — the old code remembered
nothing about the element, so nothing it wrote on one could run at all.

The second stays lazy. This engine reports a handler whose program does not parse from
`compile_handler`, at the point of the read; compiling inside the attribute setter would move
that report into `setAttribute`, which prints an uncaught error where today it is silent until
something asks for the handler. Recording the element and compiling on demand keeps the error
where the rest of the family's handler code puts it, costs one weak entry per handler type, and
is what the test measures anyway: it writes the attribute, then reads `typeof element.onblur`.

## What the phase leaves open

The window half of a body element's `WindowEventHandlers` already works — write `onmessage`
on a body element and `window.onmessage` becomes a function — but this engine's
`HTMLBodyElement` and `HTMLFrameSetElement` do not carry that mixin, so `body.onmessage` is
not a property at all. That is a membership gap, not a forwarding one, and a row of
`docs/tasks/1440-the-rest-of-wpt-is-vendored-and-run-family-by-family.md`.
