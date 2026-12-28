// The JsString stress tests on their own, for the sanitizers: `make tsan`.
//
// JsString says that handles can be copied, read, appended to and dropped
// from several threads at once without a lock. ThreadSanitizer is the tool
// that can check that claim, and building the whole engine under it is not
// needed: the string type stands alone. The same binary built with
// AddressSanitizer checks that every block of text is freed, which the
// engine-wide `make asan` cannot do because it has to leave leak checking off.
//
// Two things JsString calls outside itself are stood in for here: the function
// that raises RangeError for a string that is too long, and — since Phase 1177
// — the report of a new buffer's bytes to the collector's budget, which is the
// heap's (`src/js/Heap.cpp`) and not a thing these tests are of.

#undef NDEBUG
#include "js_string_stress.hpp"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace litebird {
[[noreturn]] void js_throw_range_error(const std::string& message) { throw std::length_error(message); }

// A string's text is counted toward the agent's budget so that a page whose
// garbage is long strings collects them; the counting is the heap's business
// and this binary has no heap, so the report ends here.
void heap_account_spill(size_t bytes) { (void)bytes; }
} // namespace litebird

int main(int argc, char** argv) {
    const bool only_threads = argc > 1 && std::strcmp(argv[1], "threads") == 0;
    const bool only_model = argc > 1 && std::strcmp(argv[1], "model") == 0;
    if (!only_threads) {
        litebird_tests::js_string_model_test();
        std::puts("JsString model test passed");
    }
    if (!only_model) {
        litebird_tests::js_string_thread_test();
        std::puts("JsString thread test passed");
    }
    return 0;
}
