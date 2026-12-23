#pragma once

#include "litebird/js/JsValue.hpp"

namespace litebird {

struct JsIntrinsics;

/// Storage that holds a value without keeping it alive: a WeakMap's entries, a
/// WeakRef's target, one registration of a FinalizationRegistry.
///
/// Its trace reports what it holds weakly with `Heap::mark_ephemeron`, giving
/// itself as the owner **as a `WeakStore*`**. When the mark has settled and
/// `target` was not reached, the collector calls `drop`, once for each report.
///
/// `drop` runs in the middle of a collection with the heap locked. It may copy
/// and clear values, and must neither allocate a cell nor run script.
struct WeakStore {
    virtual ~WeakStore() = default;
    virtual void drop(const JsValue& target) = 0;
};

/// Tells the collector how to reach a WeakStore. Asked by whatever makes one.
void ensure_weak_dropper();

/// CanBeHeldWeakly (§9.13): an object, a function, or a symbol that is not in
/// the GlobalSymbolRegistry.
bool can_be_held_weakly(const JsValue& value);

/// Gives a weak target the cell the collector asks about. A native or a bound
/// function has none until something needs one, and without it "was this
/// reached?" has no answer: a live `Math.max` looked dead (finding 1371).
void ensure_weak_identity(const JsValue& target);

void install_weak_ref_builtins(JsIntrinsics& realm);    // WeakRef, FinalizationRegistry

} // namespace litebird
