# The defineProperty and defineProperties cases in test262 are diagnosed

**Done in Phase 841** ([phase](../phases/841-defineproperty-cases-are-diagnosed.md),
[finding](../findings/841-three-defects-behind-the-undiagnosed-failures.md)): the
29 failures of the defineProperty, defineProperties and neighbouring directories
on the pinned test262 are read. 28 are missing features (Proxy, BigInt,
BigInt64Array, BigUint64Array, WeakRef, FinalizationRegistry, SharedArrayBuffer);
one is `Object.freeze` of a typed array, and three defects found in the wider run
are rows of their own. The number 190 on the row was not reproduced on this pin.

## Files

No engine file. The diagnosis is in the phase doc.

## Described in

test262 at `2e58f87d8350`, `tools/conformance/run_test262.py`
