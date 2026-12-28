# The color-only fallback discarded the image

**Finding 934.** Phase 910 taught the computed longhand read to expand a stored
`background` shorthand, and stopped later `background-color` declarations from
rewriting its stored text. To preserve the former behavior of the shorthand
read, `background_color_overrides` compared the stored and winning colors and
returned only the winning `background-color` when they differed. Thus
`background: url(x.png) red; background-color: blue` had a correct computed
image and color longhand but lost the image when read as `background`.

The 15 stylesheet cases in `tools/computed/background_override_probe.py` show
that Chromium 158 and jsdom 31 both preserve the color and image, but disagree
on exact serialization, including URL resolution. A full Chromium-style answer
can be composed from the already-resolved longhands for supported single layers;
Phase 934 does that and retains the old path when it cannot safely compose one.
The guard matters: the existing expander rejects comma-separated layers and does
not normalize gradients or keyword positions into Chromium's computed form.

Phase: `docs/phases/934-computed-background-after-a-color-override.md`.
Task: `docs/tasks/910-a-background-read-after-a-later-colour-shows-only-the-colour.md`.
