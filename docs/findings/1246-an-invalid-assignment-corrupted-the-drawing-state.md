# Finding 1246: an invalid canvas assignment corrupted the drawing state

Canvas 2D's `fillStyle`, `strokeStyle`, `lineWidth` and
`globalCompositeOperation` setters are IDL attributes with a set of values each
takes, and §4.12.5.1 says what an assignment outside that set does: nothing.
The attribute keeps what it had. Here it did not:

- `fillStyle` and `strokeStyle` ran `Color::parse`, which cannot fail — it
  answers black for a string it does not understand — so `x.fillStyle =
  'bogus'` put **opaque black** into the renderer's paint. The property read
  back the offending text, which hid the corruption until something drew.
- `lineWidth` stored whatever it was given, so `0`, a negative number, `NaN`
  and `Infinity` became the width, and the stroking code then had a width it
  could not draw with.
- `globalCompositeOperation` stored the name as written. The pixel compositor
  fell back to `source-over` for a name it did not know, so the paint and the
  property disagreed.

The state is what `save()` and `restore()` copy, so the corruption travelled:
phase 1209's mirror synchronizer, written to stop the own mirrors reading
values the browser never had, had to *refuse* to copy such state — it could
not repair it, and a `save()` taken after an invalid assignment saved the
corrupt value.

Phase 1246 makes each assignment ask first, and the invalid one returns
handled-but-unchanged: the colour, the gradient or pattern that was set, the
width and the mode all stay as they were, and the object's own mirror is not
written either. `CssColor::parse` decides whether a string is a colour,
`std::isfinite(width) && width > 0` whether a width is one, and
`CanvasRenderingContext2D::is_composite_operation_name` whether a name is a
compositing mode. See the phase for what Chromium 158 answers.
