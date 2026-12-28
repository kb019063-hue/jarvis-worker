# Phase 1516: service workers register, install and activate

[Finding 1516](../findings/1516-a-page-that-named-its-service-worker-got-undefined.md).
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

### Step 3: fetch events

A controlled client's `fetch()`, subresources and navigations are now
asked of its service worker before the network (step 3 of
[the task](../tasks/1368-service-workers-do-not-exist.md)):

- **Interception at the loader** (`src/net/ResourceLoader.cpp`): page
  loads go through `load_for_page`; a same-origin http(s) load whose
  client is controlled is offered to the worker (`ResourceRequestContext`
  carries a `bypass_service_worker` flag so a registration's own script
  fetch is never intercepted). Navigations are offered on the
  `load_navigation` path, which otherwise bypasses `load_for_page`; the
  longest-scope activated worker covering the URL is asked, and the new
  client is marked controlled whether the worker answers or falls
  through. A worker that answers turns its response into the load's
  response; a failed answer is a network error; no answer means the
  network load happens as if there were no worker.
- **Dispatch on the worker thread** (`src/js/ServiceWorker.cpp`): the
  asking thread posts a task to the worker's own event loop and waits —
  with a five-second limit, after which the load falls through — for the
  outcome. The worker runs its `fetch` listeners with a `FetchEvent`
  whose `request`, `clientId`, `respondWith` and `waitUntil` follow the
  interception rules (`respondWith` is only valid during the dispatch
  and only once; a promise may answer; a rejection or a non-`Response`
  is a network error). The answer crosses back as plain data, with a
  streamed body read to the end on the worker thread first.

Updates beyond a first registration, messages and the disk are the
remaining steps of [the task](../tasks/1368-service-workers-do-not-exist.md).

## Measured

The new suite, `tests/suites/1516-service-workers-register-install-and-activate.cpp`,
serves the page and the script from one in-process HTTP server on a
loopback origin, in three blocks: the full life — register resolving
with `installing` set, `ready` answering the same registration once
`activated`, the install handler's cache write visible to the page,
`claim()` making the worker the page's controller without a reload, and
`getRegistration` answering the same object; scopes — a script widening
its scope with `Service-Worker-Allowed`, and an over-wide scope refused;
and refusals — a script that cannot be fetched, one that throws while
running, and a cross-origin script URL, each a TypeError rejection.

A second suite, `tests/suites/1516-service-workers-answer-fetches.cpp`,
measures step 3 end to end on the same kind of server: a controlled
page's `fetch()` answered by its worker (with a custom header),
fall-through to the network when the worker does not answer, the worker
fetching the network itself, a POST echo, a rejected answer and a
double `respondWith` as network errors, a late `respondWith` ignored; a
subresource of a navigation-controlled page answered by the worker;
navigations answered and falling through (and the fallen-through client
still controlled afterwards); and an uncontrolled page never asked.

`make test` passes every suite (1,298 with both of these added);
`make js-conformance` 1202/1203, `make dom-conformance` 678/678,
`make wpt` 12082/12630 (548 listed, 0 unlisted) and
`make wasm-conformance` 1218/1236 (18 listed, 0 unlisted) are unchanged
in kind (the web-platform-tests corpus grew on `main` since Phase 1491).
web-platform-tests' `service-workers/service-worker/` is not vendored —
it needs a server with Python handlers — so the suites above, against a
real loopback origin, are the measure for now.
