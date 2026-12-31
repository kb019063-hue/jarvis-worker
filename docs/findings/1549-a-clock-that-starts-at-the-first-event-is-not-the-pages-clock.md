# Finding 1549: a clock that starts at the page's first event is not the page's clock

`Event.timeStamp` and `performance.now()` are the same kind of number. Both are a
`DOMHighResTimeStamp`: milliseconds since the *time origin* of the relevant global object,
carrying fractions. A standard that spells two readings the same type, and that says of one
of them "the time at which the event was created", is describing **one clock with two
doors** — and the only way a page can tell that is to read one door and then the other,
which is exactly what `Event-timestamp-high-resolution.html` does:

```js
let before = performance.now();
let e = new MouseEvent('test');
let after = performance.now();
assert_greater_than_equal(e.timeStamp, before);
assert_less_than_equal(e.timeStamp, after);
```

This engine had two clocks, and the interesting part is not that they were different lengths
apart — it is *when each of them was started*.

- The interpreter started one. When a script began, it took `EventLoop::now()` as
  `time_origin`, built a plain object with a `now` that subtracted it, and handed that object
  to the page as `performance`.
- The event bindings started the other one **lazily**: `EventsPart` holds an `origin` field
  that is filled when the part is first reached, and the part is first reached by the first
  event the page makes.

So a page that sat idle for two milliseconds and then constructed an event got
`performance.now() == 2.1` and `event.timeStamp == 0.00004`. Neither reading is wrong about
*elapsed* time — each is measured from its own start — but the two numbers cannot be
compared, and a page comparing them is not comparing a time to a time, it is comparing two
different "zero"s. The test's four subtests failed on all four event types, and the same
absence took two more files with it, because a plain object is not an `EventTarget` and so
`performance.dispatchEvent` and a `wheel` listener on it have nowhere to live.

The general lesson is about lazily-initialised state that holds an *instant*. A cache or a
counter can be created on first use and nothing is lost; a **time origin cannot**, because
"first use" is a fact about the page's order of operations rather than about the page. The
fix is not to make `timeStamp` read the interpreter's origin — the interpreter is one of
several callers, and an iframe has its own — but to make the realm's origin be taken when
the realm's page starts, once, and to make every timestamp of the platform read through that
one place. Two lines of arithmetic and one call at startup did that; the interface was the
rest.

A second, smaller thing sits in the same function. `Event-timestamp-safe-resolution.html`
constructs a thousand events, keeps every non-zero difference, and takes the greatest common
divisor:

```js
const minResolution = estimateMinimumResolution(samples);
assert_greater_than_equal(minResolution, 5);
```

It is not asking whether the clock is fast. It is asking whether the clock is *coarse on
purpose*, because a timestamp a page can read is an input to a measurement the page can make,
and the platform agrees to hand out only multiples of 5 microseconds. The engine's clock had
whatever the operating system's nanoseconds happened to be, so the deltas came out as 3 µs,
4 µs, 7 µs, and their divisor was 1. Rounding **down** — never to the nearest — is what makes
that grid safe: it keeps the clock monotonic, which is what the first half of this finding
needed in the first place. Two requirements, one `std::floor`, and the two tests that
measure them both pass.
