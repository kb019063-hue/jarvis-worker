# Phase 925 — a dispatch, its three phases and its listeners, by three implementations

Nine differentials so far asked what a thing **is** or what it **computes to** — a
declaration's used value (806), a `CSSStyleDeclaration` written by a script (814),
a `style` attribute's text (847), a stylesheet's rules (853), a `Range` (859), the
walkers (881), a `Selection` (894), and the objects a tree hands out (913). This
one asks where an implementation's **order** is its answer: `dispatchEvent`.

One case is a page of ten three-deep hosts (`#h0 > #h0m > #h0b`), a button outside
them, two canaries and a programme of ten to fourteen questions drawn from 28.
**Every question owns an element and an event type**, so a listener one question
registers is on a type no other question dispatches and no question can see what
another did.

## The lane's own hazard, and the wrapper that closes it

A listener that throws is **reported to the page as an uncaught error and does not
propagate out of `dispatchEvent`**. A question whose listener throws therefore
answers `''` — and `''` agrees with itself in all three implementations, which is
exactly vacuous agreement with a different cause from Phase 860's. Found in the
probe, where eight questions of twenty-five answered nothing in both references.

Two rules close it, and both are the lane's contribution to how a differential is
built:

- **every listener body is wrapped**, and a throw is pushed into the journal as
  `!Name:message` rather than vanishing;
- **every journal starts with `start`**, so an empty log cannot be mistaken for an
  answer, and `grading.vacuous()` runs here as it does in the other nine lanes.

[Finding 925](../findings/925-what-a-dispatch-agrees-on.md) records the result:
**4,448 answers graded, 0 excluded, 0 disagreements.**

## The probe

25 questions on one page: jsdom 31.0.0 and Chromium 158.0.0 agreed on all of them,
and every answer is a real one:

| question | both references |
| :--- | :--- |
| capture, target, bubble on a three-deep chain | `oc1,mc1,b2,m3,o3` |
| a capture listener registered after a bubble one, at the target | `c,b` |
| `stopPropagation` at an ancestor | `m` — the target's own listeners ran first |
| `stopImmediatePropagation` at the target | `1` — the second listener never ran |
| `stopPropagation` with two listeners on one target | `1,2` — it does not silence them |
| `once`, dispatched twice | `a` — once |
| a listener removed during its own dispatch | `f,g`, then `g` |
| `preventDefault` on a cancelable event | `dispatchEvent` returns `false`, `defaultPrevented` true |
| the same, on a non-cancelable one | returns `true`, and `cancelable` is `false` |
| an event dispatched from inside its own dispatch | `!InvalidStateError` |
| `new Event('x')` | `false,false,false,false,0,null,false` |

## The run

```
make diff-events
200 cases, 4448 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals
ledger    0 line(s); 0 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

`make diff-events-mutation` puts an extra wrapper around one host's button on the
page the engine alone reads: 200 perturbed, the answer moved in 86, and the control
passes with the 114 silent ones counted — a question that never walks through that
host moves nothing, which is the fact.

## Three lanes in a row with nothing to fix

881 (walkers) and 913 (the objects a tree hands out) found nothing, and this finds
nothing. Together they are 13,247 answers about the DOM surfaces a page's own
script leans on hardest — walking, selecting, the collections behind every query,
and dispatch — and on all of them this engine answers what two independent
implementations answer.

That is a statement about the engine and about where to look next. The defects the
project has found live in three places, and ten lanes now say so: the **cascade and
the serialiser**, the **strictness of a refusal**, and **missing methods**. A lane
that wants to find something should aim there, or at a question where jsdom and
Blink *disagree*, which is where a third opinion is needed and no oracle exists
yet.

## What it is not

- No shadow DOM retargeting (`composedPath` beyond a shadow root, `event.composed`).
  jsdom and Chromium do not agree about shadow-boundary path construction, so the
  lane does not ask it.
- No `PageTransitionEvent`, `MessageEvent` or `ErrorEvent` construction beyond what
  `Event` and `CustomEvent` cover.
- No `event.timeStamp` (a clock reading), no `<body onload>`/inline handler
  attributes (the corpus writes every listener from script), and no `passive`
  scrolling behaviour, which needs a compositor.
- No touch, pointer, keyboard or click **synthesis**: nothing here is a user
  action, so every event is `isTrusted: false` and the default actions a page
  would trigger are not in the picture.

## Where it runs

`make diff-events`, `make diff-events-write`, `make diff-events-mutation`,
`make events-selftest`. CI's job — *CSS and DOM object models, against two
implementations* — runs all ten lanes: 2,000 pages, about three minutes.
