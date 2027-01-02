#pragma once

#include "litebird/js/Bytecode.hpp"
#include "litebird/js/IterationCursor.hpp"
#include "litebird/js/JsValue.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/dom/Document.hpp"
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <memory>
#include <optional>
#include <string>

namespace litebird {

class JsInterpreter;
class VmMappedArguments;

bool js_with_has_binding(const JsValue& obj, const std::string& name);

struct CallFrame {
    const BytecodeFunction* function{nullptr};
    const uint8_t* ip{nullptr};
    size_t slots_offset{0};
    bool pushed_script_scope{false};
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
    ~VM();

    JsValue interpret(std::shared_ptr<BytecodeFunction> function);
    bool running() const { return !m_frames.empty(); }
    JsValue call_compiled(const JsValue& function, const std::vector<JsValue>& args,
                          const JsValue* this_val, const JsValue* new_target = nullptr);

    void set_global(const std::string& name, JsValue value);
    JsValue get_global(const std::string& name) const;
    void set_global_object(JsValue obj) { m_global_object = std::move(obj); }
    void clear_lexical_globals() {
        m_prior_lexical_globals.clear();
        m_lexical_globals.clear();
    }
    void add_prior_lexical_global(const std::string& name, bool is_const) {
        m_prior_lexical_globals[name] = is_const;
        m_lexical_globals[name] = is_const;
    }
    bool is_lexical_global(const std::string& name) const {
        return m_lexical_globals.find(name) != m_lexical_globals.end();
    }
    const std::unordered_map<std::string, JsValue>& globals() const { return m_globals; }
    std::unordered_map<std::string, JsValue>& globals() { return m_globals; }
    void set_document(std::shared_ptr<Document> doc);
    void set_interpreter(JsInterpreter* interpreter) { m_interpreter = interpreter; }

    void push(JsValue value);
    JsValue pop();
    const JsValue& peek(size_t distance = 0) const;

    GCStats collect_garbage();

private:
    friend class VmMappedArguments;
    void init_builtins();
    bool lookup_global_property(const std::string& name, JsValue& out_value) const;
    JsValue run(size_t stop_depth = 0);
    void enter_bytecode_frame(size_t frame_base, const BytecodeFunction* sub_fn,
                              const JsValue* receiver, const JsValue* new_target,
                              std::optional<JsValue> args_val);

    struct OpenUpvalue {
        JsValue cell;       // GC'd JS object representing this upvalue slot
        size_t frame_idx{0};
        size_t stack_slot{0};
        uint8_t local_slot{0};
    };
    struct UpvalueState {
        std::vector<OpenUpvalue> open;
        std::vector<JsValue>* stack{nullptr};
    };

    JsValue capture_upvalue(size_t frame_idx, size_t stack_slot, uint8_t local_slot);
    void close_upvalues(size_t from_slot);
    OpenUpvalue* find_open_upvalue(const JsValue& cell);
    JsValue read_upvalue(const JsValue& callee, uint8_t idx, bool checked, const std::string* name);
    void write_upvalue(const JsValue& callee, uint8_t idx, const JsValue& value,
                       bool checked, const std::string* name);
    void init_upvalue_or_local(size_t frame_idx, uint8_t is_local, uint8_t idx, const JsValue& value);
    void initialize_vm_fields(const JsValue& ctor, const JsValue& instance);

    struct ObjectPatternState {
        JsValue source;
        std::vector<std::string> used;
        bool track_used{false};
    };

    struct ForInState {
        // The enumerated object, kept so each step can ask HasProperty
        // afresh (§7.4.9): a key deleted before its turn is skipped
        // (Phase 1757). Rooted with the object-pattern sources.
        JsValue subject;
        std::vector<std::string> keys;
        size_t index{0};
    };

    struct Handler {
        size_t frame_depth;
        size_t stack_size;
        size_t iterator_count;
        size_t object_pattern_count;
        size_t for_in_count;
        const uint8_t* target;
    };
    std::vector<Handler> m_handlers;
    std::vector<CallFrame> m_frames;
    std::vector<JsValue> m_stack;
    /// Currently open closure upvalues, sorted ascending by stack_slot so
    /// closing everything at or above `from_slot` pops from the back.
    std::shared_ptr<UpvalueState> m_upvalue_state;
    /// The array-destructuring cursors this script left open, one per
    /// `OpIteratorInit` without its close yet. Nested patterns stack, so a
    /// default expression that destructures again opens its own cursor on
    /// top of the one being served.
    std::vector<std::unique_ptr<IterationCursor>> m_iterators;
    /// Active object-destructuring states, keeping each coerced source and its
    /// picked property keys off the operand stack while patterns bind locals.
    std::vector<ObjectPatternState> m_object_patterns;
    /// Active `for...in` key cursors, cleaned up on break/return/exception.
    std::vector<ForInState> m_for_in_states;
    std::unordered_map<std::string, JsValue> m_globals;
    std::unordered_map<std::string, bool> m_lexical_globals;
    std::unordered_map<std::string, bool> m_prior_lexical_globals;
    std::unordered_set<std::string> m_nonconfigurable_globals;
    JsValue m_global_object;
    uint64_t m_next_private_id{0};
    std::shared_ptr<Document> m_document;
    JsInterpreter* m_interpreter{nullptr};
};

} // namespace litebird
