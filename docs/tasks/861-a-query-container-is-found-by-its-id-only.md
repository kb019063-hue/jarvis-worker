# Layout and paint find a query container by its id or its `style` attribute only, and `getComputedStyle` reads a container query another way

**Still open.** Since Phase 845 (#845, Heron) a container rule is read
twice, by the cascade that layout and paint use (`src/css/StyleResolver.cpp`)
and by the one behind `getComputedStyle` (`src/js/DomStyleBindings.cpp`),
and the two do not read the same. Measured on 6 December 2026 by the
landing session, on `main` with #845 merged; the rule is
`@container (min-width: 400px) { #a { color: rgb(1,2,3) } }` unless the row
says another, the container is 500px wide, and `#a` is a `div` in it:

| the container, or the query | painted | `getComputedStyle` | a browser |
| :--- | :--- | :--- | :--- |
| `#c { container-type: inline-size; width: 500px }` | `#010203` | `rgb(1, 2, 3)` | both |
| the same in `style=""` | `#010203` | `rgb(1, 2, 3)` | both |
| `.c { … }`, `div.c { … }` | `#222222`: not applied | `rgb(1, 2, 3)` | both |
| `section { … }` | not applied | `rgb(1, 2, 3)` | both |
| `(width > 450px)`, `(width >= 450px)`, `(400px <= width <= 600px)` | `#010203` | `rgb(0, 0, 0)`: not applied | both |
| `#c { container: side / inline-size; width: 500px }` | `#010203` | not applied | both |
| a width in percent, or `auto` | not applied | not applied | both |

Nothing here is drawn worse than before Phase 845, when no container rule
was applied: a container named by a class is drawn as it was. But a script
is told of a colour that is not on the page, or the other way round.

Why the first: `query_container_inline_size` asks `fast_container_type` and
`fast_width_px`, which look through the rules for one whose selector has
the element's id (and at its `style` attribute), and do not resolve the
ancestor's style. That is how a nest of fourteen `div`s came down from more
than twenty seconds (#820) to 0.01 s, and it is why a class, a type selector
or any other way of naming the container finds nothing. The write-up of
Phase 845 still says that each ancestor is resolved with `resolve_style`.

How it was seen:

```
printf '<!doctype html><style>.c{container-type:inline-size;width:500px} @container (min-width: 400px) { #a { color: rgb(1,2,3) } }</style><div class=c><div id=a>a</div></div>' > /tmp/cq.html
printf 'console.log(getComputedStyle(document.getElementById("a")).color)' > /tmp/cq.js
build/litebird --dump-paint /tmp/cq.html                 # "a" Color: #222222
build/litebird --run-script /tmp/cq.js /tmp/cq.html      # rgb(1, 2, 3)
```

## Files

`src/css/StyleResolver.cpp` (`fast_container_type`, `fast_width_px`,
`query_container_inline_size`: the container's own computed style, kept so
that a nest stays fast), `src/js/DomStyleBindings.cpp` (the range syntax and
the `container` shorthand, which the first reader has), one suite that asks
both readers the same pages.

## Described in

CSS Containment 3 §3 (`container-type`, `container`) and §4; Phase 845 and
its finding; the line of 6 December in #845.
