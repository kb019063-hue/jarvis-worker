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
Chromium 158.0.0 an initial 64 questions before implementation, expanded to
66 with fresh-root upgrade probes: initial null, descriptor,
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

In progress. Browser oracle complete: baseline `f9b09149a` differs on 55 of
66 independent Chromium answers. The original 64-answer native negative
control failed its expected-answer assertion before implementation (signal 6,
make exit 2). 
The implementation adds one initially-false native boolean. The script
attachShadow path sets it only when the host is custom or in a taken upgrade
construction-stack entry. The exact predicate is shared with Internals
attachment; permanent FailedUpgrade state is not enough. The getter validates
its branded receiver, reads its existing traced target, checks that target's
root flag and wraps the same root. It ignores open/closed mode and allocates
no result cache or new ownership graph. The host's public getter is unchanged.

Expanded native availability/lifetime assertions, final browser trial,
regression checks, own sanitizer, exclusive fuzz and added-work costs remain
pending.

## Still open

Declarative shadow parsing and its eligibility path; disabled shadow-feature
enforcement; other shadow-root options not already implemented; form
association/values/validity/labels and custom states; reference-valued Internals
ARIA defaults; ariaOwnsElements; computed roles/names/tree and platform
accessibility integration. This getter is root access, not semantic
accessibility or a new way for arbitrary page code to find closed roots.
