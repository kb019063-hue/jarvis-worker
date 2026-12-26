# Finding 1440: an event listener's options are converted before its callback is looked at

`tests/wpt/dom/events/passive-by-default.html` opens with a subtest called
"addEventListener doesn't support the passive option". Read as prose it says the
opposite of what it means: it is a support probe, and it expects
`addEventListener` to *not* support `passive` —

```js
test(() => {
  const et = new EventTarget();
  let called = false;
  et.addEventListener('test1', () => { called = true; }, {passive: true});
  et.addEventListener('test2', null, {get passive() { called = true; }});
  assert_true(called, 'addEventListener doesn\'t support the passive option');
}, 'addEventListener doesn\'t support the passive option');
```

The engine failed it, and the reason was not the passive rule. It was the second
line: a `null` callback with an options object that has a `passive` getter.
`addEventListener` in `src/js/DomEventBindings.cpp` began with

```cpp
if (callback.is_nullish()) return undefined();
```

so the dictionary was never converted and the getter never ran. Four subtests
across three files asked the same question that way — `passive-by-default.html`,
`EventListenerOptions-capture.html` ("Supports capture option", same shape on
`document`), and `AddEventListenerOptions-signal.any.js`, which asserts that
`{signal: null}` throws even with a null listener — and none of them are about
passive behaviour at all. They are about the order of operations in a binding:
WebIDL converts the arguments of the entry point before the algorithm of the
interface runs, and DOM's "prepare an event listener" algorithm reads the
dictionary's `signal` after that. A callback that is `null` stops the
*registration*, never the *conversion*.

The fix is to move the conversion above the early return, and to move the
`signal` check with it, so that a bad `signal` throws whatever the callback turns
out to be. `removeEventListener` gains the same treatment but reads only
`capture`: `EventListenerOptions` is a dictionary of that one member, and DOM's
removal algorithm compares on it alone — `passive` and `once` belong to
`AddEventListenerOptions` and do not participate. `EventListenerOptions-capture.html`
checks precisely this asymmetry, which is why `capture` is the member its getter
names.

The finding generalizes past this family. A `// META: global=` page that probes
for support with a getter in an options dictionary is testing the binding's
argument conversion, not the feature; when such a probe fails on an engine whose
method starts with a fast path for an empty callback, the fast path is the bug.
Two of the three fixes this phase shipped came from reading a failing subtest's
name as the *question it was actually asking*: "addEventListener doesn't support
the passive option" is a question about whether a getter ran.

The other rule the same family found is narrower and older — DOM's
default-passive list is the `Window`, the `Document`, the root element and the
body element, for `wheel`, `mousewheel`, `touchstart` and `touchmove` only, and
the engine had been applying it by event type to every target, which made an
`HTMLElement`'s `touchmove` listener uncancelable by accident. See
[`../phases/1440-the-dom-events-family-is-vendored-run-and-measured.md`](../phases/1440-the-dom-events-family-is-vendored-run-and-measured.md).
