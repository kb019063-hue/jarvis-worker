# The sentence named neither the operation nor its interface, and a
# dispatched `ports` was a plain array

Found on 16 December 2026, taking up the items the row of task 1076 left
open ("`require_args`'s sentence for a missing argument is the engine's,
not the browser's", "Illegal invocation here names the interface it
wanted", "the message event a worker dispatches makes its own plain
array"). Every method of the DOM bindings shares one sentence-writer and
one brand-check thrower, so the wrongness was uniform and one function
deep at each end.

**A missing argument said the engine's own shape.** `require_args` wrote
`Failed to execute 'MessageEvent.initMessageEvent': 1 argument required,
but only 0 present.` — the interface folded into the operation's name
with a dot, and the same `Failed to execute` line for a constructor, where
Chromium 158 says `Failed to construct 'File': 2 arguments required, but
only 0 present.` The browser's sentence names three things and the
engine's named one (measured in the browser, every form):

| a call that misses | Chromium 158 |
| --- | --- |
| `new MessageEvent('m').initMessageEvent()` | `Failed to execute 'initMessageEvent' on 'MessageEvent': 1 argument required, but only 0 present.` |
| `document.addEventListener('x')` | `Failed to execute 'addEventListener' on 'EventTarget': 2 arguments required, but only 1 present.` |
| `atob()` | `Failed to execute 'atob' on 'Window': 1 argument required, but only 0 present.` |
| `new File()` | `Failed to construct 'File': 2 arguments required, but only 0 present.` |

And the interface is the receiver's, not the file's: `querySelectorAll`
misses as `on 'Document'` at a document, `on 'Element'` at an element and
`on 'DocumentFragment'` at a fragment or a shadow root;
`setCustomValidity` names `HTMLInputElement`, `HTMLTextAreaElement`,
`HTMLButtonElement` or `HTMLSelectElement` as the element is. A method's
sentence therefore carries its interface at the call site (a dotted
`Interface.method`), and a bare name is a constructor that says `Failed
to construct` — the one function formats both.

**`Illegal invocation` named the interface on top.** The brand check threw
`Illegal invocation: the receiver is not a valid instance of Event` where
Chromium says the two words `Illegal invocation` and nothing more, for
every interface's every method. One thrower; the callers keep the
interface they check, which is not part of the sentence.

**A dispatched `ports` was a plain array.** The event a worker's
`postMessage` dispatches at the page is built field by field in
`Worker.cpp`, and its `ports` was `JsValue::make_array({})` — writable,
extensible, and not the `FrozenArray<MessagePort>` every other door to a
`MessageEvent` builds since Phase 1076 (`frozen_ports`, which sat in
`DomEventBindings.cpp`'s anonymous namespace and had to be exported for
the second file). On Chromium 158 the eleven readings of that array are
the same frozen line as of a constructor's: `isFrozen true`, `push` and
an index write each throw, `ownNames length`.

The two sentences and the array are one finding because they were found
on one page of measurements and share the cause: the dispatch wrote what
the engine happens to call things where the browser's words and shapes
are the contract the suites grade against.
