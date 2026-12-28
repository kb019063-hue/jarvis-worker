# Finding 673 — form submission was a no-op

`src/js/DomFormBindings.cpp:558` validated, fired `submit`, and returned:

```cpp
dispatch(realm, wrap(realm, form), event, true);
// A submission that was not cancelled would load another page.
```

The comment was true before the page had a loader; after `navigate()` learned to move fragments and the iframe loader learned to fetch `src`, the submission path was never taught to do the same. The `FormData` that `construct_form_data` built for script (`new FormData(form, submitter)`) was not built for navigation, so `formdata` never fired on submit, and `formMethod`/`formEnctype`/`formAction` were never read.

`GET` should have become `action?user=ann&...#frag` and updated `history`/`location`; `POST` should have become a `ResourceLoader::load_for_page` with `method=POST`, `Content-Type` of `application/x-www-form-urlencoded` / `multipart/form-data; boundary=...` / `text/plain`, and the RFC 7578 body that Phase 488 already knew how to make. The background `http`/`https` fetch for the top-level case was missing, so a loopback server never saw the submission.

The fix is in `DomFormBindings.cpp:submit_form` (method/enctype/action resolution, `FormData`+`formdata`, per-method serialization) and `DomWindowBindings.cpp:navigate_form` / `schedule_iframe_navigation` (child-frame handoff with method/body, top-level history + background fetch, `window.__lastFormSubmission` for oracles). `file` inputs still send the empty placeholder file that `entry_list` produces, as `new FormData(form)` does.

Before: `forms.dat` 51/51 passed only because every submit handler did `e.preventDefault()` and checked the event, not the navigation. After: the same 51 still pass, and `tests/suites/673-form-submission-navigation.cpp` shows the navigation that was missing.
