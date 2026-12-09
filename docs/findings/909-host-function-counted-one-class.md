# `:host()` counted one class, where the standard counts its argument too

**Finding 909.** CSS Shadow 1 §3.1 gives `:host(arg)` the specificity of a
pseudo-class plus that of its argument. The engine's static specificity
(`SimpleSelector::specificity()`, which every cascade sort reads) counted the
pseudo-class and ignored the argument. So `:host(.a)` (0,1,0) tied with `:host`
(0,1,0), and the later rule of the two painted whichever order they were
written in, which is wrong for `:host(.a)` against `:host`.

## Context before specificity

Once the argument counts, a shadow `:host(#h.k)` outranks a document's normal
`#h`, which the standard forbids: CSS Scoping 1 §3.3 orders the tree contexts
before specificity. The first version of this fix let the specificity win, and
the Lander's probe (2026-12-08) found it. The sort now compares the context
first.

## Why the pseudo-element path was right and the rest was not

Phase 799 made the pseudo-element cascade read the argument's specificity from
the argument itself (`specificity_of` in `src/css/StyleResolver.cpp`), so
`:host(.a)::before` was right. The ordinary cascade has no such function: it
sorts on the static count, and the parser had deliberately kept `:host()` out of
the dynamic-specificity path. So the fix had to go into the static count, where
the parser can store the argument's specificity once, and the pseudo-element
path had to stop adding the argument a second time.

## The oracle

Chromium 158 and jsdom 31 agree that `:host(.a)` beats `:host` in either order,
which is the task row's measurement. The four rows of the suite are the
standard's counts, worked out from §3.1, not read from either engine.

## What is still open

The row's two other defects: `getComputedStyle(host)` does not see the shadow
root's rules, and a `:host` rule in the document's own sheet is dropped.
