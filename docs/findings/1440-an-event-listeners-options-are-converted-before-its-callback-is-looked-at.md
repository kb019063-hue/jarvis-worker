# Finding 1440: an event listener's options are converted before its callback is looked at

`tests/wpt/dom/events/AddEventListenerOptions-passive.any.js` opens with a
subtest called "Supports passive option on addEventListener only", and the name
reads backwards the way these probes always do —

```js
test(function() {
  var supportsPassive = false;
  var query_options = {
    get passive() { supportsPassive = true; return false; },
    get dummy() { assert_unreached("dummy value getter invoked"); return false; }
  };

  const et = new EventTarget();
  et.addEventListener('test_event', null, query_options);
  assert_true(supportsPassive, "addEventListener doesn't support the passive option");

  supportsPassive = false;
  et.removeEventListener('test_event', null, query_options);
  assert_false(supportsPassive, "removeEventListener supports the passive option when it should not");
}, "Supports passive option on addEventListener only");
```

The engine failed it, and the reason was not the passive rule. It was the second
line: a `null` callback with an options object holding a `passive` getter.
`addEventListener` in `src/js/DomEventBindings.cpp` began with

```cpp
if (callback.is_nullish()) return undefined();
```

so the dictionary was never converted and the getter never ran. Three files ask
the same question that way — this one, `EventListenerOptions-capture.html`
("Supports capture option", the same shape on `document`, and the same question
of `removeEventListener` in the other direction), and
`AddEventListenerOptions-signal.any.js`, which asserts that
`{signal: null}` throws with a real listener *and* with a `null` one — and none
of the three is about passive behaviour. They are about the order of operations
in a binding: WebIDL converts the arguments of the entry point before the
algorithm of the interface runs, and DOM's "prepare an event listener" algorithm
reads the dictionary's `signal` after that. A callback that is `null` stops the
*registration*, never the *conversion*.

So the conversion moved above the early return, and the `signal` check with it,
so a bad `signal` throws whatever the callback turns out to be. **Not above the
callback's own conversion, though**: WebIDL converts Argument 1 before Argument 2,
so `addEventListener("x", 123, options)` throws for the primitive listener with
not one getter read. `main` and Chromium 158.0.0 both answer `TypeError|opts=`
there, and the first cut of this fix answered `TypeError|opts=capture,once,passive`
— found on 27 December by Virel's holdout trial of this pull request (66
`EventTarget` lines against Chromium), which is the only way a rule like this
turns up, since no WPT page in the family asks it. The order in the binding is
therefore: the callback's type, the dictionary, the `signal`, and only then the
early return for a callback that is `null`. Two details the same tests pin down:

- The dictionary is read member by member — `capture`, `once`, `passive` in
  `AddEventListenerOptions`' own order — and no other key. That is what the
  `dummy` getter's `assert_unreached` is for, and why the engine walks a fixed
  list of names rather than the object's own properties.
- `removeEventListener` reads `capture` and nothing else. `EventListenerOptions`
  is a dictionary of that one member, and DOM's removal algorithm compares on it
  alone: `passive` and `once` belong to `AddEventListenerOptions` and do not
  participate. The probe above asserts exactly that asymmetry, which is why its
  second half wants the `passive` getter *not* to run.

`passive` also gained the second half of its rule, which the same vendored family
found: the dictionary's `boolean? passive = null` means an explicit
`undefined` is the member being absent, so the default still applies, while
`{passive: false}` is the member written and must be honoured. The engine had no
way to tell the two apart, so `ListenerOptions` now carries `passive_explicit`.

The finding generalizes past this family. A page that probes for support with a
getter in an options dictionary is testing the binding's argument conversion, not
the feature. When such a probe fails on an engine whose method opens with a fast
path for an empty callback, the fast path is the bug — and the subtest's name is
the question it is actually asking: "addEventListener doesn't support the passive
option" asks whether a getter ran.

The rule the same family found about *which targets* are passive by default is
narrower and older: DOM's default-passive list is the `Window`, the `Document`,
the root element and the body element, for `wheel`, `mousewheel`, `touchstart`
and `touchmove` only. The engine had been applying it by event type to every
target, which made an `HTMLElement`'s `touchmove` listener uncancelable by
accident and left a `wheel` listener on `document` cancellable. See
[`../phases/1440-the-dom-events-family-is-vendored-run-and-measured.md`](../phases/1440-the-dom-events-family-is-vendored-run-and-measured.md).
