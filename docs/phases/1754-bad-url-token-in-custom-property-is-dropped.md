# Phase 1754: A custom property drops a declaration with a bad-url or bad-string token

Task: [A custom property whose value holds braces ends the enclosing rule early in layout](../tasks/1721-a-custom-property-whose-value-holds-braces-ends-the-enclosing-rule-early-in-layout.md). Finding: [1754](../findings/1754-bad-url-token-makes-custom-property-invalid.md).

## What was wrong

Phase 1721 fixed brace recovery for custom properties but left open the handling of `<bad-url-token>`s inside them: `--x: url(a(b)` was read and returned literally by `getComputedStyle(el).getPropertyValue("--x")`. Chromium 158 correctly returns an empty string because the declaration itself is invalid and discarded.

## What changed

- `css_holds_bad_string_or_url(std::string_view text)` was added to `include/litebird/css/CssText.hpp` to scan the extracted custom property value token stream for `<bad-url-token>` or `<bad-string-token>`s.
- `DomStyleBindings.cpp`: `normalize_value` for custom properties now calls this function, and refuses to register the declaration if it contains a bad string or URL token, matching CSS Syntax 3's requirement that such tokens make a custom property declaration invalid. This allows `getComputedStyle` to answer correctly with an empty string, aligning with Chromium.

## Verification

Chromium 158.0.0 was read through `tools/watch/chrome.sh`. The test suite `tests/suites/1721-a-custom-property-whose-value-holds-braces-keeps-its-rule.cpp` exercises this specific case and now passes its assertion on `--x` readback.

## What is still open

This completes the remaining task for Phase 1721.
