# Finding 1618 — a range's first record was its last

`get()` with a range has to answer the *first* record in it. The loop step 1
wrote for the keyed operations walked every record, kept the ones that matched,
and wrote each match's value over `result` as it went:

```cpp
for (const StoredRecord& record : store->records) {
    if (!matches(value_of_packet(record.key))) continue;
    ++matches;
    if (what == 0) result = value_of_packet(record.value);   // and on to the next
    ...
}
```

With one key to match that is invisible: there is one match, and the last is the
first. A range is the first caller that can have several, and the answer is then
the record with the *highest* key in the range:

```
count>=2 4
get in range v7        <- bound(2, 7) over keys 2, 3, 7, and a date
```

`v2` is what the standard wants — the lowest key in the range. One `break` fixes
it, and the suite now pins it: `get-first-in-range:v2`.

The fault is worth writing down because of how it was found: not by reading the
code, but by running a range through a store that had three records in it. Step
1's suite could not see it — every `get` it made was for one exact key — and a
key range that matches one record, which is most of them, still cannot.

**What would have caught it earlier**: a store with more than one record in a
range, which is the first thing a page does with a range and the last thing a
single-key test does.
