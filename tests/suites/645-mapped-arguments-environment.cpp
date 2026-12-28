// Phase 645, finding 645: a sloppy function that calls direct `eval` gets a
// `MappedArguments` whose environment reference is a strong `shared_ptr`, which
// forms a cycle (environment -> `arguments` binding -> MappedArguments -> environment).
// Row 19 of the table said that cycle leaked. It does not: `MappedArguments::trace`
// counts its one environment edge, so the collector reclaims the cycle once the
// call returns. This suite pins that, so that a change to the environment reference
// or the trace cannot leak again without a red test.
//
// Each shape is called many times, and the cells that survive a collection must
// not grow with the number of calls. The shapes that retain nothing must stay at
// exactly the same count; the one that keeps the last `arguments` object alive may
// hold one object, and no more.
TEST(mapped_arguments_cycles_are_reclaimed_with_their_environment) {
    using namespace litebird;

    // Live cells after the loop and a collection, minus those before it.
    auto growth = [](const std::string& setup, const std::string& call, int calls) {
        Heap& heap = Heap::default_heap();
        JsInterpreter js;
        js.eval(setup);
        heap.collect_garbage();
        const std::size_t before = heap.stats().alive_cells;
        js.eval("for (var i = 0; i < " + std::to_string(calls) + "; i++) { " + call + " }");
        heap.collect_garbage();
        return static_cast<long>(heap.stats().alive_cells) - static_cast<long>(before);
    };

    struct Shape {
        const char* setup;
        const char* call;
        long retained;   // cells legitimately kept: the last call's arguments object, if it escapes
    };
    const Shape shapes[] = {
        // A sloppy function with eval and nothing kept.
        {"function f(x) { eval(''); return 1; }", "f(i);", 0},
        // The arguments object read and dropped inside the call.
        {"function f(x) { eval(''); var a = arguments; return a.length; }", "f(i);", 0},
        // The arguments object held in an object literal in the same scope.
        {"function f(x) { var o = { self: arguments }; eval(''); return 1; }", "f(i);", 0},
        // A closure made in the call, which refers to the same environment.
        {"function f(x) { var c = function () { return arguments; }; eval(''); return c; }", "f(i);", 0},
        // A function made by a function, with eval in the inner one.
        {"var mk = function () { return function g(x) { eval(''); return 1; }; };", "mk()(i);", 0},
        // eval that declares a variable, so the environment has an extra binding.
        {"function f(x) { eval('var q = x'); return 1; }", "f(i);", 0},
        // The arguments object escapes into the caller. The last one is kept, and
        // only that one; the earlier ones are reclaimed.
        {"function f(x) { eval(''); return arguments; }", "var r = f(i);", 1},
    };

    for (const auto& s : shapes) {
        const long short_run = growth(s.setup, s.call, 500);
        const long long_run = growth(s.setup, s.call, 2000);
        // The count does not depend on how many calls there were.
        assert(long_run - short_run == 0);
        assert(long_run == s.retained);
    }
}
