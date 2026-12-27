# Finding 1447: A lone `inherit` drops the value because lengths do not inherit

`margin: inherit` failed to copy the parent's margin because it was processed as four strings: `margin-top: inherit`, `margin-right: inherit`, etc. The cascade's implementation of `apply_longhand` ignores unrecognised values and defaults to 0 for lengths.

CSS-wide keywords are an exception: they override the grammar of the property itself. CSS Cascade 5 §2 states that a CSS-wide keyword is the *whole declaration* rather than being parsed per side. The fix intercepts the declaration before `expand_shorthand` attempts to split it, identifying the CSS-wide keyword and manually transferring the fields out of `m_inherit_parent` (or the default properties for `initial`).

Logical properties like `margin-block` are first resolved to their physical sides according to `writing_mode` and `rtl` flags, and then assigned in the same way. This avoids redundant string allocations and fixes the layout/paint defect where `getComputedStyle` worked fine but rendering ignored the property.
