# Phase 635: a message array keeps its missing places

The neutral packet writer serialized every position in the source's dense
vector as a value. It turned holes into own `undefined` properties, consulted
inherited values, omitted logical length beyond the vector and read indexed
accessors incorrectly. `new Array(4)` with only indices 1 and 2 arrived with
three own indices and length 3, rather than length 4 with only 1 and 2.

The array packet now records its logical length and enumerable own string
properties, in order. The writer snapshots keys before reading values, skips a
key deleted by an earlier getter, and never reads a missing index from its
prototype. The reader allocates an empty array with the recorded length and
uses `CreateDataProperty` for each captured property, bypassing inherited
setters. Repeated node indexes preserve cycles and sharing. A sparse logical
length, including 2³²−1, does not create one packet node per hole. The
existing one-million-node limit still bounds actual serialized values.

The standalone suite covers MessageChannel, window and both worker directions;
leading, middle, trailing and all-hole arrays; explicit undefined; billion
and maximum lengths; named keys and graph cycles; accessor side effects,
exceptions and descriptor snapshots; inherited source values and destination
setters. It fails on the original packet code. The independent Node
`MessageChannel` oracle in `tools/conformance/verify_message_clone_holes.py`
compares nine cases, including 2³²−1 and getter mutations: 9/9 agree.

**Scope and limits:** this changes message packets, not same-agent
`structuredClone`. The latter separately loses sparse length and named array
properties; [the new task](../tasks/635-structured-clone-arrays-lose-length-and-properties.md)
records a Node comparison. Packet transfer lists remain unsupported. The
existing own-key filtering and ordinary-object serialization are not audited
here, and the node cap is unchanged.

Validation: the focused sanitizer suite passed; `make test` passed all 656
suites. HTML tree conformance 1973/1973, JS 1153/1158, DOM 678/678, URL
1188/1188, XML 1718/1718, WPT 9570/9824 with no unlisted failures; fuzz,
differential trees and differential XML passed. The first XML differential
attempt lacked `lxml`; rerunning with `PYTHONPATH=$PWD/build/python-deps`
after installing it passed (4000 documents, 0 differences). Full sanitizer
and deep checks are CI's, not run locally.
