# Phase 945 — a form's state, its validity and its data, by three implementations

Ten differentials so far asked about the **style system** or the **tree**: what a
declaration computes to (806), a `CSSStyleDeclaration` a script writes (814), a
`style` attribute (847), a stylesheet's rules (853), a `Range` (859), the walkers
(881), a `Selection` (894), the objects a tree hands out (913) and a dispatch
(925). This one asks the machine with the most state in the DOM: a **form**.

A control has a `value` and a `defaultValue`, and a **dirty flag** that decides
which one wins after `form.reset()`; a `type` that can be changed under a live
control and keeps or drops its value; a validity that is not one flag but many
(`valueMissing`, `typeMismatch`, `badInput`, `stepMismatch`, `rangeOverflow`,
`rangeUnderflow`, `customError`), each raised by a different type's sanitiser; a
form that collects controls through `elements` (an `HTMLFormControlsCollection`
reached by index, by name and by `namedItem`), through `FormData`, and through
submission; and lists (`elements`, `options`, `selectedOptions`) that are **live**.

One case is a page with a pile and a template; **every question builds its own
form** from that template and appends it, so no question can see another's dirty
flag, a reset another ran, or a `fieldset` another disabled. That is the isolation
rule of Phases 913 and 925, one system over.

[Finding 945](../findings/945-what-a-form-agrees-about.md) records the result:
**4,389 answers graded, 0 excluded, 0 disagreements** — the fourth lane in a row
with nothing to fix.

## The probe

24 questions, then 20 harder ones: jsdom 31.0.0 and Chromium 158.0.0 agreed on 23
of 24 and on 19 of 20. What agrees:

| question | both references |
| :--- | :--- |
| `input[type=number] value="5" min="1" max="10" step="2"` | `5 5 true false` — value, `valueAsNumber`, `valid`, `stepMismatch` |
| the same, `value = '99'` | `rangeOverflow true`, `valid` false |
| the same, `value = 'abc'` | `value` `''`, `valueAsNumber` NaN, `badInput` true |
| `stepUp()` then `stepUp(2)` from 5 | `7`, then `9` |
| `input[type=email] value="bad"` | `typeMismatch true`, `checkValidity` false |
| `setCustomValidity('boom')` | `customError` true, `validationMessage` `boom`, and false after `''` |
| `reset()` after `value = 'changed'` and `checked = false` | `x`, `true` — the defaults win |
| `type = 'checkbox'` then `'text'` on a text control | value kept as `x`, then `x` |
| `<select multiple>` with two `selected` options | `value` `b`, `selectedIndex` 1, `selectedOptions` `bc` |
| `new FormData(form)` | `a=x|n=99|…|r=1|s=p|t=hi` — the tree order |
| a disabled `fieldset` | the control's `willValidate` false, `:disabled` true, the form still valid |

The two disagreements are shapes the lane excludes and the corpus does not ask:
`selectionDirection` (jsdom answers `none` where Blink answers `forward`) and
`input[type=image].willValidate` (jsdom `true`, Blink `false`).

## The run

```
make diff-forms
200 cases, 4389 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals
ledger    0 line(s); 0 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

`make diff-forms-mutation` moves the number control's value in the template from
`5` to `4` on the page the engine alone reads: 200 perturbed, the answer moved in
166, and the control passes with the 34 silent ones counted. That is the largest
share of moved answers of any lane here, which is what a lane about a state machine
should look like — the value is read by `valueAsNumber`, by `stepUp` and by the
validity flags at once.

## Four lanes in a row with nothing to fix

881, 913, 925 and this one. Together they are 17,636 answers about the DOM
surfaces a page's script leans on: walking, the collections behind every query,
dispatch, and the form state machine behind every control. This engine answers what
two independent implementations answer on all of them.

The search for defects belongs somewhere else, and eleven lanes now say where: the
**cascade and the serialiser**, the **strictness of a refusal**, and **missing
methods**. A differential on any of those three would find rows; a twelfth object
model would find a floor.

## What it is not

- No `input[type=file]` (`FileList` needs a file system a page does not have here),
  no `input[type=date|time|color]` value sanitisers beyond what the corpus asks, and
  no `datalist` suggestions.
- No submission over the network: `requestSubmit` and the `submit` event are asked,
  the navigation that would follow is not.
- No `validationMessage` text as an expectation (`customError` and the flags are
  asked, the sentence is not — a browser owns its wording).
- No `formdata` event, no `<input type=image>` coordinates, and no popover-style
  form-associated custom elements.

## Where it runs

`make diff-forms`, `make diff-forms-write`, `make diff-forms-mutation`,
`make forms-selftest`. CI's job — *CSS and DOM object models, against two
implementations* — runs all eleven lanes: 2,200 pages, about three minutes.
