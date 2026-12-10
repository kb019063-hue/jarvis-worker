# Finding 1020 — The datalist was bound and never asked

`ea8d709c` (2026-11-13, "DOM bindings: form controls, validation, FormData,
activation behaviour, focus; not linked yet") wrote the form controls' DOM
bindings into `src/js/DomFormBindings.cpp`, and among them the two halves of a
`datalist`: `HTMLDataListElement.options` — a live `HTMLCollection` of the
datalist's descendant `option` elements — and `HTMLInputElement.list`, the
first element of the document with the `list` attribute's id when that element
is a `datalist`, and null otherwise (`setup_datalist`, and the `list` getter
of the input members). The forms lane asked the form machine, the lists of a
`select`, the sanitisers (Phase 992) — **and never a `datalist`**, though the
task row's open list named it ("Still open: … `datalist` …"). The code was
written and measured by nothing.

## What asking them found

Seven questions (`tools/computed/forms_corpus.py`, the block at the end of
`READS`; `tests/suites/1020-a-datalist-has-its-options.cpp`), asked 368 times
at seed 1 over 200 cases. **Every answer was graded — jsdom 31.0.0 and
Chromium 158 agreeing — and the engine gave both references' answer on every
one.** Nothing was wrong; what had been missing was the asking. What the
graded answers hold (each line is what the engine and both references
answer):

- `options` is a **live** `HTMLCollection`: `1->2 1` across an append and a
  removal, and an option made without attributes has the empty value;
- an option **under a span** is still a descendant option and is in the
  collection — `2 direct deep`, document order, the direct one first;
- the fields a suggestion reads are `label`, `value`, `text`, `disabled`; a
  bare `<option>` has an empty label and an empty value (`L v x false [] []`);
- `input.list` is the datalist (`true dlR true`, the last `true` being
  `instanceof HTMLDataListElement`), and it is null three ways, asked as three
  questions so they cannot cover each other: a missing id, an id naming a
  `div`, and no attribute at all (`null null null`);
- the IDL attribute is **readonly**: `i.list = 5` is swallowed and the
  property still answers the datalist (`true [object HTMLDataListElement]`),
  the three implementations alike.

## The one thing asking found: a probe must own its ids

The first draft of the `list` questions shared `id="d"`. A case samples ten
to fourteen read questions into one page, and when two of these ran together
`get_element_by_id('d')` answered in **tree order** — the second question read
the first question's datalist, and `i.list === d` came back `false` with
`i.list` still a datalist. The three implementations agreed even on that (the
code is the same, so the artifact is deterministic), which is precisely why
agreement alone does not make a probe honest. A forced three-way run of the
block — all seven questions on one page — showed the shape before the lane
ever ran it. Each question owns its own ids now (`dlR`, `dlW`, `elE`), and
the corpus docstring states the rule beside the one for controls and forms.

## What is left of the row

`input[type=file]` (`FileList` and its questions), the `formdata` event (jsdom
may not fire it — if the references split, it is excluded like the `color`
rule), and `validationMessage` text, which a browser owns the wording of and
no lane can grade.
