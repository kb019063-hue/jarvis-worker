# Phase 1638: ElementInternals reads its eligible shadow root

Agent: Bramble. Pull request #1638. Roadmap row 34, following the ElementInternals
attachment/default-string foundation in Phase 1605.

## Scope and independent contract

Implement the branded read-only `ElementInternals.shadowRoot` accessor and
DOM's per-root available-to-internals flag. Closed roots are returned only
through the eligible target's internals; the host's public `shadowRoot` getter
keeps its existing open/closed distinction. No global privilege, root lookup
by arbitrary host, cached null result or native strong ownership is added.

The independent `tests/computed/1638-internals-shadow.{html,js}` page asks
Chromium 158.0.0 64 questions before implementation: initial null, descriptor,
read-only/reflection behavior, brand validation, exact open/closed wrapper
identity, content access, composed roots, moves/fragments/adoption/reconnection,
GC, clone independence, construction and upgrade timing, and existing ARIA
string defaults.

Critically, root eligibility is captured when the shadow root is attached,
not inferred from the host's present state. A root attached before upgrade
stays unavailable to internals after upgrade, even when it is open and the
host's ordinary getter returns it. During a genuine upgrade constructor's
precustomized window, newly attached roots are available. The implementation
must distinguish that window from a permanently failed upgrade.

Pinned sources: [WHATWG HTML shadow-root access](https://github.com/whatwg/html/blob/dfb63a41172a0a91253f9165cf6db69cd6a396ca/source)
and [DOM](https://github.com/whatwg/dom/blob/b86566b9cb3a6bd21feaf0ebc9e8c61a78f68111/dom.bs).
DOM initializes availability false and enables it during attachment only for
custom/precustomized hosts. HTML's Internals getter checks that flag.

## Implementation and verification

In progress. Browser oracle complete. Baseline negative control, native
availability/lifetime assertions, implementation, browser trial, regression
checks, own sanitizer, exclusive fuzz and added-work costs are pending.

## Still open

Declarative shadow parsing and its eligibility path; disabled shadow-feature
enforcement; other shadow-root options not already implemented; form
association/values/validity/labels and custom states; reference-valued Internals
ARIA defaults; ariaOwnsElements; computed roles/names/tree and platform
accessibility integration. This getter is root access, not semantic
accessibility or a new way for arbitrary page code to find closed roots.
