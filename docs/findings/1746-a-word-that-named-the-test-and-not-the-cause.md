# Finding 1746: one listing word, four rules that had nothing to do with each other

`dom/events/Event-dispatch-click.html`, its `.tentative` sibling and
`Event-dispatch-single-activation-behavior.html` held 28 subtests listed under
`form-activation-on-dispatched-click`, and the README row for the word described all of them as
one absent behaviour: "A dispatched `click` does not run a control's activation behaviour". The
description was written from the file names, which is the cheapest way to be wrong about a
listing, because the file names are what the *test* is about and not what the *engine* is missing.

Take the rows at their own messages and they sort into four unrelated rules:

| rows | what the row actually said | what was missing |
| ---: | :--- | :--- |
| 6 | `disabled checkbox should be checked from dispatchEvent(new MouseEvent("click"))`, and the same shape canceled | DOM's dispatch has no step that reads `disabled` |
| 2 | a checkbox or radio whose `type` a listener changed, then the event canceled | the cancellation read the *current* type, not the type the click was made against |
| 11 | `When clicking child <DETAILS><SUMMARY>… of parent …, only child should be activated` | toggling `<details>` changed the attribute and queued no `toggle` event |
| 9 | `When clicking child <FORM>… of parent <FORM>…`, plus the two `<a href="javascript:…">` cases | a form's `submit` and `reset` were delivered to an ancestor form, and a `javascript:` address was never run |

The dispatch gate was a fifth thing that turned out to be nothing: the engine reached activation
for a click only when `state.field("button")` was set, which reads like "only for a mouse event
the shell made". It is not that test. `MouseEvent`'s fields are filled with their defaults when
the event is made, so a page's `new MouseEvent("click")` carries a `button` and reached the
behaviour all along. The gate agreed with the rule by accident, and an agreement by accident is
worth replacing anyway — DOM keys the legacy activation behaviour on the event being a
`MouseEvent` or `PointerEvent`, so that is what the code says now. Had it stayed, the day a
`click` event arrives without the field — a `createEvent` path, a realm that fills defaults
differently — would silently stop activating.

## The one rule the listing had right was the one the standard does not write

`disabled` appears twice in this area, in two different places, and the tests separate them
cleanly:

- **HTML filters the firing, not the dispatch.** "A user agent should not fire a `click` event
  at a form control that is disabled" is a rule about the *user agent* making an event, and
  `Element.prototype.click()` carries the same early return for a form control. So
  `input.click()` on a disabled checkbox checks nothing, and the engine already had that.
- **DOM's dispatch algorithm has no such step.** A page that writes
  `input.dispatchEvent(new MouseEvent("click"))` is not the user agent, and the checkbox ends up
  checked. `before_click` had folded both readings into one `is_disabled` bail, which is why the
  two "…should be checked from dispatchEvent…" rows and their two canceled siblings were in the
  bucket at all.

The cancellation is the same distinction seen from the other side: a *disabled* control that is
clicked by dispatch must still give its change back when the event is canceled — the two rules
are one, "the attribute does not appear in dispatch".

There is a third disabled check, and it belongs in neither of those places: HTML's activation
behaviour for a submit button says the button must not be disabled *when the activation runs*.
A listener may disable it between the pre-click steps and the activation, and
"submit button should not activate if the event listener disables it" is that case. So the check
moved from `before_click`, where it had been applied to everything, into the submit and reset
branch of `after_click`, where it is applied to the controls that submit anything.

## Where the standard is silent, the shared test is the only witness

Two of the four rules have no clause to cite, and saying so is the point of writing them down.

**A form inside a form.** HTML says plainly "A form element must not possibly be nested within a
form element", and then defines what happens when the DOM contains one anyway: nothing. The
engine fires the inner form's `submit` with `bubbles: true`, so the outer form — an ancestor,
with its own `onsubmit` content attribute — is on the event path and answers. Sixteen of the
single-activation file's rows build exactly this shape. The file expects one activation, not two,
and it is a test browsers share, so the engine now treats a form that is *not* the one the event
was fired at as not a listener for it: the event still reaches the body, the document and the
window, which is how delegated submit handlers work in every engine and which the suite holds in
its own sentence. That is the narrowest rule the evidence supports. It is not the standard's
words, and if a future reading of HTML settles the nested case differently this is the line to
change.

The rule is keyed on the interface (`SubmitEvent`, `ResetEvent`) and not on the event's `type`, so
a page's own `new Event("submit")` is untouched, and it is *not* keyed on cancellation — which is
how the same rows split: `onsubmit="…; return false"` cancels, `onreset="…"` does not, and a rule
about cancellation would have left the eight reset pairs failing.

**`javascript:` links.** The engine had no top-level navigation at all: `navigate()` hands every
non-fragment target to the iframe loader and returns, which is why eight of the nine `<a>`
activation rows in these files pass while the one that wants a `javascript:` URL to *run* did not.
Half of HTML's "navigate to a `javascript:` URL" is now there — the address is percent-decoded and
run as a classic script in the document that holds the link, nothing about the document changes —
and half is not: a script whose value is a string is meant to become the new document, and this
engine has no top-level browsing context to write it into. The row that needed the first half
passes; the second half is named in the phase rather than quietly left out.
