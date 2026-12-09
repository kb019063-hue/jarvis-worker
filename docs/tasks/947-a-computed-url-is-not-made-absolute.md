# A computed `url()` is not made absolute, and a `cursor` with a `url()` computes to `auto`

Measured on 8 December 2026 by the landing session against Chromium 158,
`main` at `d0c8f7a`. The page has `<base href="http://example.test/dir/">`.

| the declaration | `getComputedStyle` here | Chromium |
| :--- | :--- | :--- |
| `background-image: url(a.png)` in a rule | `url(a.png)` | `url("http://example.test/dir/a.png")` |
| `list-style-image: url(l.png)` in a rule | `url(l.png)` | `url("http://example.test/dir/l.png")` |
| `border-image-source: url(b.png)` in a rule | `url(b.png)` | `url("http://example.test/dir/b.png")` |
| `background: url(../e.png)` in a `style` attribute | `url("../e.png")` | `url("http://example.test/e.png")` |
| `cursor: url(c.png), auto` in a rule | `auto` | `url("http://example.test/dir/c.png"), auto` |

`img.src` and `a.href` on the same page are absolute here, as there. The
value in a rule is also given back without its quotes. A script that takes
an image's address out of a computed style gets a relative one.

It was met in the trial of Phase 934, which makes the computed `background`
shorthand whole again after a later `background-color`; that page had to be
written with absolute addresses for the shorthand to be comparable at all.

**Done in Phase 963** (`docs/phases/963-computed-url-is-made-absolute.md`,
`docs/findings/963-a-computed-url-was-echoed-as-written.md`): all five lines
now read as Chromium 158 gives them, and a `cursor` with a `url()` and an
optional hot spot computes to its list.

**Still open:**

- A multi-layer `background` shorthand keeps its stored text, relative urls
  included: `background: url(x.png),url(y.png) red` reads back as written.
  Chromium gives the layered form with absolute urls.
- A `border-image` shorthand is not read back in full (see task 963).
