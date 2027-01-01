# Phase 1746 — a click the page made is a click the engine answers

`ROADMAP.md` wave 7 row 37, "The rest of web-platform-tests is vendored and run family by
family". [Phase 1625](1625-a-window-api-that-takes-a-url-parses-it-before-it-refuses.md) took the
big half of `url/` out of the listing; the biggest piece of `dom/events` left that was a *rule*
rather than a missing subsystem was 28 rows under
[`form-activation-on-dispatched-click`](../findings/1746-a-word-that-named-the-test-and-not-the-cause.md),
spread over `Event-dispatch-click.html` (7), its `.tentative` sibling (2) and
`Event-dispatch-single-activation-behavior.html` (19). They are gone: on the head that lands the
family reads **644 of 868** and the listing has **nine** words for what remains — this phase took
one of the ten its base carried, and Phase 1766, which landed on `main` while this one was going,
took `shadow-retarget-related-target`.

## What was wrong, in the four places it was wrong

**One — the `disabled` attribute stood in front of dispatch.** `before_click`
(`src/js/DomFormBindings.cpp`) began by clearing its own target when the element was disabled.
That is the wrong copy of a real rule: HTML asks the *user agent* not to fire a click at a
disabled form control, and `Element.prototype.click()` (`src/js/DomHtmlBindings.cpp`) has that
early return, so `input.click()` on a disabled checkbox has always done nothing here. But DOM's
dispatch algorithm has no such step, and a page writing
`input.dispatchEvent(new MouseEvent("click"))` is not the user agent — the checkbox ends up
checked, and the same for a radio, and the change still has to be given back if the event is
canceled. Four rows.

**Two — the cancellation read the element as it was afterwards.** A listener may write
`checkbox.type = "date"` and `preventDefault()`; the engine's `after_click` recomputed
`forms::input_type(target)` at that moment, so the type that had been clicked was gone and the
restoration never ran. `Activation` now carries `legacy_type`, recorded where the pre-click steps
run, and both the cancellation and the post-click `input`/`change` pair use it. For a radio the
restoration sets *both* halves — the member that held the check, and the clicked element back to
what it was — because a morphed radio has left its group, and checking its former group-mate no
longer unchecks it. Two rows of `Event-dispatch-click.tentative.html`.

**Three — a `<details>` that toggles said nothing.** The summary branch of `after_click` flipped
the `open` attribute and stopped. HTML queues an element task on the DOM manipulation task source
to fire a `toggle` ToggleEvent with `oldState` and `newState`, and the engine already had that
shape for popovers (`src/js/DomHtmlBindings.cpp`), so it is the same call here. The activation
behaviour of a click is *single*: only the first element on the path with an activation behaviour
runs, and `Event-dispatch-single-activation-behavior.html` counts which ones did — eleven rows of
`When clicking child <DETAILS><SUMMARY>… of parent …` were the details element never appearing in
the list.

**Four — a form spoke for the form it was inside.** `submit` and `reset` bubble, so an outer
`<form>` with its own `onsubmit`/`onreset` answered for a submission that belonged to the inner
one. HTML forbids nesting forms ("A form element must not possibly be nested within a form
element") and does not say what happens when the DOM has one anyway; the shared test builds
sixteen such pairs and expects one activation, so a form that is not the form the event was fired
at is now skipped on the way up, in both phases, keyed on the interface rather than the event's
`type` so a page's own `new Event("submit")` is untouched. The body, the document and the window
still receive the event — which is how delegated submit handlers work, and the suite says so.
Eight rows, and `reset_form` now fires a `ResetEvent` (HTML's own interface, added to the registry
beside `SubmitEvent`) because that is what the rule needs to recognise it: a rule about
*cancellation* would have covered the submit pairs, whose handler returns false, and left the
reset pairs, whose handler does not.

Along the way the gate itself moved onto the rule DOM writes: dispatch reached activation only for
a click whose event carried a `button` field, which every `MouseEvent` has by default, so the test
was agreeing with the standard by accident. It now asks for the interface (`MouseEvent` or
`PointerEvent`), which is the brand `EventState::iface` was introduced for in finding 1076.

And a `javascript:` address on a link runs: `navigate()` decodes the address's body and hands it
to the document's own script runner, changing nothing about the document. The half this engine
still cannot do — a script whose value is a string replaces the document — needs a top-level
browsing context it does not have, and is named below rather than left implied.

## Measured

| check | result |
| :-- | :-- |
| the three files | `Event-dispatch-click.html` **33/33**, `Event-dispatch-click.tentative.html` 6/6, `Event-dispatch-single-activation-behavior.html` **132/132** |
| `dom/events` | **644 of 868** in 179 files, **224** listed in 218 rows, 0 unlisted — eleven words on this phase's base, nine on the head that lands |
| `make wpt` | **20,355 of 20,855** in 521 files, **500** listed in **494** rows, 0 unlisted; `WPT_FLOOR` 20,328 → 20,355 |
| the listing | 28 lines out, none added, none renamed; `form-activation-on-dispatched-click` is retired |
| `tests/suites/1746-…cpp` | 13 readings; with the four engine files back at `main` it stops at its `disabled` sentence |
| the other families | css 255, domparsing 7, url 5, encoding/streams/fetch 0 — unchanged, counted by `--filter` |
| the corpora | JS 1,203/1,203; DOM 678/678; URL 1,188/1,188; XML 1,718/1,718; random trees 6,000/6,000 equal to corrected parse5 (`make diff-trees`); `run_wpt.py --self-test` 42/42; `check_srcs` 145 sources 0 problems |

The total fell by one, 20,856 to 20,855 (and the family with it, 869 to 868): `Event-dispatch-click.html` had a `(harness)` row
beside its 27 real subtests, an error the harness reported because the page went wrong, and the run
no longer reports it.

## What is left, and what this phase did not do

- **`javascript:` links, the other half.** HTML's "navigate to a `javascript:` URL" makes a string
  result into a new document ("create a document for JavaScript content"). There is no top-level
  browsing context here to create it in, so the value is read and dropped.
- **`beforetoggle` on `<details>`.** The standard fires it for popovers and dialogs; a details
  element's open state change fires `toggle` only, which is what was needed and done.
- **The remaining nine words of `dom/events`** are mostly absent machinery rather than rules: 78
  rows want a scroll that fires `scrollend`, 61 want a `testdriver` input channel this runner has
  no half of, 49 want scroll-linked animation timelines, and 12 are the fully-active listeners
  that open pull request #1515 already holds. `window-event-semantics` (6),
  `cross-realm-handle-event` (5) and `incumbent-global-across-frames` (4) are the three that read
  like rules, and are the next thing worth a number here.
- **A `glob:` that may now be narrow.** Four of the family's lines are patterns rather than names,
  because a page whose first `promise_test` never settles leaves its neighbours unnamed; one of
  them covered `Event-dispatch-on-disabled-elements.html`, whose failures are a different word and
  unchanged here.
