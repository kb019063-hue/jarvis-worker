# Finding 1319 — direct `lineWidth` assignment kept an unconverted mirror

The Canvas `lineWidth` binding used a lenient host-number conversion and then
kept the original JavaScript value in the own mirror. Assigning a numeric
string or boolean could update the native width while readback returned the
wrong type. Object conversion effects and `Symbol`'s TypeError were not
preserved, and invalid values could corrupt the native width. An explicit own
author `lineWidth` property could also change the native Canvas attribute.

[Phase 1319](../phases/1319-canvas-linewidth-uses-ecmascript-tonumber.md)
uses ECMAScript ToNumber once, leaves invalid assignments unchanged, mirrors
the accepted renderer width as a number, and lets an explicit own author
shadow follow ordinary property assignment.
