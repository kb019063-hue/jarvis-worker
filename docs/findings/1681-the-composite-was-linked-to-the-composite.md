# The composite was linked to the composite

**Finding 1681.** `AbortSignal.any()` gave a signal that put an abort algorithm
on the signals a page handed it. DOM §3.3 builds a **dependent signal**: the
composite is added to the origin's list of dependents, and "signal abort" aborts
that list itself. The two shapes look alike until more than one signal is
involved, and then they disagree in the order a page sees:

```js
var c = new AbortController(), s = [c.signal];
s.push(AbortSignal.any([c.signal]));
s.push(AbortSignal.any([c.signal]));
s.push(AbortSignal.any([s[0]]));
s.push(AbortSignal.any([s[1]]));
s.forEach((x, i) => x.addEventListener('abort', () => out += i));
c.abort();                     // Chromium 158: 01234; here: 41230
```

`4` came first because the composite of a composite ran inside `1`'s abort
algorithms and fired there, and `1` fired before `0` because this engine ran a
signal's abort algorithms before the signal's own `abort` event. Finding 1616
had already walked both halves and shown that fixing either alone leaves the
subtest failing.

Three things the measurement settled that the spec text leaves to be read
carefully:

- **The mark comes before every event.** A listener on the origin must find
  every composite made from it already `aborted` — including one made *inside*
  that listener from a sibling (`late=true`), which is why the closure is marked
  in one pass and fired in a second. Firing as the closure is walked gets the
  order right and the marks wrong; marking lazily gets the marks right and the
  order wrong.
- **The origin fires first, then its dependents in creation order**, and a
  dependent's own dependents (there are none once composites are flattened)
  would come after it. A two-pass walk is the only shape that gives both
  `01234` and `s1=true s2=true late=true`.
- **Flattening is what keeps them siblings.** `any([any([s])])` holds `s` in its
  `sources`, so the second composite is a dependent of `s` and not of the first,
  and both fire in creation order. Without it the tree would be a chain and the
  order would be `abc` only by accident of creation.

The wider lesson: an algorithm list and a list of dependents are not
interchangeable, because one is run by the thing it is attached to and the
other is a graph edge that the abort walks. A page can see the difference with
nothing but listeners and an order string, and WPT already had the page.
