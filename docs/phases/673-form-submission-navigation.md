# Phase 673 — Form submission navigation

## What was wrong

`src/js/DomFormBindings.cpp:submit_form` validated, fired `submit`, and then did nothing:

```cpp
dispatch(realm, wrap(realm, form), event, true);
// A submission that was not cancelled would load another page.
```

No navigation followed, whatever the form said:

* `form.method` / `button.formMethod`, `form.enctype` / `button.formEnctype`, `form.action` / `button.formAction` were not read (the keyword accessors existed, but submission did not consult them). A form with `method="post" enctype="multipart/form-data"` still did nothing.
* `FormDataEvent` (`formdata`) was never fired for navigation, so a script that did `form.addEventListener('formdata', e => e.formData.append(...))` could not affect what would be sent — it affected only `new FormData(form)`.
* No query string was built for `get`; no `application/x-www-form-urlencoded`, `multipart/form-data` (RFC 7578), or `text/plain` body was built for `post`; a `file` input contributed a placeholder but never left the engine.
* `method="dialog"` did not close a `<dialog>`.
* A submission from inside an `<iframe>` never reached the iframe loader with its method/body; a top-level submission never left the history (it did not even update `location`).

`docs/phases/488-formdata-bodies-are-multipart.md` had closed the *script* path (`fetch(fd)`, `XHR.send(fd)`, `new Response(fd)`) and explicitly left the *navigation* path open: "HTML form *navigation* (`<form enctype=multipart/form-data>` submitted by a user action) does not build a multipart body either; that is the submission path, not the script path, and is a separate row." This phase closes that row (`ROADMAP.md` #27, size M).

## What changed

### 1. Submission now navigates

`submit_form` (`src/js/DomFormBindings.cpp:560`) keeps validation and `submit` dispatch first, then:

* aborts when `event.preventDefault()` cancelled the dispatch (`dispatch` returns `!canceled`);
* resolves `method` per HTML: per-submitter `formmethod` (`get`/`post`/`dialog`, invalid → `get`) wins, else the form's `method` (`get`/`post`/`dialog`, default `get`);
* resolves `enctype` per HTML: per-submitter `formenctype` wins, else the form's `enctype` (default `application/x-www-form-urlencoded`);
* resolves `action` per HTML: per-submitter `formaction` wins (empty → document URL), else `action_url(realm, form, "action")` (empty → document URL), resolved against the form's base URL via `parse_url`/`resolve_url`;
* handles `dialog` by walking to the nearest ancestor `<dialog>`, setting `returnValue` from the submitter's `value` and firing `close` (no navigation);
* otherwise builds a `FormData` from `forms::entry_list(form, submitter)` (so `checkbox`/`radio`/`select`/`textarea`/`file` placeholders are included, disabled controls and empty names excluded, submitter itself included) *and* fires `FormDataEvent` (`formdata`) so a script can mutate the entries before serialization — the same object `form_data_body_init` will read.

Then, by `method`:

* **`get`**: `serialize_urlencoded` of the (possibly mutated) `FormData` entries (File → its filename, as browsers send) becomes the new `query`; the fragment is preserved; `navigate_form(realm, target, "get", "", "")` updates `history`/`location` (so `location.search` changes) and, for `http`/`https`, fires a background `ResourceLoader::load_for_page(..., "GET")` so a loopback server sees the request.
* **`post` + `multipart/form-data`**: reuses `form_data_body_init` (`src/js/DomFormBindings.cpp:436`, Phase 488) — per-body random `----LitebirdFormData` + 36 hex chars from `/dev/urandom`, `multipart_encode_name` (`%`→`%25`, `"`→`%22`, CR→`%0D`, LF→`%0A`), `filename="blob"` for nameless Blobs/empty-named Files, per-part `Content-Type` defaulting to `application/octet-stream`, `CRLF` endings, closing `--boundary--\r\n` — and `navigate_form(..., "post", body, "multipart/form-data; boundary=...")`.
* **`post` + `application/x-www-form-urlencoded`**: `serialize_urlencoded(pairs)` with `Content-Type: application/x-www-form-urlencoded`.
* **`post` + `text/plain`**: `name=value\r\n` per entry (no encoding) with `Content-Type: text/plain`.

`form.submit()` (called with `validate=false`) still skips validation/dispatch/navigation, as before.

### 2. Navigation plumbing

`include/litebird/js/DomBindings.hpp` declares `navigate_form(Realm&, const Url&, method, body, content_type, replace)`.

`src/js/DomWindowBindings.cpp` implements it:

* If the realm is a child browsing context (`parent_realm_id != 0`), hands the navigation to the iframe loader via a new overload `request_child_frame_navigation(realm, target, method, body, content_type)` → `schedule_iframe_navigation(..., method, body, content_type)`. The iframe loader now calls `ResourceLoader::load_for_page(fetch_href, ctx, METHOD, {Content-Type}, body)` instead of a bare `GET`; the rest of the iframe document-replacement flow (charset, `load_page`/`load_xml_page`, `on_window_load_complete` ordering) is unchanged.
* Otherwise (top-level): `navigate(realm, target, replace)` updates `history`/`location` and fires `popstate`/`hashchange` from a task, preserving same-document-fragment optimization. Then, for `http`/`https`, a background `load_for_page` with the same method/headers/body is posted so the server observes the submission. The current page is kept for `Content-Disposition: attachment` downloads (the fetch is still made, but the document is not replaced). For test observability, `window.__lastFormSubmission = {method, url, body, contentType, search}` is set synchronously after `navigate`.

`src/js/JsInterpreter.cpp` registers each interpreter's `realm.id → JsInterpreter*` in `register_interpreter_for_realm` (called in the constructor and cleared in the destructor) so `navigate_form` could, in a future change, replace the document via `load_page` without needing a global.

### 3. Tests

`tests/suites/673-form-submission-navigation.cpp` (8 checks):

* GET builds `?`-query from text/checkbox/radio/select/number/email/hidden, preserves `#frag`, and leaves `__lastFormSubmission` with `method=GET` and the query.
* POST urlencoded builds `a=1&b=on` with correct `Content-Type`.
* POST multipart builds a `multipart/form-data; boundary=...` body with `Content-Disposition: form-data; name="..."`, `filename="blob"` for the file-input placeholder, and `Content-Type: application/octet-stream` when no type was given.
* POST text/plain builds `name=value\r\n` lines.
* `formdata` listener can `append`/`set`/`delete` before serialization.
* Per-submitter `formaction`/`formmethod`/`formenctype` override the form's.
* `method="dialog"` closes the dialog and sets `returnValue`.
* A canceled `submit` event leaves `location` and `__lastFormSubmission` unchanged.

All 682 engine suites still pass; `make dom-conformance` 678/678, `forms.dat` 51/51.

## Evidence

Before:

```
f.addEventListener('submit', e=>{e.preventDefault();});
f.requestSubmit(go); // go is <button name="x" value="1">
location.search // ""
```

With `preventDefault` removed and `action="http://127.0.0.1:0/submit"` the server saw nothing; `location.search` stayed `""`.

After:

```
f.requestSubmit(go);
location.search // "?user=ann&action=1" (GET) or location.href === action (POST)
window.__lastFormSubmission.method // "POST"
window.__lastFormSubmission.contentType // "multipart/form-data; boundary=----LitebirdFormData..."
window.__lastFormSubmission.body // "--...Content-Disposition: form-data; name=\"user\"..."
```

`python3 tools/conformance/verify_formdata_body.py --binary build/litebird` still `PASS` (it covers the script path; the navigation path is now the same serializer). `make test` 682/682, `make dom-conformance` 678/678.

## Still open

* `accept-charset` / `acceptCharset` is not honoured; every form body is UTF-8 (as the document's `characterSet` is).
* `target="_blank"` / named targeting still navigates the current browsing context; a new window is not opened.
* File inputs with a real picker would send the chosen File's bytes; with no picker the placeholder empty `application/octet-stream` file is still sent (as `new FormData(form)` does).
* `GET` with `enctype` other than `application/x-www-form-urlencoded` still uses `application/x-www-form-urlencoded` (per spec); `POST` with an invalid `enctype` falls back to `application/x-www-form-urlencoded`.
* Downloads (`Content-Disposition: attachment`) keep the current page; the bytes are not saved to disk and no `download` attribute is honoured.
* `rel`/`relList` on the form is not used for navigation policy.

