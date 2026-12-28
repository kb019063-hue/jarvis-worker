# Generated pre-line segment breaks were counted as spaces

The independent generated-box used-height estimator split text into words and
wrapped them, but treated a newline as ordinary whitespace for `pre-line`.
It reported one line for content whose layout needs two or more.

Phase 1247 ([phase](../phases/1247-generated-pre-line-height.md)) counts
preserved segment breaks while retaining collapsible spaces and wrapping. Its
960-case browser trial mends 122 of 2,881 readings with zero lost; four live
`attr()` readings mend three with zero lost. Other generated content and
whitespace modes remain open, as described in the phase.
