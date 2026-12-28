# Finding 1233: The block canvas report was stale

A canvas retains the replaced `ImageNode` box type, so its CSS display must
be considered rather than assuming that all such boxes are inline. Phase 1006
added that classification to child normalization and layout; the earlier
Phase 1117 screenshot's open follow-up had not been remeasured since.

Current main and Chromium both place the two block canvases on successive
lines and paint their bitmaps at the corresponding coordinates. Phase 1233
records the three-way historical/current/browser measurement and adds a
geometry and pixel regression suite; no engine code changes. The unrelated
inline replaced-element line-height difference remains open.
