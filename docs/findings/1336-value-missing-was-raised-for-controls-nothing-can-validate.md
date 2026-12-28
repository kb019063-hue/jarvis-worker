# Finding 1336 — valueMissing was raised for controls nothing can validate

Phase 1336 asked row 15's three families of the forms lane. The file-input
questions and the canceled-`formdata` questions found nothing wrong: at seed 1
over 200 cases every graded answer agrees. The validity questions found one
real disagreement, and this is it.

## What was wrong

`validity()` in `src/dom/FormState.cpp` set `value_missing` from `required`
and an empty value without asking whether the control can be validated at
all. `will_validate()` already answered `false` for a disabled control, a
readonly one and a control under a disabled fieldset — and
`validationMessage` and `checkValidity()` both consulted it — but the flag
itself did not, so the engine's `validity` object contradicted its own
`willValidate`:

```
input.required = true; input.disabled = true;
input.validity.valueMissing   // engine: true   Chromium, jsdom: false
input.validity.valid          // engine: false  Chromium, jsdom: true
input.validationMessage       // all three: ''
```

A blanket gate on `will_validate()` would have over-corrected: both
references raise `valueMissing` for a disabled checkbox, radio, file and
select, and for a required text input inside a `<datalist>` (whose
`willValidate` is `false`). The recorded rule, from probes run against all
three implementations:

| control | Chromium 158 | jsdom 31 | engine (before) | engine (after) |
|---|---|---|---|---|
| text, `required`, disabled | false | false | **true** | false |
| text, `required`, readonly | false | false | **true** | false |
| textarea, `required`, disabled | false | false | **true** | false |
| textarea, `required`, readonly | false | false | **true** | false |
| text in disabled fieldset | false | false | **true** | false |
| textarea in disabled fieldset | false | false | **true** | false |
| checkbox, `required`, disabled | true | true | true | true |
| radio group, `required`, disabled | true | true | true | true |
| file, `required`, disabled | true | true | true | true |
| select, `required`, disabled | true | true | true | true |
| text in `<datalist>`, `required` | true | true | true | true |
| disabled + `setCustomValidity` | valueMissing false, customError true, valid false, message `''` | same | valueMissing **true** | same as references |
| enabled text, `required`, empty | true | true | true | true |

So the gate is `disabled || readonly`, in the Value-mode input branch and
the textarea branch only. The fix is those two lines; `customError` stays
ungated (both references raise it on a disabled control), and the
`checkbox`/`radio`/`file`/`select` branches are untouched.

## The formdata event, recorded

jsdom fires no `formdata` event at all, so the lane can only grade the
canceled path (`formdata-fires`, `formdata-invalid`, `formdata-novalidate`
— all three implementations agree there). The firing path is recorded from
Chromium 158 in `tests/suites/1336-formdata-event-fires-on-a-real-submission.cpp`,
where the engine matches every answer:

- `requestSubmit()` uncanceled: `submit` then `formdata`, content
  `a=x|b=y`, `formData instanceof FormData`, and `FormDataEvent` carries
  **no** `submitter` property (`'submitter' in e` is false);
- the submit event's `submitter` is the button;
- the entry list is the clone handed to every listener — `append` in the
  first listener is visible to the second;
- an empty form still fires with an empty entry list;
- `method = "dialog"` fires `submit` and not `formdata`;
- listener registration order does not reorder the events: `submit` fires
  first whatever order they were added in.

## validationMessage wording

The lane's `vm-message-*` questions are excluded by design: jsdom answers
`[Constraints not satisfied]` where Chromium answers its own browser-owned
text. A direct probe (engine versus Chromium, jsdom's sentence irrelevant
to a browser-owned string):

| case | Chromium 158 | engine |
|---|---|---|
| required, empty | `Please fill out this field.` | same |
| email `bad` | `Please include an '@' in the email address. 'bad' is missing an '@'.` | `Please enter a value of the right kind.` |
| pattern | `Please match the requested format.` | same |
| `setCustomValidity('nope')` | `nope` | same |
| maxlength, non-empty | `''` | `''` |

The engine matches on four of five; the email message is the one string
that belongs to neither reference. Chromium's version quotes the offending
value, so adopting it is a wording change with a per-value test, left open.

## How it was verified

- `make diff-forms`: 200 cases, 4,830 graded, 159 excluded, **0
  disagreements**, 0 unanswered, 0 refusals.
- `make suite SUITE=tests/suites/1336-value-missing-gates-on-disabled-and-readonly.cpp`:
  red with the fix reverted (assertion at line 55), `1 suite(s) passed`
  with it.
- `make suite SUITE=tests/suites/1336-formdata-event-fires-on-a-real-submission.cpp`:
  `1 suite(s) passed`.
- `make -j2 test`: all 1,171 suites passed; `check_suites.py` ok;
  `check_docs.py --base origin/main` 0 failures.

**Still open** (of row 15): the email `validationMessage` text (Chromium's
dynamic sentence against the engine's fixed one), jsdom's missing `formdata`
event (the five firing questions could rejoin the lane when it gains one),
and jsdom's `willValidate` on a readonly checkbox (jsdom `true`, Chromium
and the engine `false`, no question asks it yet).
