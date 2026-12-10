# A form's state, its validity and its data, by three implementations

**A form's state, its validity and its data** since Phase 945 ([phase](docs/phases/945-a-forms-state-its-validity-and-its-data.md), [finding](docs/findings/945-what-a-form-agrees-about.md)): the eleventh differential here, and the first about the machine with the most state in the DOM. A control's `value` against its `defaultValue` and the dirty flag `reset()` decides by; `type` changed under a live control, with each type's sanitiser; validity as a set of flags (`valueMissing`, `typeMismatch`, `badInput`, `stepMismatch`, `rangeOverflow`, `rangeUnderflow`, `customError`) against `checkValidity()` on the control and on the form; `willValidate` and a disabled `fieldset`; `noValidate`; `<select>` single and multiple with `options` and `selectedOptions`; radio groups and `RadioNodeList`; `label.control`; `<output>`; `stepUp` and `setSelectionRange`; `elements` live, in tree order, reached by index, name and `namedItem`; an input associated by its `form` attribute; `requestSubmit` and the `submit` event; and `FormData` read off a form and built by hand.

200 pages, ten to fourteen questions each from 30, **every question building its own form from one template**, so no question can see another's dirty flag, a reset another ran, or a fieldset another disabled. The run is **4,389 answers graded, 0 excluded, 0 disagreements**: the fourth lane in a row with nothing to fix, and the ledger is empty on purpose — a floor under the state machine behind every control.

**Excluded, not asked:** `selectionDirection` (jsdom `none`, Blink `forward`) and `input[type=image].willValidate` (jsdom `true`, Blink `false`).

**Still open:** `input[type=file]`, the `formdata` event, and `validationMessage` text (a browser owns its wording).

**The date/time/color sanitisers are measured since Phase 992** ([phase](../phases/992-the-value-sanitisers-are-asked.md), [finding](../findings/992-the-sanitisers-were-written-and-never-asked.md)): eleven questions ask the value sanitisers of `date`, `time`, `datetime-local`, `month`, `week` and `color` on controls of their own. 530 graded answers, all three agreeing, none lost; nothing was wrong in the engine, only unasked. The two `color` questions are excluded (122 answers): the references split — jsdom 31.0.0 takes a simple color only, Chromium 158 parses a CSS color (`red` → `#ff0000`, `#abc` → `#aabbcc`) — so the color rule is ungradeable until a third oracle decides it, and the engine keeps jsdom's answer as it stands.

**A `datalist` is measured since Phase 1020** ([phase](../phases/1020-a-datalist-has-its-options-and-an-inputs-list-is-its-datalist.md), [finding](../findings/1020-the-datalist-was-bound-and-never-asked.md)): seven questions ask `HTMLDataListElement.options` and an input's `list` — the collection's liveness, a descendant option under a span, the option fields a suggestion reads, the three nulls of a missing or wrong id, and the readonly write. 368 graded answers, all three agreeing, none excluded; nothing was wrong in the engine, only unasked — the bindings have existed since `ea8d709c` (2026-11-13). Each question owns its own ids now: two questions sharing one made the second read the first one's datalist (`get_element_by_id` answers tree order), which the forced three-way run caught before the lane ran.

## Files

`tools/computed/forms_corpus.py`, `tools/computed/diff_forms.py`, `tests/computed/forms-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

HTML §4.10 (`form`, `input`, `select`, `textarea`, `output`), §4.10.20 (constraint validation), §4.10.21 (`FormData` and submission), DOM §4.2.10.3 (`HTMLFormControlsCollection`), `docs/phases/945-a-forms-state-its-validity-and-its-data.md`

## Note

`make diff-forms` is the lane against its (empty) ledger; `python3 tools/computed/diff_forms.py --verbose` prints every graded answer with the question that produced it. The corpus is 200 cases at seed 1, every question owns a form, and `grading.vacuous()` fails the run on a question that is the same exception in all three implementations.
