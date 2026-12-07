#pragma once

#include "litebird/js/Bytecode.hpp"
#include "litebird/js/IterationCursor.hpp"
#include "litebird/js/JsValue.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/dom/Document.hpp"
#include <vector>
#include <unordered_map>
#include <memory>
#include <string>

namespace litebird {

struct CallFrame {
    const BytecodeFunction* function{nullptr};
    const uint8_t* ip{nullptr};
    size_t slots_offset{0};
    uint64_t tdz_bits[4]{};
    uint64_t const_bits[4]{};

    bool is_tdz(uint8_t slot) const {
        return (tdz_bits[slot >> 6] & (uint64_t{1} << (slot & 63))) != 0;
    }
    bool is_const(uint8_t slot) const {
        return (const_bits[slot >> 6] & (uint64_t{1} << (slot & 63))) != 0;
    }
    void set_tdz(uint8_t slot, bool value) {
        const uint64_t mask = uint64_t{1} << (slot & 63);
        if (value) tdz_bits[slot >> 6] |= mask;
        else tdz_bits[slot >> 6] &= ~mask;
    }
    void set_const(uint8_t slot, bool value) {
        const uint64_t mask = uint64_t{1} << (slot & 63);
        if (value) const_bits[slot >> 6] |= mask;
        else const_bits[slot >> 6] &= ~mask;
    }
};

class VM {
public:
    explicit VM(std::shared_ptr<Document> doc = nullptr);

    JsValue interpret(std::shared_ptr<BytecodeFunction> function);
    bool running() const { return !m_frames.empty(); }
    JsValue call_compiled(const JsValue& function, const std::vector<JsValue>& args,
                          const JsValue* this_val);

    void set_global(const std::string& name, JsValue value);
    JsValue get_global(const std::string& name) const;
    const std::unordered_map<std::string, JsValue>& globals() const { return m_globals; }
    std::unordered_map<std::string, JsValue>& globals() { return m_globals; }
    void set_document(std::shared_ptr<Document> doc);

    void push(JsValue value);
    JsValue pop();
    const JsValue& peek(size_t distance = 0) const;

    GCStats collect_garbage();

private:
    void init_builtins();
    JsValue run(size_t stop_depth = 0);

    struct ObjectPatternState {
        JsValue source;
        std::vector<std::string> used;
        bool track_used{false};
    };

    struct Handler {
        size_t frame_depth;
        size_t stack_size;
        size_t iterator_count;
        size_t object_pattern_count;
        const uint8_t* target;
    };
    std::vector<Handler> m_handlers;
    std::vector<CallFrame> m_frames;
    std::vector<JsValue> m_stack;
    /// The array-destructuring cursors this script left open, one per
    /// `OpIteratorInit` without its close yet. Nested patterns stack, so a
    /// default expression that destructures again opens its own cursor on
    /// top of the one being served.
    std::vector<std::unique_ptr<IterationCursor>> m_iterators;
    /// Active object-destructuring states, keeping each coerced source and its
    /// picked property keys off the operand stack while patterns bind locals.
    std::vector<ObjectPatternState> m_object_patterns;
    std::unordered_map<std::string, JsValue> m_globals;
    std::shared_ptr<Document> m_document;
};

} // namespace litebird
