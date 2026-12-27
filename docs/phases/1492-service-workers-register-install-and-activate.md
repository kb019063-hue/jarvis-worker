# Phase 1492: service workers register, install and activate

[Finding 1492](../findings/1492-a-page-that-named-its-service-worker-got-undefined.md).
What is left is [its task](../tasks/1368-service-workers-do-not-exist.md).

## What was wrong

`navigator.serviceWorker`, `ServiceWorker` and
`ServiceWorkerRegistration` were `undefined`: a page could ask for its
service worker and get nothing. `isSecureContext` also said no to
`http://127.0.0.1`, which the Secure Contexts standard calls trustworthy,
so a local development page could not have taken the secure-context APIs
even had they existed.

## What changed

- **`src/js/ServiceWorker.cpp`** is the registration and the life of a
  worker (step 2 of [the task](../tasks/1368-service-workers-do-not-exist.md)):
  `navigator.serviceWorker.register`, `getRegistration`,
  `getRegistrations`, `ready` and `controller`; a `register` call fetches
  the script, refuses a cross-origin URL and a scope wider than the path
  the script is allowed (its directory, or the `Service-Worker-Allowed`
  header), and runs the script on a thread of its own — its own event
  loop and interpreter, with `self`, `location`, `caches`, `fetch`,
  `registration`, `clients`, `skipWaiting` and `addEventListener` as a
  worker scope has. The `install` and `activate` events are dispatched
  there and waited on (`waitUntil`); a registering worker is
  `installing`, then `waiting` behind an active one until `skipWaiting`
  or the active worker goes, then `activating` and `activated`;
  `clients.claim()` makes it the controller of its in-scope pages.
  `updatefound`, `statechange` and `controllerchange` are dispatched on
  the page's loop. Neither constructor can be called, as in a browser.
- **One trusted-context test.** `url_is_potentially_trustworthy` in
  `src/net/UrlParser.cpp` is Secure Contexts section 5.2 as one
  function: `https`, `wss`, `file` and `data` URLs, and `http`/`ws` on
  `localhost`, `*.localhost`, `::1` and `127.0.0.0/8`. The
  `navigator.serviceWorker` getter exists only where it holds;
  `isSecureContext` now answers through it too, and the loader's private
  copy (which had no `wss`) is gone in its favour.
- **Installed in three realms**, as the cache was: the page's
  (`JsInterpreter.cpp`, mirrored on `window`), the bytecode VM's
  (`VM.cpp`), and the service worker's own scope. The prototypes are
  reached through the constructors installed as globals, so each realm's
  set lives and dies with the realm.

Fetch events, updates beyond a first registration, messages and the disk
are the later steps of [the task](../tasks/1368-service-workers-do-not-exist.md);
nothing here answers a fetch yet.

## Measured

The new suite, `tests/suites/1492-service-workers-register-install-and-activate.cpp`,
serves the page and the script from one in-process HTTP server on a
loopback origin, in three blocks: the full life — register resolving
with `installing` set, `ready` answering the same registration once
`activated`, the install handler's cache write visible to the page,
`claim()` making the worker the page's controller without a reload, and
`getRegistration` answering the same object; scopes — a script widening
its scope with `Service-Worker-Allowed`, and an over-wide scope refused;
and refusals — a script that cannot be fetched, one that throws while
running, and a cross-origin script URL, each a TypeError rejection.

`make test` passes every suite (1,297 with this one added);
`make js-conformance` 1202/1203, `make dom-conformance` 678/678,
`make wpt` 12082/12630 (548 listed, 0 unlisted) and
`make wasm-conformance` 1218/1236 (18 listed, 0 unlisted) are unchanged
in kind (the web-platform-tests corpus grew on `main` since Phase 1491).
web-platform-tests' `service-workers/service-worker/` is not vendored —
it needs a server with Python handlers — so the suite above, against a
real loopback origin, is the measure for now.
