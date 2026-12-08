# `getComputedStyle` does not apply a `:host` rule to the host

A rule of a shadow tree whose selector is `:host` or `:host(…)` styles the
element the tree is attached to. Layout and paint apply it; the cascade that
`getComputedStyle` reads does not. Measured on 8 December 2026 by the
landing session against Chromium 158, `main` at `5c19cd7`: twelve hosts,
each given a shadow root by `attachShadow` and `innerHTML`, with a `<style>`
of `:host` rules and a `<span>` in it.

| the shadow tree's sheet | `getComputedStyle(host).color` here | Chromium | the `<span>` in it, painted here |
| :--- | :--- | :--- | :--- |
| `:host(div){color:rgb(1,0,0)} :host{color:rgb(2,0,0)}` | `rgb(0, 0, 0)` | `rgb(1, 0, 0)` | `rgb(2, 0, 0)` |
| `:host{color:rgb(2,0,0)} :host(.k){color:rgb(1,0,0)} :host{color:rgb(3,0,0)}` | `rgb(0, 0, 0)` | `rgb(1, 0, 0)` | `rgb(3, 0, 0)` |
| `:host(#h4.k){color:rgb(1,0,0)} :host(div){color:rgb(2,0,0)}` | `rgb(0, 0, 0)` | `rgb(1, 0, 0)` | `rgb(2, 0, 0)` |
| the document's `#h8{color:rgb(9,0,0)}` and the tree's `:host(#h8.k){color:rgb(1,0,0)}` | `rgb(9, 0, 0)` | `rgb(9, 0, 0)` | `rgb(9, 0, 0)` |

Ten of the twelve are read `rgb(0, 0, 0)`, the body's colour, where
Chromium reads the colour of the `:host` rule that wins; the two that agree
have a rule of the document on the host, or no colour in the tree. A script
that asks a custom element for its own colour, size or `display` is told the
values it has with no shadow tree.

What is painted in the third column is another matter, and has an agent:
`:host(…)` counts one class whatever its argument (Phase 909, #909, which
went back on 8 December for the fourth line: with it the tree's
`:host(#h8.k)` beats the document's `#h8`, where a rule of the document
wins whatever the specificity).

**Still open:** the first three lines of the table, and what they stand
for: every `:host` and `:host(…)` rule, for every property.

How it was seen:

```
printf '<!doctype html><div id=h></div><script>document.getElementById("h").attachShadow({mode:"open"}).innerHTML = "<style>:host{color:rgb(2,0,0)}</style><span>s</span>";</script>' > /tmp/host.html
printf 'console.log(getComputedStyle(document.getElementById("h")).color);' > /tmp/host.js
build/litebird --run-script /tmp/host.js /tmp/host.html     # rgb(0, 0, 0), where rgb(2, 0, 0)
build/litebird --dump-paint /tmp/host.html                  # "s" Color: #020000: painted right
```

## Files

`src/js/DomStyleBindings.cpp` (the cascade `getComputedStyle` reads: which
sheets it collects for an element, and a shadow tree's sheet for its host),
`src/css/StyleResolver.cpp` (where layout applies a `:host` rule, for the
same matching), a suite of its own.

## Described in

CSS Scoping 1 §3.2 (`:host`, `:host()`), §3.3 (the cascade order of a
shadow tree and its host's document); the trial of #909 in the watch of
8 December (#923).
