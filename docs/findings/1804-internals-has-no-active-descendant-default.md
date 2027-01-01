# Finding 1804: Internals has no element-valued active-descendant default

The existing Element active-descendant accessor resolves host attributes and
explicit references. Eligible ElementInternals objects instead provide string
defaults and shadow-root access, but have no `ariaActiveDescendantElement`
accessor. Assignment currently creates an ordinary expando rather than a
branded, typed default independent of the host's reflection.

Phase 1804 claims that single missing member. The independent browser/scope
oracle and implementation are in progress; no completed verification or
readiness is claimed. Arrays, forms, states, computed accessibility and
notifications remain separate work. See [the phase](../phases/1804-internals-active-descendant-default.md).
