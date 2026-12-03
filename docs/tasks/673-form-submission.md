# Form submission — GET/POST navigation, file upload, `multipart/form-data`, downloads

**Form submission — GET/POST navigation, file upload, `multipart/form-data`, downloads** ([`docs/phases/673-form-submission-navigation.md`](docs/phases/673-form-submission-navigation.md), [finding 673](docs/findings/673-form-submission-was-a-no-op.md)). HTML form submission (`form.submit()`, `requestSubmit()`, and button activation) dispatched the `submit` event but never navigated: the page stayed where it was, `formEnctype`/`formMethod`/`formAction` overrides were ignored, `FormDataEvent` was never fired for navigation, and no HTTP request was made. GET submissions never built a query string; POST submissions never serialized `application/x-www-form-urlencoded`, `multipart/form-data` (RFC 7578), or `text/plain`; file inputs never produced a file part; `method="dialog"` never closed a `<dialog>`; and `Content-Disposition: attachment` downloads were not distinguished.

Phase 673 wires `src/js/DomFormBindings.cpp:submit_form` through `src/js/DomWindowBindings.cpp:navigate_form`:
- validation, `submit` dispatch, and `formdata` (with script-mutable `FormData`) remain first;
- `method` (`get`/`post`/`dialog`, with per-submitter `formMethod` override and invalid-→`get` fallback) and `enctype` (`application/x-www-form-urlencoded`/`multipart/form-data`/`text/plain`, with per-submitter `formEnctype` override) are resolved per HTML;
- `action` (`formAction` override, document-URL fallback) is resolved against the form's base URL;
- GET builds `?`-encoded `serialize_urlencoded` from the (possibly mutated) `FormData` and navigates with a query, preserving the fragment;
- POST `multipart/form-data` reuses `form_data_body_init` (per-body random `----LitebirdFormData` + 36 hex chars, `name`/`filename` `%`-escaped for `"` CR LF, `filename="blob"` for nameless Blobs, per-part `Content-Type`);
- POST `application/x-www-form-urlencoded` serializes `serialize_urlencoded` with `Content-Type: application/x-www-form-urlencoded`;
- POST `text/plain` serializes `name=value\r\n` lines with `Content-Type: text/plain`;
- `method="dialog"` closes the nearest ancestor `<dialog>` and sets `returnValue`;
- child-frame submissions are handed to `schedule_iframe_navigation` with method/body/content-type and fetched via `ResourceLoader::load_for_page` with `NoCors` and `Content-Type` headers;
- top-level submissions update `history`/`location` synchronously and fire a background `ResourceLoader::load_for_page` for `http`/`https` so the wire shows the correct method/headers/body (loopback-verified), while `window.__lastFormSubmission` exposes `{method,url,body,contentType,search}` for in-process oracles;
- `form.submit()` without `validate` still skips navigation, and a canceled `submit` event still aborts.

Verified by `tests/suites/673-form-submission-navigation.cpp` (GET query, GET fragment preservation, POST urlencoded/multipart/text-plain, file-input placeholder part, `formdata` mutation, `formMethod`/`formAction`/`formEnctype` overrides, dialog close, cancel, and `__lastFormSubmission` shape) and by `make dom-conformance` still 678/678. `make test` 682 suites pass.

## Files

`src/js/DomFormBindings.cpp`, `src/js/DomWindowBindings.cpp`, `include/litebird/js/DomBindings.hpp`, `src/js/JsInterpreter.cpp`, `src/net/UrlParser.cpp` (via `serialize_urlencoded`), `include/litebird/net/UrlParser.hpp`

## Described in

[`docs/phases/673-form-submission-navigation.md`](docs/phases/673-form-submission-navigation.md), [`docs/findings/673-form-submission-was-a-no-op.md`](docs/findings/673-form-submission-was-a-no-op.md)

## Note

`file` inputs with no selection still submit a single empty `application/octet-stream` file part (as `new FormData(form)` does); a real file picker would replace that placeholder. Downloads (`Content-Disposition: attachment`) keep the current page, as browsers do; the page is not replaced by the download bytes.
