# Finding 636: HTML meta charset prescan accepted a truncated value

## What was wrong

At the 1,024-byte HTML encoding-prescan boundary, `prescan_get_attribute` returned an attribute even if the window ended before a quoted value's closing quote or before an unquoted value's delimiter. The partial value could then be canonicalized as a real encoding declaration. For example, the first 1,024 bytes of a response ending in `<meta charset="shift_jis` incorrectly selected Shift_JIS, while jsdom's encoding sniffer falls back to `windows-1252`.

## What changed

An attribute value is now returned only after its closing quote or an unquoted-value delimiter is observed within the prescan window. The standards-mandated 1,024-byte limit is unchanged, and complete values before that boundary continue to work.

## Verification

`tests/suites/636-html-meta-charset-prescan.cpp` adds `html_meta_charset_prescan_ignores_attributes_cut_off_at_1024_bytes`, covering quoted and unquoted truncation, a completed in-window attribute, and UTF-8 fallback from `decode_bytes`. The focused suite and `make test` passed; the latter ran all 662 engine suites and 114 cross-origin checks with no failures.

## What remains open

The HTML document path is not incremental: response bytes are buffered and parsed as a complete body. Supporting a prescan that resumes across network chunks belongs with incremental HTML loading/parsing, not with a larger-than-standard prescan window.
