# The tree a rule comes from, after Phase 909: `:host-context()` is painted over the document's rule, an inline `!important` over the tree's, a host inside a shadow tree is not styled by its own tree, a `::slotted()` rule paints nothing, and `:host(.c) span` loses to `span`

Found by the landing session on 9 December 2026 on the page that tried #909
(`:host()` counts its argument, and the tree a rule comes from is asked
before its layer; Gannet). These are what that page leaves wrong, on `main`
at `a7a3bce` and with #909 alike: 34 of its 326 painted texts. In Chromium
158. The host is `<x-h id="h" class="c">`, given a shadow root by
`attachShadow({mode: 'open'})` whose `innerHTML` is a `<style>` and a
`<span>` (or a `<slot>`); what is compared is the colour the span's text
(or the slotted child's) is painted in (`build/litebird --dump-paint`)
with the colour Chromium computes for it. D is the document's colour, T
the tree's.

| the document | the tree's sheet | Chromium paints | here |
| :--- | :--- | :--- | :--- |
| `#h{color:D}`; also `#h{color:D !important}`, by the class, by `:where(.c)`, by the tag, in a layer with and without `!important`, and `style="color:D"` with and without `!important` (nine) | `:host-context(body){color:T}` | D | **T** |
| `style="color:D !important"` on the host | `:host{color:T !important}`; also `:host(.c)`, and `:host` in a layer (three) | T | **D** |
| nothing | `:host(.c) span{color:A} span{color:B}`, in either order; also against `:host span`, `.s span`, `.s.s.s`, `#sp`, `span span`, and with `!important` (ten of fourteen) | A | **B** (black in one) |
| nothing; the child is `<b class="b">` in a `<slot>` | `::slotted(b){color:T}`; also `::slotted(.b)`, `:host(.c) ::slotted(b)`, and with `!important` (four) | T | **black** |
| `b.b{color:D}`; also with `!important`, through an ancestor, in a layer (four) | `::slotted(b){color:T !important}` | T | **D** |

And a host that is itself inside a shadow tree: the outer tree's sheet has
a rule for it by its class, `.in{color:O}`, and its own tree's sheet a
`:host` rule, `color:I`.

| the outer tree's sheet | the inner tree's sheet | Chromium paints | here |
| :--- | :--- | :--- | :--- |
| `.in{color:O}` | `:host{color:I !important}` | I | **O** |
| `.in{color:O !important}` | `:host{color:I !important}` | I | **O** |
| nothing | `:host(.in){color:I}` | I | **black** |
| `:host{color:O}` (of the outer host) | `:host{color:I}` | I | **O** |

The four others of that kind (the outer rule should win, or there is no
inner rule) are painted as Chromium paints them, which is what a host that
takes nothing from its own tree's `:host` rules would also give.

What Phase 909 mended, and stands: a `:host` rule against the document's
rule for the host, normal and `!important`, in a layer and out of one, for
`:host`, `:host(.c)`, `:host(#h.c)`, `:host(tag)`, `:host(:where(.c))` and
`:host(*)`, and every ordered pair of eleven `:host` selectors in one tree.

**Still open:** `:host-context()` ranked as a rule of the tree, like
`:host`; the host's inline `!important` under the tree's `!important`; a
host inside a shadow tree styled by its own tree's `:host` rules;
`::slotted()` applied to the slotted child, under the document's normal
rule and over it with `!important`; and the specificity of `:host()` in a
compound that goes on to a descendant.
