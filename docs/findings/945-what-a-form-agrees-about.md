# Finding 945 — what a form agrees about

Status: **closed — nothing to fix**, and the fourth lane in a row to say so. The
lane is Phase 945's (`docs/phases/945-a-forms-state-its-validity-and-its-data.md`):
200 pages, **4,389 answers graded, 0 excluded, 0 disagreements, 0 unanswered, 0
refusals**, over 30 question shapes about a form's state machine.

jsdom 31.0.0 and Chromium 158.0.0 agree on every graded answer, and this engine
agrees with both.

## What agrees

- **A control's value has three layers**: `value` (what the user or the script set),
  `defaultValue` (the attribute) and the dirty flag that decides which of them
  `form.reset()` restores. `value = 'changed'` then `reset()` gives back the
  attribute; `checked = false` then `reset()` gives back `defaultChecked`; a
  `setAttribute('value', …)` after `value = …` moves the default and not the value.
- **`type` is a state machine of its own**: `text → checkbox → text` keeps the value
  and drops `checked`, and each type brings its own sanitiser — `type=number` turns
  `'abc'` into `value ''` with `badInput` true and `valueAsNumber` NaN, and `'99'`
  into `rangeOverflow`.
- **Validity is a set of flags**, not a verdict: `valueMissing` from `required`,
  `typeMismatch` from `type=email`, `badInput`/`stepMismatch`/`rangeOverflow`/
  `rangeUnderflow` from `type=number`, `customError` from `setCustomValidity`, and
  `checkValidity()` is false exactly when one of the flags a *validatable* control
  raises is set. A control in a disabled `fieldset` has `willValidate` false and
  raises nothing, while `matches(':disabled')` is true; `form.noValidate` makes
  `checkValidity()` true without clearing any control's flags.
- **Lists are live**: `form.elements` grows when a control is appended, its order is
  tree order, it is reached by index, by name and by `namedItem` (which answers
  `null` for a name that is not there), a name shared by two radios gives a
  `RadioNodeList` with a `length`, and `select.options` and
  `select.selectedOptions` are live in the same way.
- **`<select>`**: `value` is the first selected option's value, `selectedIndex` is
  the first selected index (or -1), `multiple` selects several and `selectedOptions`
  lists them in tree order, and assigning `value` that is not an option's value
  clears the selection.
- **Association**: an input with a `form` attribute points at the form with that id
  and appears in its `elements`; `<label>` reaches its control through `control`,
  whether the control is named by `for` or wrapped; `<output>` has a `value`, a
  `type` of `output`, an empty `htmlFor`, and does not validate.
- **`FormData`**: built from a form it walks the tree in order and collects name and
  value for the successful controls, is unaffected by controls outside the form, and
  built by hand it keeps several values for one name (`append`), replaces them all
  (`set`) and removes them (`delete`), with `getAll`/`get`/`has` agreeing about it.
- **Submission**: `requestSubmit(button)` fires `submit`, a listener's
  `preventDefault()` cancels it, and `requestSubmit()` with no submit button answers
  `undefined` rather than throwing.
- **`stepUp()`** moves a number control by its step — `5 → 7 → 9` with `step="2"` —
  and the selection range is readable and settable on a text control.

## The two exclusions

Two questions the two references answer differently, and the lane does not grade:
`selectionDirection` (jsdom always `none`, Blink `forward` after
`setSelectionRange`) and `input[type=image].willValidate` (jsdom `true`, Blink
`false`, and the HTML standard is on Blink's side — an image button submits
coordinates, it is not a validatable control).

## Four clean lanes, 17,636 answers

881 (the walkers), 913 (the objects a tree hands out), 925 (a dispatch) and this.
The DOM surfaces a page's script leans on are the same in this engine as in two
independent implementations, answer for answer.

The project's defects live in the **cascade and the serialiser**, in the
**strictness of a refusal**, and in **missing methods**. A twelfth object model is
a floor; the next lane that wants rows should aim at one of those three.

## Rows

None. Nothing here is fixed or opened.
