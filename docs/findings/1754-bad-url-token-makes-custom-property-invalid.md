# Finding 1754: A bad-url token invalidates the entire custom property declaration

CSS Syntax 3 section 5.3.7 "Consume a list of declarations" notes that a custom property value containing a `<bad-string-token>` or `<bad-url-token>` must return nothing, meaning the declaration is entirely dropped rather than keeping the unclosed text or returning a specific serialised invalid string. By checking for these invalid tokens during normalisation, the engine properly skips the rule just as it does for standard invalid syntax, aligning custom property fallback with the reference implementations.
