// Phase 792, finding 792: a native function's JsValue capture is a handle the
// collector can count, or it roots what it captured for ever.
//
// The GC audit row recorded, since Phase 363, that every by-value JsValue
// capture at a make_native_function site goes through set_payload_captured
// except map_inst/set_inst in src/js/VM.cpp, "sharing a lifetime by
// construction". Phase 765 falsified the first half (ev_ref in
// attach_event_methods leaked from Phase 40) and this phase re-runs the audit
// with tools/conformance/native_capture_audit.py: three sites remain. Each is
// a cycle the root test (handle_count != gc_seen) cannot break, because the
// lambda's own copy raises handle_count and is never counted:
//
//   * js_bind_this captures [fn, receiver], and the VM's OpGetProperty wraps
//     every function-valued property read, so `o.g = o.f` stores the wrapper
//     on the receiver it captures;
//   * the VM's Map `set` and Set `add` capture the instance they are methods
//     of (unreachable through eval_bytecode, which installs the interpreter's
//     own constructors over the VM's; fixed so the audit reads zero).
//
// The residue is measured at two sizes: a leak grows with the loop, a flat
// collector does not. The tree-walker runs the same shape as the control that
// says the residue belongs to the VM's wrapper and not to the shape.
TEST(a_bound_property_read_does_not_root_its_receiver) {
    using namespace litebird;

    auto alive = []() {
        return Heap::default_heap().collect_garbage({}).alive_cells;
    };

    TestPage page;

    // ------------------------------------------------------------------
    // Residue first, so the numbers are printed before anything can fail.
    // `o.g = o.f` on the VM stores js_bind_this's wrapper -- which captures
    // the receiver by value inside the std::function -- on the receiver.
    // ------------------------------------------------------------------
    auto residue = [&](bool bytecode, int iterations) {
        const std::string source =
            "for (var i = 0; i < " + std::to_string(iterations) + "; i++) { "
            "var o = {f: function() { return 1; }}; o.g = o.f; o = null; } 0;";
        // Settle first: the page's load queues tasks and microtasks, and the
        // first script checkpoint runs them and frees their cells. A baseline
        // taken over that queue measures the drain as negative residue.
        if (bytecode) {
            (void)page.js.eval_bytecode("0;");
        } else {
            (void)page.js.eval("0;");
        }
        const size_t base = alive();
        if (bytecode) {
            (void)page.js.eval_bytecode(source);
        } else {
            (void)page.js.eval(source);
        }
        return static_cast<long long>(alive()) - static_cast<long long>(base);
    };

    const long long vm_small = residue(true, 200);
    const long long vm_large = residue(true, 2000);
    const long long walk_small = residue(false, 200);
    const long long walk_large = residue(false, 2000);
    std::cerr << "RESIDUE bound-property-read: vm " << vm_small << " -> " << vm_large
              << " cells, tree-walker " << walk_small << " -> " << walk_large
              << " cells (200 -> 2000 iterations)\n";

    // ------------------------------------------------------------------
    // Behaviour: the wrapper still binds the receiver, on both paths, and a
    // bound function called through the VM sees its own payload captures.
    // `f` is a global binding, so OpGetGlobal returns it unwrapped and the
    // bound function targets the real function rather than the wrapper a
    // property read would have made. The VM's OpCall used to invoke natives
    // without establishing the call context, so every payload-reading native
    // (Phase 168's bind, Phase 765's preventDefault, this phase's wrapper)
    // read a stale or empty vector there.
    // ------------------------------------------------------------------
    assert(page.js.eval_bytecode(
        "var o = {n: 7, f: function(x) { return this.n + x; }};"
        "o.g = o.f; o.g(1)").to_string() == "8");
    assert(page.js.eval(
        "var o = {n: 7, f: function(x) { return this.n + x; }};"
        "o.g = o.f; o.g(1)").to_string() == "8");
    assert(page.js.eval_bytecode(
        "function f() { return this.x; } var b = f.bind({x: 5}); b()").to_string() == "5");
    assert(page.js.eval(
        "function f() { return this.x; } var b = f.bind({x: 5}); b()").to_string() == "5");

    // ------------------------------------------------------------------
    // The pins: growth between the two sizes, not an absolute count. The
    // tree-walker never wrapped the read: flat there at either size, before
    // this phase's fix as after it. The VM's wrapper, once the captures
    // travel through the payload instead of the lambda, gives every cell
    // back here too.
    // ------------------------------------------------------------------
    assert(walk_large <= walk_small + 64);
    assert(vm_large <= vm_small + 64);
}
