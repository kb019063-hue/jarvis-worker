#include "litebird/js/VM.hpp"
#include "litebird/common/TerminalText.hpp"
#include "litebird/js/BigInt.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/IterationCursor.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/js/CacheStorage.hpp"
#include "litebird/js/DomWebrtcBindings.hpp"
#include "litebird/js/ServiceWorker.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/js/Json.hpp"
#include "litebird/js/Storage.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/net/Fetch.hpp"
#include "litebird/net/WebSocket.hpp"
#include "litebird/js/Worker.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace litebird {
// ECMA-262 §7.3.24, the same routine the tree-walker's object literal and
// object rest destructuring call. Declared here rather than in JsOps.hpp
// because that header is another open pull request's (#366); the definition
// stays in JsEval.cpp.
void copy_data_properties(JsValue& target, const JsValue& source,
                          const std::vector<std::string>* excluded);
std::string js_defined_name(const std::string& key, const JsValue* computed, const char* prefix);
std::string js_delete_refusal_message(const JsValue& base, const std::string& key);

namespace {

JsValue vm_to_numeric(const JsValue& value) {
    JsValue prim = js_to_primitive(value, JsPrimitiveHint::Number);
    if (prim.is_bigint()) return prim;
    return JsValue::make_number(js_to_number(prim));
}

JsValue vm_apply_numeric_binary(OpCode op, const JsValue& ln, const JsValue& rn) {
    if (ln.is_bigint() || rn.is_bigint()) {
        if (ln.is_bigint() && rn.is_bigint()) {
            const BigIntData& l = *ln.big_int_value();
            const BigIntData& r = *rn.big_int_value();
            switch (op) {
                case OpCode::OpSubtract: return bigint_sub(l, r);
                case OpCode::OpMultiply: return bigint_mul(l, r);
                case OpCode::OpDivide:   return bigint_divmod(l, r, nullptr);
                case OpCode::OpModulo: {
                    BigIntData remainder;
                    bigint_divmod(l, r, &remainder);
                    return bigint_make(remainder.negative, std::move(remainder.limbs));
                }
                case OpCode::OpPower:      return bigint_pow(l, r);
                case OpCode::OpBitAnd:     return bigint_bit_and(l, r);
                case OpCode::OpBitOr:      return bigint_bit_or(l, r);
                case OpCode::OpBitXor:     return bigint_bit_xor(l, r);
                case OpCode::OpShiftLeft:  return bigint_shift_left(l, r);
                case OpCode::OpShiftRight: return bigint_shift_right(l, r);
                case OpCode::OpShiftRightUnsigned:
                    js_throw_type_error("BigInts have no unsigned right shift, use >> instead");
                default: break;
            }
        }
        js_throw_type_error("Cannot mix BigInt and other types, use explicit conversions");
    }

    const double nl = ln.number_val;
    const double nr = rn.number_val;
    switch (op) {
        case OpCode::OpSubtract: return JsValue::make_number(nl - nr);
        case OpCode::OpMultiply: return JsValue::make_number(nl * nr);
        case OpCode::OpDivide:   return JsValue::make_number(nl / nr);
        case OpCode::OpModulo:   return JsValue::make_number(std::fmod(nl, nr));
        case OpCode::OpPower:
            if (std::isnan(nr) || (std::fabs(nl) == 1.0 && std::isinf(nr))) {
                return JsValue::make_number(std::numeric_limits<double>::quiet_NaN());
            }
            return JsValue::make_number(std::pow(nl, nr));
        case OpCode::OpBitAnd: return JsValue::make_number(js_to_int32(nl) & js_to_int32(nr));
        case OpCode::OpBitOr:  return JsValue::make_number(js_to_int32(nl) | js_to_int32(nr));
        case OpCode::OpBitXor: return JsValue::make_number(js_to_int32(nl) ^ js_to_int32(nr));
        case OpCode::OpShiftLeft: {
            uint32_t value = js_to_uint32(nl);
            uint32_t count = js_to_uint32(nr) & 31u;
            return JsValue::make_number(static_cast<int32_t>(value << count));
        }
        case OpCode::OpShiftRight: {
            int32_t value = js_to_int32(nl);
            uint32_t count = js_to_uint32(nr) & 31u;
            int32_t shifted = value < 0 ? ~(~value >> count) : value >> count;
            return JsValue::make_number(shifted);
        }
        case OpCode::OpShiftRightUnsigned: {
            uint32_t value = js_to_uint32(nl);
            uint32_t count = js_to_uint32(nr) & 31u;
            return JsValue::make_number(value >> count);
        }
        default:
            return JsValue::make_undefined();
    }
}

[[noreturn]] void vm_throw_tdz(const std::string& name) {
    if (name == "this") {
        js_throw_error(JsErrorKind::ReferenceError,
                       "Must call super constructor in derived class before accessing 'this' or returning from "
                       "derived constructor");
    }
    js_throw_error(JsErrorKind::ReferenceError, "Cannot access '" + name + "' before initialization");
}

void vm_set_function_name(JsValue& fn, const std::string& name) {
    if (fn.type != JsType::Function) return;
    if (auto* fd = const_cast<JsValue::FunctionData*>(fn.function_data())) {
        fd->name = name;
    }
    if (JsObject* cell = fn.property_cell(true)) {
        auto& entry = cell->properties.entry("name");
        entry.second = JsValue::make_string(name);
        entry.flags = PropertyMap::Configurable;
    }
}

JsValue vm_super_base_of(const JsValue& home) {
    if (!home.is_object_like()) {
        js_throw_error(JsErrorKind::SyntaxError, "'super' keyword unexpected here");
    }
    JsObject* proto = home.prototype_object();
    return proto ? JsValue::make_object(proto) : JsValue::make_null();
}

}  // namespace

class VmMappedArguments : public JsExotic, public std::enable_shared_from_this<VmMappedArguments> {
public:
    VmMappedArguments(std::weak_ptr<VM::UpvalueState> state, std::vector<JsValue> cells)
        : m_state(std::move(state)), m_cells(std::move(cells)) {}

    void trace(Heap& heap) override {
        const long holders = weak_from_this().use_count();
        for (const JsValue& cell : m_cells) {
            if (cell.object_val) heap.mark_held_value(cell, holders);
        }
    }

    bool get(JsObject*, const std::string& name, JsValue& out) override {
        const JsValue* cell = mapped_cell(mapped_index(name));
        if (!cell) return false;
        out = read_cell(*cell);
        return true;
    }

    SetResult set(JsObject* self, const std::string& name, const JsValue& value) override {
        const size_t index = mapped_index(name);
        JsValue* cell = mapped_cell(index);
        if (!cell) return SetResult::NotHandled;
        if (self != nullptr && self->frozen) return SetResult::Refused;
        write_cell(*cell, value);
        if (self != nullptr && index < self->array_elements.size()) {
            if (self->has_accessors) {
                if (auto it = self->properties.find(name); it != self->properties.end()) {
                    it->second = value;
                    return SetResult::Handled;
                }
            }
            if (!self->array_holes || !self->array_holes->empty_slot(index)) {
                self->array_elements[index] = value;
            }
        }
        return SetResult::Handled;
    }

    bool has(JsObject*, const std::string& name) override {
        return mapped_cell(mapped_index(name)) != nullptr;
    }

    bool remove(JsObject* self, const std::string& name, bool& result) override {
        const size_t index = mapped_index(name);
        if (index >= m_cells.size() || !m_cells[index].is_object_like()) return false;
        if (self != nullptr) {
            if (self->frozen || self->sealed) {
                result = false;
                return true;
            }
            if (auto it = self->properties.find(name); it != self->properties.end()) {
                if (!(it->flags & PropertyMap::Configurable)) {
                    result = false;
                    return true;
                }
            }
            m_cells[index] = JsValue::make_undefined();
            result = true;
            return false;
        }
        m_cells[index] = JsValue::make_undefined();
        result = true;
        return true;
    }

    bool owns_place(JsObject*, const std::string& name) override {
        return mapped_cell(mapped_index(name)) != nullptr;
    }

    Definition defining(JsObject* self, const std::string& name,
                        const PropertyDefinition& definition) override {
        const size_t index = mapped_index(name);
        JsValue* cell = mapped_cell(index);
        if (!cell) return Definition::NotMine;
        if (definition.accessor) {
            m_cells[index] = JsValue::make_undefined();
            return Definition::Given;
        }
        if (definition.unwritable) {
            const JsValue kept = definition.value != nullptr ? *definition.value : read_cell(*cell);
            unmap(self, name, index, kept);
            return Definition::Given;
        }
        if (definition.value != nullptr) write_cell(*cell, *definition.value);
        if (self != nullptr &&
            (definition.enumerable.has_value() || definition.configurable.has_value())) {
            if (index < self->array_elements.size()) {
                JsValue::make_object(self).set_array_hole(index);
            }
            self->has_accessors = true;
            auto existing = self->properties.find(name);
            uint8_t flags = existing != self->properties.end()
                ? static_cast<uint8_t>((existing->flags | PropertyMap::Writable) & ~PropertyMap::Accessor)
                : static_cast<uint8_t>(PropertyMap::Writable | PropertyMap::Enumerable |
                                       PropertyMap::Configurable);
            if (definition.enumerable.has_value()) {
                if (*definition.enumerable) flags = static_cast<uint8_t>(flags | PropertyMap::Enumerable);
                else flags = static_cast<uint8_t>(flags & ~PropertyMap::Enumerable);
            }
            if (definition.configurable.has_value()) {
                if (*definition.configurable) flags = static_cast<uint8_t>(flags | PropertyMap::Configurable);
                else flags = static_cast<uint8_t>(flags & ~PropertyMap::Configurable);
            }
            auto& entry = self->properties.entry(name);
            entry.second = JsValue::make_undefined();
            entry.setter.reset();
            entry.flags = flags;
        }
        return Definition::Kept;
    }

    bool host_value(JsObject*, const std::string& name, JsValue& value) override {
        const JsValue* cell = mapped_cell(mapped_index(name));
        if (!cell) return false;
        value = read_cell(*cell);
        return true;
    }

    void keys(JsObject*, std::vector<std::string>&) override {}

private:
    static size_t mapped_index(const std::string& name) {
        if (name.empty() || name.size() > 10) return static_cast<size_t>(-1);
        size_t index = 0;
        for (const char c : name) {
            if (c < '0' || c > '9') return static_cast<size_t>(-1);
            index = index * 10 + static_cast<size_t>(c - '0');
        }
        if (name.size() > 1 && name[0] == '0') return static_cast<size_t>(-1);
        return index;
    }

    JsValue* mapped_cell(size_t index) {
        if (index >= m_cells.size() || !m_cells[index].is_object_like()) return nullptr;
        return &m_cells[index];
    }

    JsValue read_cell(const JsValue& cell) const {
        if (auto st = m_state.lock(); st && st->stack) {
            const void* id = cell.identity();
            for (size_t i = st->open.size(); i-- > 0;) {
                if (st->open[i].cell.identity() == id) {
                    const size_t slot = st->open[i].stack_slot;
                    if (slot < st->stack->size()) return (*st->stack)[slot];
                    break;
                }
            }
        }
        return cell.get_property("__v__");
    }

    void write_cell(JsValue& cell, const JsValue& value) {
        if (auto st = m_state.lock(); st && st->stack) {
            const void* id = cell.identity();
            for (size_t i = st->open.size(); i-- > 0;) {
                if (st->open[i].cell.identity() == id) {
                    const size_t slot = st->open[i].stack_slot;
                    if (slot < st->stack->size()) {
                        (*st->stack)[slot] = value;
                        return;
                    }
                    break;
                }
            }
        }
        cell.define_property("__v__", value, PropertyMap::Writable);
    }

    void unmap(JsObject* self, const std::string& name, size_t index, const JsValue& kept) {
        if (JsValue* cell = mapped_cell(index)) write_cell(*cell, kept);
        if (self != nullptr && index < self->array_elements.size()) {
            JsValue::make_object(self).set_array_hole(index);
            self->has_accessors = true;
            self->properties.entry(name).second = kept;
        } else if (self != nullptr) {
            self->has_accessors = true;
            self->properties.entry(name).second = kept;
        }
        if (index < m_cells.size()) m_cells[index] = JsValue::make_undefined();
    }

    std::weak_ptr<VM::UpvalueState> m_state;
    std::vector<JsValue> m_cells;
};


VM::VM(std::shared_ptr<Document> doc)
    : m_upvalue_state(std::make_shared<UpvalueState>()), m_document(std::move(doc)) {
    m_upvalue_state->stack = &m_stack;
    m_stack.reserve(2048);
    m_frames.reserve(64);
    init_builtins();
}

VM::~VM() {
    if (m_upvalue_state) {
        m_upvalue_state->open.clear();
        m_upvalue_state->stack = nullptr;
    }
}

void VM::set_document(std::shared_ptr<Document> doc) {
    m_document = std::move(doc);
    init_builtins();
}

void VM::set_global(const std::string& name, JsValue value) {
    m_globals[name] = std::move(value);
}

JsValue VM::get_global(const std::string& name) const {
    auto it = m_globals.find(name);
    return it != m_globals.end() ? it->second : JsValue::make_undefined();
}

void VM::push(JsValue value) {
    m_stack.push_back(std::move(value));
}

JsValue VM::pop() {
    if (m_stack.empty()) {
        return JsValue::make_undefined();
    }
    JsValue val = std::move(m_stack.back());
    m_stack.pop_back();
    return val;
}

const JsValue& VM::peek(size_t distance) const {
    if (distance >= m_stack.size()) {
        static JsValue undef = JsValue::make_undefined();
        return undef;
    }
    return m_stack[m_stack.size() - 1 - distance];
}

GCStats VM::collect_garbage() {
    std::vector<JsValue*> roots;
    const auto& open_uv = m_upvalue_state->open;
    roots.reserve(m_stack.size() + m_globals.size() + m_object_patterns.size() + open_uv.size());
    for (auto& v : m_stack) {
        roots.push_back(&v);
    }
    for (auto& [k, v] : m_globals) {
        roots.push_back(&v);
    }
    for (auto& state : m_object_patterns) {
        roots.push_back(&state.source);
    }
    for (auto& state : m_for_in_states) {
        roots.push_back(&state.subject);
    }
    for (auto& uv : m_upvalue_state->open) {
        roots.push_back(&uv.cell);
    }
    if (m_global_object.is_object_like()) {
        roots.push_back(&m_global_object);
    }
    return Heap::default_heap().collect_garbage(roots);
}

bool VM::lookup_global_property(const std::string& name, JsValue& out_value) const {
    if (JsObject* global = m_global_object.object_val) {
        int guard = 0;
        for (JsObject* obj = global; obj && guard < 128; obj = obj->prototype, ++guard) {
            auto it = obj->properties.find(name);
            if (it == obj->properties.end()) continue;
            if (it->flags & PropertyMap::Accessor) {
                out_value = it->second.is_function() ? it->second.call_with_this(m_global_object, {})
                                                     : JsValue::make_undefined();
                return true;
            }
            out_value = it->second;
            return true;
        }
        if (global->exotic) {
            JsValue computed;
            if (global->exotic->get(global, name, computed) || global->exotic->get_last(global, name, computed)) {
                out_value = std::move(computed);
                return true;
            }
        }
        if (global->lookup_fallback && (*global->lookup_fallback)(name, out_value)) {
            return true;
        }
    }
    return false;
}

JsValue VM::capture_upvalue(size_t frame_idx, size_t stack_slot, uint8_t local_slot) {
    auto& open_uv = m_upvalue_state->open;
    size_t pos = open_uv.size();
    while (pos > 0 && open_uv[pos - 1].stack_slot > stack_slot) {
        --pos;
    }
    if (pos > 0 && open_uv[pos - 1].stack_slot == stack_slot) {
        return open_uv[pos - 1].cell;
    }
    JsValue cell = JsValue::make_object();
    open_uv.insert(open_uv.begin() + static_cast<ptrdiff_t>(pos),
                   OpenUpvalue{cell, frame_idx, stack_slot, local_slot});
    return cell;
}

void VM::close_upvalues(size_t from_slot) {
    auto& open_uv = m_upvalue_state->open;
    while (!open_uv.empty() && open_uv.back().stack_slot >= from_slot) {
        OpenUpvalue uv = std::move(open_uv.back());
        open_uv.pop_back();
        JsValue val = uv.stack_slot < m_stack.size() ? m_stack[uv.stack_slot] : JsValue::make_undefined();
        const bool tdz = uv.frame_idx < m_frames.size() ? m_frames[uv.frame_idx].is_tdz(uv.local_slot) : false;
        const bool cst = uv.frame_idx < m_frames.size() ? m_frames[uv.frame_idx].is_const(uv.local_slot) : false;
        uv.cell.define_property("__v__", std::move(val), PropertyMap::Writable);
        uv.cell.define_property("__tdz__", JsValue::make_boolean(tdz), PropertyMap::Writable);
        uv.cell.define_property("__const__", JsValue::make_boolean(cst), PropertyMap::Writable);
    }
}

VM::OpenUpvalue* VM::find_open_upvalue(const JsValue& cell) {
    const void* id = cell.identity();
    auto& open_uv = m_upvalue_state->open;
    for (size_t i = open_uv.size(); i-- > 0;) {
        if (open_uv[i].cell.identity() == id) {
            return &open_uv[i];
        }
    }
    return nullptr;
}

JsValue VM::read_upvalue(const JsValue& callee, uint8_t idx, bool checked, const std::string* name) {
    JsValue upvals = callee.get_property("__upvalues__");
    if (!upvals.is_array()) {
        throw std::runtime_error("Closure missing upvalue storage");
    }
    const auto& elems = upvals.array_elements();
    if (idx >= elems.size()) {
        throw std::runtime_error("Upvalue index out of bounds");
    }
    JsValue cell = elems[idx];
    if (OpenUpvalue* uv = find_open_upvalue(cell)) {
        if (checked && m_frames[uv->frame_idx].is_tdz(uv->local_slot)) {
            vm_throw_tdz(name ? *name : std::string());
        }
        return m_stack[uv->stack_slot];
    }
    if (checked && cell.get_property("__tdz__").is_truthy()) {
        vm_throw_tdz(name ? *name : std::string());
    }
    return cell.get_property("__v__");
}

void VM::write_upvalue(const JsValue& callee, uint8_t idx, const JsValue& value,
                       bool checked, const std::string* name) {
    JsValue upvals = callee.get_property("__upvalues__");
    if (!upvals.is_array()) {
        throw std::runtime_error("Closure missing upvalue storage");
    }
    const auto& elems = upvals.array_elements();
    if (idx >= elems.size()) {
        throw std::runtime_error("Upvalue index out of bounds");
    }
    JsValue cell = elems[idx];
    if (OpenUpvalue* uv = find_open_upvalue(cell)) {
        if (checked && m_frames[uv->frame_idx].is_tdz(uv->local_slot)) {
            vm_throw_tdz(name ? *name : std::string());
        }
        if (checked && m_frames[uv->frame_idx].is_const(uv->local_slot)) {
            js_throw_type_error("Assignment to constant variable.");
        }
        m_stack[uv->stack_slot] = value;
        return;
    }
    if (checked && cell.get_property("__tdz__").is_truthy()) {
        vm_throw_tdz(name ? *name : std::string());
    }
    if (checked && cell.get_property("__const__").is_truthy()) {
        js_throw_type_error("Assignment to constant variable.");
    }
    cell.define_property("__v__", value, PropertyMap::Writable);
}

void VM::init_upvalue_or_local(size_t frame_idx, uint8_t is_local, uint8_t idx, const JsValue& value) {
    if (is_local) {
        m_stack[m_frames[frame_idx].slots_offset + idx] = value;
        m_frames[frame_idx].set_tdz(idx, false);
        return;
    }
    const JsValue& callee = m_stack[m_frames[frame_idx].slots_offset];
    JsValue upvals = callee.get_property("__upvalues__");
    if (!upvals.is_array()) throw std::runtime_error("Closure missing upvalue storage");
    const auto& elems = upvals.array_elements();
    if (idx >= elems.size()) throw std::runtime_error("Upvalue index out of bounds");
    JsValue cell = elems[idx];
    if (OpenUpvalue* uv = find_open_upvalue(cell)) {
        m_stack[uv->stack_slot] = value;
        m_frames[uv->frame_idx].set_tdz(uv->local_slot, false);
        return;
    }
    cell.define_property("__v__", value, PropertyMap::Writable);
    cell.define_property("__tdz__", JsValue::make_boolean(false), PropertyMap::Writable);
}

void VM::initialize_vm_fields(const JsValue& ctor, const JsValue& instance) {
    if (!instance.is_object_like()) return;
    JsObject* ctor_cell = ctor.property_cell();
    if (!ctor_cell) return;
    const size_t root_base = m_stack.size();
    push(ctor);
    push(instance);
    struct StackGuard {
        std::vector<JsValue>& s;
        size_t base;
        ~StackGuard() { if (s.size() > base) s.resize(base); }
    } guard{m_stack, root_base};

    if (auto* privates_slot = ctor_cell->find_slot("privates")) {
        JsValue privates = *privates_slot;
        push(privates);
        for (const auto& row : privates.array_elements()) {
            const auto& parts = row.array_elements();
            if (parts.size() < 4) continue;
            const std::string key = parts[0].string_val.str();
            JsValue target = instance;
            if (parts[3].is_truthy()) {
                target.define_private_accessor(key, parts[1], parts[2], PropertyMap::Configurable);
            } else {
                target.define_private(key, parts[1], PropertyMap::Configurable);
            }
        }
    }

    auto* fields_slot = ctor_cell->find_slot("vm_fields");
    if (!fields_slot) return;
    JsValue fields = *fields_slot;
    push(fields);
    JsValue target = instance;
    for (const auto& entry : fields.array_elements()) {
        const auto& parts = entry.array_elements();
        if (parts.size() < 6) continue;
        const std::string key = parts[0].string_val.str();
        const JsValue& raw_key = parts[1];
        const JsValue& init_fn = parts[2];
        const bool is_private = parts[3].is_truthy();
        const bool takes_hint = parts[5].is_truthy();
        JsValue value = JsValue::make_undefined();
        if (init_fn.is_function()) {
            if (takes_hint) {
                value = init_fn.call_with_this(instance, {raw_key});
            } else {
                value = init_fn.call_with_this(instance, {});
            }
        }
        if (is_private) {
            target.define_private(key, value, PropertyMap::Default);
            continue;
        }
        if (js_value_is_proxy(target)) {
            JsValue descriptor = JsValue::make_object();
            descriptor.set_property("value", value);
            descriptor.set_property("writable", JsValue::make_boolean(true));
            descriptor.set_property("enumerable", JsValue::make_boolean(true));
            descriptor.set_property("configurable", JsValue::make_boolean(true));
            define_from_descriptor(target, key, descriptor, /*should_throw=*/true);
        } else if (!target.create_data_property(key, value)) {
            js_throw_type_error("Cannot add a field, object is not extensible");
        }
    }
}

void VM::init_builtins() {
    // gc function
    set_global("gc", JsValue::make_native_function([this](const std::vector<JsValue>&) {
        auto stats = collect_garbage();
        JsValue res = JsValue::make_object();
        res.set_property("total_cells", JsValue::make_number(stats.total_cells));
        res.set_property("alive_cells", JsValue::make_number(stats.alive_cells));
        res.set_property("collected_cells", JsValue::make_number(stats.collected_cells));
        res.set_property("bytes_allocated", JsValue::make_number(stats.bytes_allocated));
        res.set_property("collections_count", JsValue::make_number(stats.collections_count));
        return res;
    }));

    // As in the tree-walker console, filter page-controlled text only at
    // the output boundary; the program-owned ANSI prefixes are unchanged.
    JsValue console_obj = JsValue::make_object();
    console_obj.set_property("log", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        for (size_t i = 0; i < args.size(); ++i) {
            std::cout << terminal_safe(js_output_text(args[i].to_string())) << (i + 1 < args.size() ? " " : "");
        }
        std::cout << std::endl;
        return JsValue::make_undefined();
    }));
    console_obj.set_property("warn", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        std::cout << "\033[33m[WARN] ";
        for (const auto& a : args) std::cout << terminal_safe(js_output_text(a.to_string())) << " ";
        std::cout << "\033[0m" << std::endl;
        return JsValue::make_undefined();
    }));
    console_obj.set_property("error", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        std::cerr << "\033[31m[ERROR] ";
        for (const auto& a : args) std::cerr << terminal_safe(js_output_text(a.to_string())) << " ";
        std::cerr << "\033[0m" << std::endl;
        return JsValue::make_undefined();
    }));
    set_global("console", console_obj);

    // Math object
    JsValue math_obj = JsValue::make_object();
    math_obj.set_property("PI", JsValue::make_number(3.141592653589793));
    math_obj.set_property("floor", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        return JsValue::make_number(args.empty() ? 0.0 : std::floor(args[0].to_number()));
    }));
    math_obj.set_property("ceil", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        return JsValue::make_number(args.empty() ? 0.0 : std::ceil(args[0].to_number()));
    }));
    math_obj.set_property("round", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        return JsValue::make_number(args.empty() ? 0.0 : std::round(args[0].to_number()));
    }));
    math_obj.set_property("abs", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        return JsValue::make_number(args.empty() ? 0.0 : std::abs(args[0].to_number()));
    }));
    set_global("Math", math_obj);

    // Web Storage API
    JsValue local_store = Storage::local_storage().to_js_value();
    JsValue session_store = Storage::session_storage().to_js_value();
    set_global("localStorage", local_store);
    set_global("sessionStorage", session_store);

    JsValue win_obj = JsValue::make_object();
    win_obj.set_property("localStorage", local_store);
    win_obj.set_property("sessionStorage", session_store);

    JsValue raf = JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (args.empty()) return JsValue::make_number(0);
        JsValue callback = args[0];
        uint32_t id = EventLoop::default_loop().set_timeout([callback]() {
            callback.call({JsValue::make_number(16.0)});
        }, 16);
        return JsValue::make_number(id);
    });
    set_global("requestAnimationFrame", raf);
    win_obj.set_property("requestAnimationFrame", raf);

    set_global("window", win_obj);

    // document object
    if (m_document) {
        JsValue doc_obj = JsValue::make_object();
        doc_obj.set_property("title", JsValue::make_string(m_document->title()));
        doc_obj.set_property("cookie", JsValue::make_string(CookieJar::default_jar().get_document_cookie()));
        doc_obj.set_property("getElementById", JsValue::make_native_function([this](const std::vector<JsValue>& args) {
            if (args.empty() || !m_document) return JsValue::make_null();
            auto el = m_document->get_element_by_id(args[0].to_string());
            if (el) {
                return JsValue::make_dom_node(el);
            }
            return JsValue::make_null();
        }));
        set_global("document", doc_obj);
    }

    // setTimeout(callback, delay)
    set_global("setTimeout", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (args.empty()) return JsValue::make_number(0);
        JsValue callback = args[0];
        int delay = (args.size() > 1) ? static_cast<int>(args[1].to_number()) : 0;
        uint32_t id = EventLoop::default_loop().set_timeout([callback]() {
            callback.call({});
        }, delay);
        return JsValue::make_number(id);
    }));

    // setInterval(callback, interval)
    set_global("setInterval", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (args.empty()) return JsValue::make_number(0);
        JsValue callback = args[0];
        int interval = (args.size() > 1) ? static_cast<int>(args[1].to_number()) : 0;
        uint32_t id = EventLoop::default_loop().set_interval([callback]() {
            callback.call({});
        }, interval);
        return JsValue::make_number(id);
    }));

    // clearTimeout(id)
    set_global("clearTimeout", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (!args.empty()) {
            EventLoop::default_loop().clear_timer(static_cast<uint32_t>(args[0].to_number()));
        }
        return JsValue::make_undefined();
    }));

    // clearInterval(id)
    set_global("clearInterval", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (!args.empty()) {
            EventLoop::default_loop().clear_timer(static_cast<uint32_t>(args[0].to_number()));
        }
        return JsValue::make_undefined();
    }));

    // Object built-ins
    JsValue object_obj = JsValue::make_object();
    // A prototype can be a function as well as an object, and a function has
    // a prototype: the same three calls the interpreter's Object makes
    // (JsValue::as_prototype, prototype_object, js_set_prototype).
    object_obj.set_property("create", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        JsValue obj = JsValue::make_object();
        if (!args.empty() && args[0].is_object_like()) {
            if (JsObject* proto = args[0].as_prototype()) obj.object_val->prototype = proto;
        }
        return obj;
    }));
    object_obj.set_property("getPrototypeOf", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (!args.empty() && args[0].is_object_like()) {
            if (JsObject* proto = args[0].prototype_object()) return JsValue::make_object(proto);
        }
        return JsValue::make_null();
    }));
    object_obj.set_property("setPrototypeOf", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (args.size() >= 2 && args[0].is_object_like()) {
            JsObject* target = args[0].is_function() ? args[0].function_cell() : args[0].property_cell();
            // A link that would close a loop is not made (js_set_prototype says no).
            if (target && args[1].is_object_like()) {
                js_set_prototype(target, args[1].as_prototype());
            } else if (target && args[1].type == JsType::Null) {
                js_set_prototype(target, nullptr);
            }
        }
        return args.empty() ? JsValue::make_undefined() : args[0];
    }));
    set_global("Object", object_obj);

    // Array built-ins
    JsValue array_ctor = JsValue::make_native_function([](const std::vector<JsValue>& args) {
        return JsValue::make_array(args);
    });
    array_ctor.set_property("isArray", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (!args.empty()) {
            return JsValue::make_boolean(args[0].is_array());
        }
        return JsValue::make_boolean(false);
    }));
    set_global("Array", array_ctor);

    // Promise built-in
    set_global("Promise", Promise::create_constructor());

    // JSON built-in
    JsValue json_obj = JsValue::make_object();
    json_obj.set_property("parse", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (args.empty()) return JsValue::make_undefined();
        try {
            return Json::parse(args[0].to_string());
        } catch (const std::exception& ex) {
            std::cerr << "JSON.parse Error: " << ex.what() << std::endl;
            return JsValue::make_null();
        }
    }));
    json_obj.set_property("stringify", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (args.empty()) return JsValue::make_undefined();
        return JsValue::make_string(Json::stringify(args[0]));
    }));
    set_global("JSON", json_obj);

    // fetch, Headers, Response built-ins. The bytecode VM has no window of
    // its own; its document address is the origin, and there is no <base>.
    auto document = m_document;
    auto request_context = [document]() -> ResourceRequestContext {
        ResourceRequestContext context;
        context.document_url = document ? document->url() : "about:blank";
        context.base_url = context.document_url;
        return context;
    };
    set_global("Headers", HeadersObject::create_constructor());
    set_global("Response", ResponseObject::create_constructor(request_context));
    set_global("Request", RequestObject::create_constructor(request_context));
    set_global("fetch", JsValue::make_native_function(
        [request_context](const std::vector<JsValue>& args) {
            return FetchAPI::fetch(args, request_context());
        }));

    // The Cache Storage API (Phase 1491), as in the interpreter's realm.
    {
        auto cache_globals = make_cache_storage_globals(
            cache_origin_key(request_context().document_url), request_context);
        set_global("CacheStorage", cache_globals.storage_ctor);
        set_global("Cache", cache_globals.cache_ctor);
        set_global("caches", cache_globals.caches);
        win_obj.set_property("CacheStorage", cache_globals.storage_ctor);
        win_obj.set_property("Cache", cache_globals.cache_ctor);
        win_obj.set_property("caches", cache_globals.caches);
    }
    {
        auto sw_globals = install_service_worker_builtins();
        set_global("ServiceWorkerRegistration", sw_globals.registration_ctor);
        set_global("ServiceWorker", sw_globals.worker_ctor);
        win_obj.set_property("ServiceWorkerRegistration", sw_globals.registration_ctor);
        win_obj.set_property("ServiceWorker", sw_globals.worker_ctor);
    }

    // WebRTC (docs/tasks/1368-webrtc-does-not-exist.md), as in the
    // interpreter's realm: Window exposes all six interfaces; worker realms
    // expose only RTCDataChannel.
    {
        auto webrtc_globals = make_webrtc_globals();
        if (document) {
            for (const auto& [name, value] : std::initializer_list<std::pair<const char*, JsValue>>{
                     {"RTCPeerConnection", webrtc_globals.peer_connection_ctor},
                     {"RTCSessionDescription", webrtc_globals.session_description_ctor},
                     {"RTCIceCandidate", webrtc_globals.ice_candidate_ctor},
                     {"RTCDataChannel", webrtc_globals.data_channel_ctor},
                     {"RTCError", webrtc_globals.rtc_error_ctor},
                     {"RTCErrorEvent", webrtc_globals.rtc_error_event_ctor}}) {
                set_global(name, value);
                win_obj.set_property(name, value);
            }
        } else {
            set_global("RTCDataChannel", webrtc_globals.data_channel_ctor);
            win_obj.set_property("RTCDataChannel", webrtc_globals.data_channel_ctor);
        }
    }

    // URL & URLSearchParams built-ins
    set_global("URLSearchParams", dom::current_realm().ctor("URLSearchParams"));
    set_global("URL", dom::current_realm().ctor("URL"));

    // Worker built-in
    set_global("Worker", WorkerObject::create_constructor(request_context));

    // WebSocket built-in
    auto ws_context = [document]() -> WebSocketContext {
        WebSocketContext ctx;
        if (!document) {
            ctx.document_url = "about:blank";
            ctx.base_url = "about:blank";
            ctx.opaque_origin = true;
            return ctx;
        }
        ctx.opaque_origin = document->has_opaque_origin();
        ctx.document_url = document->url();
        if ((ctx.document_url == "about:srcdoc" || ctx.document_url == "about:blank") &&
            !document->inherited_origin_url().empty() && !document->has_opaque_origin()) {
            ctx.document_url = document->inherited_origin_url();
        }
        ctx.base_url = ctx.document_url;
        return ctx;
    };
    set_global("WebSocket", WebSocketObject::create_constructor(ws_context));

    // Map Constructor
    JsValue map_ctor = JsValue::make_native_function([](const std::vector<JsValue>& args) {
        JsValue map_inst = JsValue::make_object();
        auto map_store = std::make_shared<std::vector<std::pair<std::string, JsValue>>>();

        map_inst.set_property("__get_size__", JsValue::make_native_function([map_store](const std::vector<JsValue>&) {
            return JsValue::make_number(map_store->size());
        }));

        // The instance travels through the payload, not the lambda: a
        // JsValue inside the std::function roots the instance for ever
        // through the method that lives on it (finding 792).
        JsValue set_fn = JsValue::make_native_function([map_store](const std::vector<JsValue>& sargs) {
            JsValue map_inst = JsValue::current_captured()[0];
            if (!sargs.empty()) {
                std::string k = sargs[0].to_string();
                JsValue v = (sargs.size() > 1) ? sargs[1] : JsValue::make_undefined();
                bool found = false;
                for (auto& pair : *map_store) {
                    if (pair.first == k) {
                        pair.second = v;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    map_store->emplace_back(k, v);
                }
            }
            return map_inst;
        });
        set_fn.set_payload_captured({map_inst});
        map_inst.set_property("set", set_fn);

        map_inst.set_property("get", JsValue::make_native_function([map_store](const std::vector<JsValue>& gargs) {
            if (gargs.empty()) return JsValue::make_undefined();
            std::string k = gargs[0].to_string();
            for (const auto& pair : *map_store) {
                if (pair.first == k) return pair.second;
            }
            return JsValue::make_undefined();
        }));

        map_inst.set_property("has", JsValue::make_native_function([map_store](const std::vector<JsValue>& hargs) {
            if (hargs.empty()) return JsValue::make_boolean(false);
            std::string k = hargs[0].to_string();
            for (const auto& pair : *map_store) {
                if (pair.first == k) return JsValue::make_boolean(true);
            }
            return JsValue::make_boolean(false);
        }));

        map_inst.set_property("delete", JsValue::make_native_function([map_store](const std::vector<JsValue>& dargs) {
            if (dargs.empty()) return JsValue::make_boolean(false);
            std::string k = dargs[0].to_string();
            for (auto it = map_store->begin(); it != map_store->end(); ++it) {
                if (it->first == k) {
                    map_store->erase(it);
                    return JsValue::make_boolean(true);
                }
            }
            return JsValue::make_boolean(false);
        }));

        map_inst.set_property("clear", JsValue::make_native_function([map_store](const std::vector<JsValue>&) {
            map_store->clear();
            return JsValue::make_undefined();
        }));

        if (!args.empty() && args[0].is_array()) {
            JsValue arr = args[0];
            double len = arr.get_property("length").to_number();
            for (size_t i = 0; i < static_cast<size_t>(len); ++i) {
                JsValue entry = arr.get_property(std::to_string(i));
                if (entry.is_array()) {
                    std::string ek = entry.get_property("0").to_string();
                    JsValue ev = entry.get_property("1");
                    map_store->emplace_back(ek, ev);
                }
            }
        }

        return map_inst;
    });
    set_global("Map", map_ctor);

    // Set Constructor
    JsValue set_ctor = JsValue::make_native_function([](const std::vector<JsValue>& args) {
        JsValue set_inst = JsValue::make_object();
        auto set_store = std::make_shared<std::vector<std::string>>();

        set_inst.set_property("__get_size__", JsValue::make_native_function([set_store](const std::vector<JsValue>&) {
            return JsValue::make_number(set_store->size());
        }));

        // The instance travels through the payload, not the lambda (finding
        // 792), for the same reason as Map's `set` above.
        JsValue add_fn = JsValue::make_native_function([set_store](const std::vector<JsValue>& sargs) {
            JsValue set_inst = JsValue::current_captured()[0];
            if (!sargs.empty()) {
                std::string k = sargs[0].to_string();
                if (std::find(set_store->begin(), set_store->end(), k) == set_store->end()) {
                    set_store->push_back(k);
                }
            }
            return set_inst;
        });
        add_fn.set_payload_captured({set_inst});
        set_inst.set_property("add", add_fn);

        set_inst.set_property("has", JsValue::make_native_function([set_store](const std::vector<JsValue>& hargs) {
            if (hargs.empty()) return JsValue::make_boolean(false);
            std::string k = hargs[0].to_string();
            bool found = (std::find(set_store->begin(), set_store->end(), k) != set_store->end());
            return JsValue::make_boolean(found);
        }));

        set_inst.set_property("delete", JsValue::make_native_function([set_store](const std::vector<JsValue>& dargs) {
            if (dargs.empty()) return JsValue::make_boolean(false);
            std::string k = dargs[0].to_string();
            auto it = std::find(set_store->begin(), set_store->end(), k);
            if (it != set_store->end()) {
                set_store->erase(it);
                return JsValue::make_boolean(true);
            }
            return JsValue::make_boolean(false);
        }));

        set_inst.set_property("clear", JsValue::make_native_function([set_store](const std::vector<JsValue>&) {
            set_store->clear();
            return JsValue::make_undefined();
        }));

        if (!args.empty() && args[0].is_array()) {
            JsValue arr = args[0];
            double len = arr.get_property("length").to_number();
            for (size_t i = 0; i < static_cast<size_t>(len); ++i) {
                std::string val = arr.get_property(std::to_string(i)).to_string();
                if (std::find(set_store->begin(), set_store->end(), val) == set_store->end()) {
                    set_store->push_back(val);
                }
            }
        }

        return set_inst;
    });
    set_global("Set", set_ctor);
}

JsValue VM::interpret(std::shared_ptr<BytecodeFunction> function) {
    if (!function) return JsValue::make_undefined();

    m_stack.clear();
    m_frames.clear();
    m_upvalue_state->open.clear();
    m_iterators.clear();
    m_object_patterns.clear();
    m_for_in_states.clear();
    m_handlers.clear();

    struct VmRootGuard {
        VM& vm;
        explicit VmRootGuard(VM& self) : vm(self) {
            Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
                for (auto& v : vm.m_stack) roots.push_back(&v);
                for (auto& state : vm.m_object_patterns) roots.push_back(&state.source);
                for (auto& state : vm.m_for_in_states) roots.push_back(&state.subject);
                for (auto& uv : vm.m_upvalue_state->open) roots.push_back(&uv.cell);
                if (vm.m_global_object.is_object_like()) roots.push_back(&vm.m_global_object);
            });
        }
        ~VmRootGuard() { Heap::default_heap().remove_root_provider(this); }
    } root_guard(*this);

    // Script vars exist before execution, including declarations in skipped
    // blocks and empty loops. Never overwrite an existing global value.
    m_lexical_globals = m_prior_lexical_globals;
    for (const auto& [name, is_const] : function->global_lexicals) {
        (void)is_const;
        m_lexical_globals[name] = false;
        m_globals.try_emplace(name, JsValue::make_undefined());
    }
    for (const auto& name : function->global_vars) {
        if (JsObject* global = m_global_object.object_val) {
            bool owned_in_env = false;
            if (global->own_property_hook) {
                (*global->own_property_hook)(name, /*remove=*/false, owned_in_env);
            }
            if (owned_in_env) continue;
            auto existing = global->properties.find(name);
            const bool moved_member = existing != global->properties.end() &&
                (existing->flags & PropertyMap::FromGlobalInterface);
            if (moved_member || existing == global->properties.end()) {
                m_global_object.define_property(name, JsValue::make_undefined(),
                                                PropertyMap::Writable | PropertyMap::Enumerable);
            }
        } else {
            m_nonconfigurable_globals.insert(name);
            if (m_globals.find(name) != m_globals.end()) continue;
            m_globals.try_emplace(name, JsValue::make_undefined());
        }
    }

    push(JsValue::make_undefined()); // slot 0 for main
    CallFrame frame;
    frame.function = function.get();
    frame.ip = function->chunk.code.data();
    frame.slots_offset = 0;
    m_frames.push_back(frame);

    // An abrupt completion (a default expression that throws, a getter, a
    // `return` that fails the close check) unwinds out of `run()` without
    // walking past the iterator any more than the tree-walker's bind_pattern
    // does: every cursor still open is told it will not be drained, quietly,
    // before the exception leaves the machine. `close_quietly` swallows what
    // the close itself says, which is the abrupt-completion rule (7.4.11).
    try {
        JsValue result = run();
        close_upvalues(0);
        m_upvalue_state->open.clear();
        m_lexical_globals = m_prior_lexical_globals;
        return result;
    } catch (...) {
        close_upvalues(0);
        m_upvalue_state->open.clear();
        m_lexical_globals = m_prior_lexical_globals;
        while (!m_iterators.empty()) {
            auto cursor = std::move(m_iterators.back());
            m_iterators.pop_back();
            // A failure of the iterator step does not trigger close;
            // enclosing patterns still close as their binding was abrupt.
            if (!cursor->next_threw()) cursor->close_quietly();
        }
        m_object_patterns.clear();
        m_for_in_states.clear();
        m_stack.clear();
        for (size_t fi = m_frames.size(); fi-- > 0;) {
            if (m_frames[fi].pushed_script_scope && m_interpreter) {
                m_interpreter->pop_script_or_module();
            }
        }
        m_frames.clear();
        m_handlers.clear();
        throw;
    }
}

void VM::enter_bytecode_frame(size_t frame_base, const BytecodeFunction* sub_fn,
                              const JsValue* receiver, const JsValue* new_target,
                              std::optional<JsValue> args_val) {
    if (sub_fn->is_class_constructor && !new_target) {
        const std::string& cname = sub_fn->has_own_name ? sub_fn->name : std::string();
        js_throw_type_error("Class constructor " + cname + " cannot be invoked without 'new'");
    }
    if (!sub_fn->is_arrow) {
        JsValue raw_this = receiver ? *receiver : JsValue::make_undefined();
        JsValue bound_this = (sub_fn->is_strict || raw_this.is_object_like())
            ? std::move(raw_this)
            : (raw_this.is_nullish() ? get_global("this") : js_to_object(raw_this));
        push(std::move(bound_this));
        push(new_target ? *new_target : JsValue::make_undefined());
    }
    if (sub_fn->needs_args_array) {
        push(args_val ? std::move(*args_val) : JsValue::make_array({}));
    }
    bool pushed_script_scope = false;
    if (m_interpreter) {
        if (const auto* fd = m_stack[frame_base].function_data(); fd && fd->script_or_module.has_script) {
            pushed_script_scope = m_interpreter->push_script_or_module(fd->script_or_module);
        }
    }
    CallFrame next_frame;
    next_frame.function = sub_fn;
    next_frame.ip = sub_fn->chunk.code.data();
    next_frame.slots_offset = frame_base;
    next_frame.pushed_script_scope = pushed_script_scope;
    m_frames.push_back(next_frame);
}

// Native abstract operations such as IteratorStep call JavaScript functions
// through JsValue. Re-enter the same VM, preserving the suspended frame and
// its iterators, instead of running a compiled function in the AST environment.
JsValue VM::call_compiled(const JsValue& function, const std::vector<JsValue>& args,
                          const JsValue* this_val, const JsValue* new_target) {
    const auto& code = function.function_bytecode();
    if (!code || !running()) throw std::runtime_error("No active bytecode function");
    if (m_frames.size() >= 64) throw std::runtime_error("Stack overflow (Call frame limit 64 exceeded)");
    const size_t depth = m_frames.size();
    const size_t stack_size = m_stack.size();
    const size_t iterator_count = m_iterators.size();
    const size_t object_pattern_count = m_object_patterns.size();
    const size_t for_in_count = m_for_in_states.size();
    const size_t handler_count = m_handlers.size();
    std::optional<JsValue> args_val;
    if (code->needs_args_array) {
        args_val = JsValue::make_array(args);
    }
    push(function);
    const size_t keep = std::min<size_t>(args.size(), static_cast<size_t>(code->arity));
    for (size_t i = 0; i < keep; ++i) push(args[i]);
    m_stack.resize(stack_size + 1 + static_cast<size_t>(code->arity), JsValue::make_undefined());
    enter_bytecode_frame(stack_size, code.get(), this_val, new_target, std::move(args_val));
    try {
        return run(depth);
    } catch (...) {
        close_upvalues(stack_size);
        while (m_iterators.size() > iterator_count) {
            auto cursor = std::move(m_iterators.back());
            m_iterators.pop_back();
            if (!cursor->next_threw()) cursor->close_quietly();
        }
        m_object_patterns.resize(object_pattern_count);
        m_for_in_states.resize(for_in_count);
        m_handlers.resize(handler_count);
        for (size_t fi = m_frames.size(); fi-- > depth;) {
            if (m_frames[fi].pushed_script_scope && m_interpreter) {
                m_interpreter->pop_script_or_module();
            }
        }
        m_frames.resize(depth);
        m_stack.resize(stack_size);
        throw;
    }
}

JsValue VM::run(size_t stop_depth) {
    CallFrame* frame = &m_frames.back();

    auto read_byte = [&frame]() -> uint8_t {
        return *frame->ip++;
    };

    auto read_short = [&frame]() -> uint16_t {
        frame->ip += 2;
        return (static_cast<uint16_t>(frame->ip[-2]) << 8) | frame->ip[-1];
    };

    auto read_constant = [&frame, &read_byte]() -> const JsValue& {
        uint8_t idx = read_byte();
        return frame->function->chunk.constants[idx];
    };

    while (true) {
        // Native operations may call back into this VM and grow m_frames.
        // Reacquire the pointer after every instruction before reading the IP.
        frame = &m_frames.back();
        // Collection stress, served at a bytecode boundary: the stack holds
        // every live value the VM owns, and the heap counts those handles, so
        // a collection here must free only what the script dropped. See
        // Heap::set_gc_stress.
        if (Heap::default_heap().take_gc_stress_request()) {
            collect_garbage();
        }
        try {
        uint8_t instruction = read_byte();
        auto op = static_cast<OpCode>(instruction);

        switch (op) {
            case OpCode::OpConstant: {
                push(read_constant());
                break;
            }
            case OpCode::OpNull:
                push(JsValue::make_null());
                break;
            case OpCode::OpUndefined:
                push(JsValue::make_undefined());
                break;
            case OpCode::OpTrue:
                push(JsValue::make_boolean(true));
                break;
            case OpCode::OpFalse:
                push(JsValue::make_boolean(false));
                break;
            case OpCode::OpPop:
                pop();
                break;
            case OpCode::OpDup:
                push(peek(0));
                break;
            case OpCode::OpSwap:
                std::swap(m_stack[m_stack.size() - 1], m_stack[m_stack.size() - 2]);
                break;
            case OpCode::OpRotate3:
                std::rotate(m_stack.end() - 3, m_stack.end() - 2, m_stack.end());
                break;
            case OpCode::OpDup2:
                push(peek(1));
                push(peek(1));
                break;
            case OpCode::OpRotate4:
                std::rotate(m_stack.end() - 4, m_stack.end() - 2, m_stack.end());
                break;
            case OpCode::OpToNumber: {
                // Conversion can call JavaScript and GC; keep the operand on
                // the stack until it has completed, even if it throws.
                JsValue value = peek(0);
                double number = js_to_number(value);
                pop();
                push(JsValue::make_number(number));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpToNumeric: {
                JsValue value = peek(0);
                JsValue numeric = vm_to_numeric(value);
                pop();
                push(std::move(numeric));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpToString: {
                JsValue value = peek(0);
                std::string str = js_to_string(value);
                pop();
                push(JsValue::make_string(std::move(str)));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpToObject: {
                JsValue value = peek(0);
                JsValue obj = js_to_object(value);
                pop();
                push(std::move(obj));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpRegExp: {
                const std::string pattern = read_constant().string_val.str();
                const std::string flags = read_constant().string_val.str();
                JsValue re = js_regexp_create(pattern, flags);
                frame = &m_frames.back();
                push(std::move(re));
                break;
            }
            case OpCode::OpImportCall: {
                const uint8_t has_options = read_byte();
                JsValue spec = has_options ? peek(1) : peek(0);
                JsValue opts = has_options ? peek(0) : JsValue::make_undefined();
                JsValue::ScriptOrModuleRecord referrer;
                if (m_interpreter) referrer = m_interpreter->active_script_or_module();
                JsValue promise = m_interpreter
                    ? m_interpreter->finish_dynamic_import(spec.string_val.str(), has_options != 0,
                                                           opts, referrer)
                    : JsInterpreter::finish_dynamic_import_with(spec.string_val.str(), has_options != 0,
                                                                opts, referrer, {});
                frame = &m_frames.back();
                if (has_options) pop();
                pop();
                push(std::move(promise));
                break;
            }

            case OpCode::OpGetLocal: {
                uint8_t slot = read_byte();
                push(m_stack[frame->slots_offset + slot]);
                break;
            }
            case OpCode::OpSetLocal: {
                uint8_t slot = read_byte();
                m_stack[frame->slots_offset + slot] = peek(0);
                break;
            }
            case OpCode::OpGetLocalChecked: {
                uint8_t slot = read_byte();
                const std::string name = read_constant().string_val.str();
                if (frame->is_tdz(slot)) {
                    vm_throw_tdz(name);
                }
                push(m_stack[frame->slots_offset + slot]);
                break;
            }
            case OpCode::OpSetLocalChecked: {
                uint8_t slot = read_byte();
                const std::string name = read_constant().string_val.str();
                if (frame->is_tdz(slot)) {
                    vm_throw_tdz(name);
                }
                if (frame->is_const(slot)) {
                    js_throw_type_error("Assignment to constant variable.");
                }
                m_stack[frame->slots_offset + slot] = peek(0);
                break;
            }
            case OpCode::OpMarkTDZ: {
                uint8_t slot = read_byte();
                frame->set_tdz(slot, true);
                frame->set_const(slot, false);
                break;
            }
            case OpCode::OpSetLiteralSlot: {
                uint8_t slot = read_byte();
                uint8_t tag = read_byte();
                JsValue value = tag == 1   ? JsValue::make_null()
                              : tag == 2   ? JsValue::make_boolean(true)
                              : tag == 3   ? JsValue::make_boolean(false)
                                           : JsValue::make_undefined();
                m_stack[frame->slots_offset + slot] = std::move(value);
                break;
            }
            case OpCode::OpInitLocal: {
                uint8_t slot = read_byte();
                frame->set_tdz(slot, false);
                frame->set_const(slot, false);
                break;
            }
            case OpCode::OpInitConstLocal: {
                uint8_t slot = read_byte();
                frame->set_tdz(slot, false);
                frame->set_const(slot, true);
                break;
            }
            case OpCode::OpInitConstGlobal: {
                const std::string name = read_constant().string_val.str();
                m_lexical_globals[name] = true;
                break;
            }
            case OpCode::OpGetGlobal: {
                const std::string name = read_constant().string_val.str();
                auto it = m_globals.find(name);
                JsValue global_val;
                if (it != m_globals.end()) {
                    push(it->second);
                } else if (lookup_global_property(name, global_val)) {
                    frame = &m_frames.back();
                    push(std::move(global_val));
                } else {
                    frame = &m_frames.back();
                    // The quiet answer, for the operand of `typeof` only
                    // (§13.5.3 forbids that from throwing).
                    push(JsValue::make_undefined());
                }
                break;
            }
            case OpCode::OpGetGlobalChecked: {
                const std::string name = read_constant().string_val.str();
                auto it = m_globals.find(name);
                JsValue global_val;
                if (it != m_globals.end()) {
                    push(it->second);
                } else if (lookup_global_property(name, global_val)) {
                    frame = &m_frames.back();
                    push(std::move(global_val));
                } else {
                    frame = &m_frames.back();
                    // ECMA-262 §6.2.5.5: GetValue on an unresolvable Reference is
                    // a `ReferenceError`, which is what the tree-walker raises
                    // (`JsEval.cpp`) and what this pushes `undefined` for
                    // before Phase 440.
                    js_throw_error(JsErrorKind::ReferenceError, name + " is not defined");
                }
                break;
            }
            case OpCode::OpSetGlobal: {
                const std::string name = read_constant().string_val.str();
                auto lex_it = m_lexical_globals.find(name);
                if (lex_it != m_lexical_globals.end()) {
                    if (lex_it->second) {
                        js_throw_type_error("Assignment to constant variable.");
                    }
                    m_globals[name] = peek(0);
                } else if (m_global_object.is_object_like()) {
                    const bool is_strict = frame->function && frame->function->is_strict;
                    if (is_strict) {
                        const bool exists = m_global_object.has_property(name);
                        frame = &m_frames.back();
                        if (!exists) {
                            js_throw_error(JsErrorKind::ReferenceError, name + " is not defined");
                        }
                    }
                    const bool wrote = m_global_object.set_property(name, peek(0));
                    frame = &m_frames.back();
                    if (!wrote && is_strict) {
                        js_throw_type_error(m_global_object.set_refusal_text(name, name));
                    }
                } else {
                    m_globals[name] = peek(0);
                }
                break;
            }
            case OpCode::OpGetProperty: {
                const std::string prop = read_constant().string_val.str();
                JsValue obj = pop();
                if (obj.is_nullish()) {
                    js_throw_type_error(std::string("Cannot read properties of ") +
                        (obj.type == JsType::Null ? "null" : "undefined") + " (reading '" + prop + "')");
                }
                JsValue result = obj.get_property(prop);
                frame = &m_frames.back();
                push(std::move(result));
                break;
            }
            case OpCode::OpSetProperty: {
                const std::string prop = read_constant().string_val.str();
                JsValue obj = peek(0);
                JsValue val = peek(1);
                if (obj.is_nullish()) {
                    js_throw_type_error(std::string("Cannot set properties of ") +
                        (obj.type == JsType::Null ? "null" : "undefined") + " (setting '" + prop + "')");
                }
                const bool is_strict = frame->function && frame->function->is_strict;
                const bool wrote = obj.set_property(prop, val);
                frame = &m_frames.back();
                if (!wrote && is_strict) {
                    js_throw_type_error(obj.set_refusal_text(prop, prop));
                }
                pop();
                break;
            }
            case OpCode::OpGetIndex: {
                JsValue idx = pop();
                JsValue obj = pop();
                // The key expression has already run, but RequireObjectCoercible
                // precedes ToPropertyKey: an object key's conversion must not
                // execute if the base is null or undefined.
                if (obj.is_nullish()) {
                    std::string message = std::string("Cannot read properties of ") +
                        (obj.type == JsType::Null ? "null" : "undefined");
                    if (idx.type == JsType::String)
                        message += " (reading '" + idx.string_val.str() + "')";
                    js_throw_type_error(message);
                }
                // Symbol.iterator is a symbol, not its display string.
                std::string prop = js_to_property_key(idx);
                JsValue result = obj.get_property(prop);
                frame = &m_frames.back();
                push(std::move(result));
                break;
            }
            case OpCode::OpSetIndex: {
                // ToPropertyKey and the setter can execute JS and collect;
                // keep the original operands rooted until the store finishes.
                JsValue idx = peek(0);
                JsValue obj = peek(1);
                JsValue val = peek(2);
                if (obj.is_nullish()) {
                    std::string message = std::string("Cannot set properties of ") +
                        (obj.type == JsType::Null ? "null" : "undefined");
                    if (!idx.is_object_like()) message += " (setting '" + js_to_property_key(idx) + "')";
                    js_throw_type_error(message);
                }
                std::string prop = js_to_property_key(idx);
                const bool is_strict = frame->function && frame->function->is_strict;
                const bool wrote = obj.set_property(prop, val);
                frame = &m_frames.back();
                if (!wrote && is_strict) {
                    js_throw_type_error(obj.set_refusal_text(prop, prop));
                }
                pop(); // key
                pop(); // base; leave the assignment value
                break;
            }
            case OpCode::OpNewArray: {
                uint8_t count = read_byte();
                std::vector<JsValue> elems(count);
                for (int i = static_cast<int>(count) - 1; i >= 0; --i) {
                    elems[i] = pop();
                }
                push(JsValue::make_array(elems));
                break;
            }
            case OpCode::OpArrayPush: {
                JsValue value = pop();
                m_stack.back().array_elements().push_back(std::move(value));
                break;
            }
            case OpCode::OpArrayHole: {
                JsValue& target = m_stack.back();
                target.set_array_hole(target.array_elements().size());
                break;
            }
            case OpCode::OpArraySpread: {
                // Keep both the target array and the iterable on the stack so
                // GC roots them during iterator calls, and re-index by slot
                // because a compiled iterator's `next()` may reallocate m_stack/m_frames.
                const size_t target_idx = m_stack.size() - 2;
                JsValue iterable = m_stack.back();
                js_iterate(iterable, [&](const JsValue& item) {
                    m_stack[target_idx].array_elements().push_back(item);
                    return true;
                });
                pop();
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpNewObject: {
                uint8_t count = read_byte();
                JsValue obj = JsValue::make_object();
                std::vector<std::pair<std::string, JsValue>> entries(count);
                for (int i = static_cast<int>(count) - 1; i >= 0; --i) {
                    JsValue val = pop();
                    JsValue key = pop();
                    entries[i] = {key.string_val.str(), std::move(val)};
                }
                for (auto& [k, v] : entries) {
                    obj.set_property(k, std::move(v));
                }
                push(obj);
                break;
            }
            case OpCode::OpObjectDefine: {
                JsValue value = pop();
                JsValue key_val = pop();
                JsValue target = m_stack.back();
                const std::string key =
                    key_val.type == JsType::String ? key_val.string_val.str()
                                                   : js_to_property_key(key_val);
                target.define_property(key, std::move(value), PropertyMap::Default);
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpObjectDefineNamed: {
                JsValue fn = peek(0);
                JsValue key_val = peek(1);
                JsValue target = peek(2);
                const std::string key =
                    key_val.type == JsType::String ? key_val.string_val.str()
                                                   : js_to_property_key(key_val);
                const std::string func_name = js_defined_name(
                    key, key_val.type == JsType::Symbol ? &key_val : nullptr, "");
                if (fn.type == JsType::Function) {
                    if (auto* fd = const_cast<JsValue::FunctionData*>(fn.function_data())) {
                        fd->name = func_name;
                    }
                    if (JsObject* cell = fn.property_cell()) {
                        auto& entry = cell->properties.entry("name");
                        entry.second = JsValue::make_string(func_name);
                        entry.flags = PropertyMap::Configurable;
                    }
                    if (const auto* fd = fn.function_data();
                        fd && fd->bytecode_fn && fd->bytecode_fn->uses_super) {
                        if (JsObject* cell = fn.property_cell(true)) {
                            cell->slots["home"] = target;
                        }
                    }
                }
                target.define_property(key, std::move(fn), PropertyMap::Default);
                pop();
                pop();
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpObjectDefineAccessor: {
                const uint8_t is_setter = read_byte();
                JsValue fn = peek(0);
                JsValue key_val = peek(1);
                JsValue target = peek(2);
                const std::string key =
                    key_val.type == JsType::String ? key_val.string_val.str()
                                                   : js_to_property_key(key_val);
                const std::string func_name = js_defined_name(
                    key, key_val.type == JsType::Symbol ? &key_val : nullptr,
                    is_setter ? "set " : "get ");
                if (fn.type == JsType::Function) {
                    if (auto* fd = const_cast<JsValue::FunctionData*>(fn.function_data())) {
                        fd->name = func_name;
                    }
                    if (JsObject* cell = fn.property_cell()) {
                        auto& entry = cell->properties.entry("name");
                        entry.second = JsValue::make_string(func_name);
                        entry.flags = PropertyMap::Configurable;
                    }
                    if (const auto* fd = fn.function_data();
                        fd && fd->bytecode_fn && fd->bytecode_fn->uses_super) {
                        if (JsObject* cell = fn.property_cell(true)) {
                            cell->slots["home"] = target;
                        }
                    }
                }
                JsValue getter;
                JsValue setter;
                if (target.object_val) {
                    auto existing = target.object_val->properties.find(key);
                    if (existing != target.object_val->properties.end() &&
                        (existing->flags & PropertyMap::Accessor)) {
                        getter = existing->second;
                        if (existing->setter) setter = *existing->setter;
                    }
                }
                if (is_setter) setter = std::move(fn);
                else getter = std::move(fn);
                target.define_accessor(key, getter, setter,
                                       PropertyMap::Enumerable | PropertyMap::Configurable);
                pop();
                pop();
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpObjectSetProto: {
                JsValue proto = pop();
                JsValue& target = m_stack.back();
                if (target.object_val) {
                    if (proto.is_object_like()) {
                        if (JsObject* p = proto.as_prototype()) target.object_val->prototype = p;
                    } else if (proto.type == JsType::Null) {
                        target.object_val->prototype = nullptr;
                    }
                }
                break;
            }
            case OpCode::OpObjectSpread: {
                // Keep both target and source on the VM stack so GC cannot
                // reclaim `source` if an own enumerable getter collects.
                JsValue source = peek(0);
                JsValue target = peek(1);
                copy_data_properties(target, source, nullptr);
                pop();
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpToPropertyKey: {
                if (peek(0).type != JsType::Symbol && peek(0).type != JsType::String) {
                    std::string key = js_to_property_key(peek(0));
                    pop();
                    push(JsValue::make_string(std::move(key)));
                    frame = &m_frames.back();
                }
                break;
            }
            case OpCode::OpTemplateObject: {
                // Stack: ... tag, text key, offset key, strings, raw. The
                // object comes from js_template_object_for, keyed by the
                // site's text and offset -- the same helper the tree-walker
                // asks, so one call site is one frozen object in both paths.
                JsValue raw = pop();
                JsValue strings = pop();
                double offset_number = pop().to_number();
                double text_number = pop().to_number();
                std::vector<JsValue> cooked;
                std::vector<JsValue> raw_items;
                for (const auto& v : strings.array_elements()) cooked.push_back(v);
                for (const auto& v : raw.array_elements()) raw_items.push_back(v);
                const void* site_text = reinterpret_cast<const void*>(
                    static_cast<uintptr_t>(text_number));
                push(js_template_object_for(site_text, static_cast<uint32_t>(offset_number),
                                            cooked, raw_items, nullptr));
                frame = &m_frames.back();
                break;
            }

            case OpCode::OpIteratorInit: {
                JsValue source = pop();
                // A non-iterable here throws the same TypeError the
                // tree-walker's bind_pattern throws — same constructor call,
                // same message. It never reaches the inside of the cursor.
                m_iterators.push_back(std::make_unique<IterationCursor>(source));
                break;
            }
            case OpCode::OpIteratorNext: {
                if (m_iterators.empty()) throw std::runtime_error("OP_ITERATOR_NEXT without OP_ITERATOR_INIT");
                push(m_iterators.back()->pull());
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpIteratorSkip: {
                if (m_iterators.empty()) throw std::runtime_error("OP_ITERATOR_SKIP without OP_ITERATOR_INIT");
                m_iterators.back()->pull(/*for_of=*/false, /*elision=*/true);
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpIteratorStep: {
                if (m_iterators.empty()) throw std::runtime_error("OP_ITERATOR_STEP without OP_ITERATOR_INIT");
                // IteratorStep and IteratorValue happen before the loop body.
                // A failure here must not close this iterator, even when a
                // nested caller still has an enclosing iterator to close.
                auto* cursor = m_iterators.back().get();
                JsValue value;
                try {
                    value = cursor->pull(/*for_of=*/true);
                } catch (...) {
                    cursor->abandon();
                    throw;
                }
                const bool yielded = !cursor->done();
                push(std::move(value));
                push(JsValue::make_boolean(yielded));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpIteratorDrain: {
                if (m_iterators.empty()) throw std::runtime_error("OP_ITERATOR_DRAIN without OP_ITERATOR_INIT");
                std::vector<JsValue> rest;
                while (true) {
                    JsValue item = m_iterators.back()->pull();
                    if (m_iterators.back()->done()) break;
                    rest.push_back(std::move(item));
                }
                push(JsValue::make_array(std::move(rest)));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpIteratorClose: {
                if (m_iterators.empty()) throw std::runtime_error("OP_ITERATOR_CLOSE without OP_ITERATOR_INIT");
                // The normal way out reports a broken `return` (a throwing
                // one, a non-callable one, a non-object answer), exactly as the
                // tree-walker's bind_pattern does after the last element.
                m_iterators.back()->close();
                m_iterators.pop_back();
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpForInInit: {
                JsValue subject = pop();
                m_for_in_states.push_back({subject, js_for_in_keys(subject), 0});
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpForInStep: {
                if (m_for_in_states.empty()) throw std::runtime_error("OP_FOR_IN_STEP without OP_FOR_IN_INIT");
                // §7.4.9, as in the tree-walker (Phase 1757): ask
                // HasProperty at each step and pass over keys deleted
                // before their turn. The key and subject are copied out
                // before the ask — a proxy has trap runs script, which
                // may push nested states and reallocate the vector.
                bool yielded = false;
                while (true) {
                    ForInState& state = m_for_in_states.back();
                    if (state.index >= state.keys.size()) break;
                    std::string key = state.keys[state.index++];
                    JsValue subject = state.subject;
                    if (subject.has_property(key)) {
                        push(JsValue::make_string(key));
                        yielded = true;
                        break;
                    }
                }
                if (yielded) {
                    push(JsValue::make_boolean(true));
                } else {
                    push(JsValue::make_undefined());
                    push(JsValue::make_boolean(false));
                }
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpForInClose: {
                if (m_for_in_states.empty()) throw std::runtime_error("OP_FOR_IN_CLOSE without OP_FOR_IN_INIT");
                m_for_in_states.pop_back();
                break;
            }
            case OpCode::OpObjectPatternInit:
            case OpCode::OpObjectPatternInitRest: {
                JsValue source = pop();
                if (source.is_nullish()) {
                    js_throw_type_error("Cannot destructure '" + js_describe_thrown(source) +
                                        "' as it is " + (source.type == JsType::Null ? "null" : "undefined") + ".");
                }
                const bool track_used = (op == OpCode::OpObjectPatternInitRest);
                m_object_patterns.push_back({std::move(source), {}, track_used});
                break;
            }
            case OpCode::OpObjectPropGet: {
                if (m_object_patterns.empty()) {
                    throw std::runtime_error("OP_OBJECT_PROP_GET without OP_OBJECT_PATTERN_INIT");
                }
                // Keep the raw key on m_stack as a GC root while ToPropertyKey
                // and get_property execute arbitrary JS, and copy `source` by
                // handle in case a getter pushes onto `m_object_patterns`.
                // Unlike OpGetProperty, destructuring reads without binding `this`.
                std::string prop_key = js_to_property_key(peek(0));
                if (m_object_patterns.back().track_used) {
                    m_object_patterns.back().used.push_back(prop_key);
                }
                JsValue source = m_object_patterns.back().source;
                JsValue value = source.get_property(prop_key);
                pop();
                push(std::move(value));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpObjectRest: {
                if (m_object_patterns.empty()) {
                    throw std::runtime_error("OP_OBJECT_REST without OP_OBJECT_PATTERN_INIT");
                }
                JsValue source = m_object_patterns.back().source;
                std::vector<std::string> excluded = std::move(m_object_patterns.back().used);
                JsValue rest = JsValue::make_object();
                // Push `rest` onto m_stack as a GC root while copy_data_properties
                // invokes getters, and pass the local `rest` by reference so
                // stack reallocation in a getter cannot dangle `target`.
                push(rest);
                copy_data_properties(rest, source, &excluded);
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpObjectPatternClose: {
                if (m_object_patterns.empty()) {
                    throw std::runtime_error("OP_OBJECT_PATTERN_CLOSE without OP_OBJECT_PATTERN_INIT");
                }
                m_object_patterns.pop_back();
                break;
            }
            case OpCode::OpIsUndefined:
                push(JsValue::make_boolean(peek(0).is_undefined()));
                break;
            case OpCode::OpIsNullish:
                push(JsValue::make_boolean(peek(0).is_nullish()));
                break;

            case OpCode::OpAdd: {
                // Keep both operands rooted on m_stack while ToPrimitive runs.
                JsValue a = peek(1);
                JsValue b = peek(0);
                JsValue result = js_add(a, b);
                pop();
                pop();
                push(std::move(result));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpSubtract:
            case OpCode::OpMultiply:
            case OpCode::OpDivide:
            case OpCode::OpModulo:
            case OpCode::OpPower:
            case OpCode::OpBitAnd:
            case OpCode::OpBitOr:
            case OpCode::OpBitXor:
            case OpCode::OpShiftLeft:
            case OpCode::OpShiftRight:
            case OpCode::OpShiftRightUnsigned: {
                // Convert the left operand to numeric completely before touching
                // the right operand (ECMA-262 §13.5.5–§13.5.14), keeping all
                // operands rooted on m_stack across hooks and allocations.
                JsValue lhs_raw = m_stack[m_stack.size() - 2];
                JsValue ln = vm_to_numeric(lhs_raw);
                m_stack[m_stack.size() - 2] = ln;
                JsValue rhs_raw = m_stack.back();
                JsValue rn = vm_to_numeric(rhs_raw);
                m_stack.back() = rn;
                JsValue result = vm_apply_numeric_binary(op, ln, rn);
                pop();
                pop();
                push(std::move(result));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpIncrement:
            case OpCode::OpDecrement: {
                JsValue val = pop();
                if (val.is_bigint()) {
                    JsValue one = bigint_make(false, {1});
                    push(op == OpCode::OpIncrement
                             ? bigint_add(*val.big_int_value(), *one.big_int_value())
                             : bigint_sub(*val.big_int_value(), *one.big_int_value()));
                } else {
                    push(JsValue::make_number(
                        val.number_val + (op == OpCode::OpIncrement ? 1.0 : -1.0)));
                }
                break;
            }
            case OpCode::OpEqual:
            case OpCode::OpNotEqual: {
                JsValue a = peek(1);
                JsValue b = peek(0);
                bool equal = js_loose_equals(a, b);
                pop();
                pop();
                push(JsValue::make_boolean(op == OpCode::OpEqual ? equal : !equal));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpStrictEqual: {
                JsValue b = pop();
                JsValue a = pop();
                push(JsValue::make_boolean(strict_equals(a, b)));
                break;
            }
            case OpCode::OpStrictNotEqual: {
                JsValue b = pop();
                JsValue a = pop();
                push(JsValue::make_boolean(!strict_equals(a, b)));
                break;
            }
            case OpCode::OpGreater:
            case OpCode::OpGreaterEqual:
            case OpCode::OpLess:
            case OpCode::OpLessEqual: {
                JsValue a = peek(1);
                JsValue b = peek(0);
                int cmp;
                if (op == OpCode::OpGreater || op == OpCode::OpLessEqual) {
                    // Phase 1738, as in the tree-walker: §13.5.2 converts
                    // left-to-right even where it compares right-to-left;
                    // swapping into js_less_than first would convert b
                    // before a. Convert both, a first — the swapped
                    // comparison then converts primitives (identity).
                    JsValue pa = js_to_primitive(a, JsPrimitiveHint::Number);
                    JsValue pb = js_to_primitive(b, JsPrimitiveHint::Number);
                    cmp = js_less_than(pb, pa);
                } else {
                    cmp = js_less_than(a, b);
                }
                bool result = (op == OpCode::OpLess || op == OpCode::OpGreater) ? (cmp == 1) : (cmp == 0);
                pop();
                pop();
                push(JsValue::make_boolean(result));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpIn: {
                JsValue right = peek(0);
                JsValue left = peek(1);
                if (!right.is_object_like()) {
                    js_throw_type_error("Cannot use 'in' operator to search for a key in " +
                                        js_describe_thrown(right));
                }
                const std::string key = js_to_property_key(left);
                const bool has = right.has_property(key);
                pop();
                pop();
                frame = &m_frames.back();
                push(JsValue::make_boolean(has));
                break;
            }
            case OpCode::OpInstanceOf: {
                JsValue right = peek(0);
                JsValue left = peek(1);
                const bool ok = js_instance_of(left, right);
                pop();
                pop();
                frame = &m_frames.back();
                push(JsValue::make_boolean(ok));
                break;
            }
            case OpCode::OpNot: {
                JsValue val = pop();
                push(JsValue::make_boolean(!val.is_truthy()));
                break;
            }
            case OpCode::OpBitNot: {
                JsValue value = peek(0);
                JsValue prim = js_to_primitive(value, JsPrimitiveHint::Number);
                JsValue result = prim.is_bigint()
                                     ? bigint_bit_not(*prim.big_int_value())
                                     : JsValue::make_number(~js_to_int32(js_to_number(prim)));
                pop();
                push(std::move(result));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpNegate: {
                JsValue value = peek(0);
                JsValue prim = js_to_primitive(value, JsPrimitiveHint::Number);
                JsValue result = prim.is_bigint()
                                     ? bigint_negate(*prim.big_int_value())
                                     : JsValue::make_number(-js_to_number(prim));
                pop();
                push(std::move(result));
                frame = &m_frames.back();
                break;
            }
            case OpCode::OpTypeOf: {
                // The same function the tree-walker asks, so the two answers
                // cannot drift apart for any value that reaches both.
                JsValue val = pop();
                push(js_typeof_value(val));
                break;
            }
            case OpCode::OpDeleteProperty: {
                const std::string prop = read_constant().string_val.str();
                JsValue base = peek(0);
                if (base.is_nullish()) {
                    js_throw_type_error("Cannot convert undefined or null to object");
                }
                const bool is_strict = frame->function && frame->function->is_strict;
                const bool ok = base.delete_property(prop);
                pop();
                frame = &m_frames.back();
                if (!ok && is_strict) {
                    js_throw_type_error(js_delete_refusal_message(base, prop));
                }
                push(JsValue::make_boolean(ok));
                break;
            }
            case OpCode::OpDeleteIndex: {
                JsValue key_val = peek(0);
                JsValue base = peek(1);
                if (base.is_nullish()) {
                    js_throw_type_error("Cannot convert undefined or null to object");
                }
                const bool is_strict = frame->function && frame->function->is_strict;
                const std::string key = js_to_property_key(key_val);
                const bool ok = base.delete_property(key);
                pop();
                pop();
                frame = &m_frames.back();
                if (!ok && is_strict) {
                    js_throw_type_error(js_delete_refusal_message(base, key));
                }
                push(JsValue::make_boolean(ok));
                break;
            }
            case OpCode::OpDeleteGlobal: {
                const std::string name = read_constant().string_val.str();
                bool ok = true;
                if (is_lexical_global(name)) {
                    ok = false;
                } else if (m_global_object.is_object_like()) {
                    ok = m_global_object.delete_property(name);
                    frame = &m_frames.back();
                } else if (m_globals.find(name) != m_globals.end()) {
                    if (name == "undefined" || name == "NaN" || name == "Infinity" ||
                        m_nonconfigurable_globals.find(name) != m_nonconfigurable_globals.end()) {
                        ok = false;
                    } else {
                        m_globals.erase(name);
                        ok = true;
                    }
                }
                push(JsValue::make_boolean(ok));
                break;
            }

            case OpCode::OpJump: {
                uint16_t offset = read_short();
                frame->ip += offset;
                break;
            }
            case OpCode::OpJumpIfFalse: {
                uint16_t offset = read_short();
                if (!peek(0).is_truthy()) {
                    frame->ip += offset;
                }
                break;
            }
            case OpCode::OpLoop: {
                uint16_t offset = read_short();
                frame->ip -= offset;
                break;
            }

            case OpCode::OpTry: {
                uint16_t offset = read_short();
                m_handlers.push_back({m_frames.size(), m_stack.size(), m_iterators.size(),
                                      m_object_patterns.size(), m_for_in_states.size(),
                                      frame->ip + offset});
                break;
            }
            case OpCode::OpEndTry:
                m_handlers.pop_back();
                break;
            case OpCode::OpThrowTypeError: {
                const std::string message = read_constant().string_val.str();
                js_throw_type_error(message);
            }
            case OpCode::OpDeleteSuper:
                js_throw_error(JsErrorKind::ReferenceError, "Unsupported reference to 'super'");

            case OpCode::OpResolveWithRead: {
                const std::string name = read_constant().string_val.str();
                const uint8_t count = read_byte();
                std::pair<uint8_t, uint8_t> scopes[256];
                for (uint8_t i = 0; i < count; ++i) {
                    scopes[i].first = read_byte();
                    scopes[i].second = read_byte();
                }
                bool matched = false;
                for (uint8_t i = 0; i < count; ++i) {
                    CallFrame* cur = &m_frames.back();
                    JsValue obj = scopes[i].first
                        ? m_stack[cur->slots_offset + scopes[i].second]
                        : read_upvalue(m_stack[cur->slots_offset], scopes[i].second, false, nullptr);
                    push(obj);
                    if (js_with_has_binding(m_stack.back(), name)) {
                        JsValue found = m_stack.back().get_property(name);
                        pop();
                        push(std::move(found));
                        push(JsValue::make_boolean(true));
                        matched = true;
                        break;
                    }
                    pop();
                }
                if (!matched) push(JsValue::make_boolean(false));
                frame = &m_frames.back();
                break;
            }

            case OpCode::OpResolveWithCall: {
                const std::string name = read_constant().string_val.str();
                const uint8_t count = read_byte();
                std::pair<uint8_t, uint8_t> scopes[256];
                for (uint8_t i = 0; i < count; ++i) {
                    scopes[i].first = read_byte();
                    scopes[i].second = read_byte();
                }
                bool matched = false;
                for (uint8_t i = 0; i < count; ++i) {
                    CallFrame* cur = &m_frames.back();
                    JsValue obj = scopes[i].first
                        ? m_stack[cur->slots_offset + scopes[i].second]
                        : read_upvalue(m_stack[cur->slots_offset], scopes[i].second, false, nullptr);
                    push(obj);
                    if (js_with_has_binding(m_stack.back(), name)) {
                        const JsObject* cell = m_stack.back().property_cell();
                        const bool module_imports =
                            cell && cell->klass == ObjectClass::ModuleImportEnvironment;
                        JsValue base = module_imports ? JsValue::make_undefined() : m_stack.back();
                        JsValue callee = m_stack.back().get_property(name);
                        pop();
                        push(std::move(base));
                        push(std::move(callee));
                        push(JsValue::make_boolean(true));
                        matched = true;
                        break;
                    }
                    pop();
                }
                if (!matched) push(JsValue::make_boolean(false));
                frame = &m_frames.back();
                break;
            }

            case OpCode::OpResolveWithRef: {
                const std::string name = read_constant().string_val.str();
                const uint8_t count = read_byte();
                std::pair<uint8_t, uint8_t> scopes[256];
                for (uint8_t i = 0; i < count; ++i) {
                    scopes[i].first = read_byte();
                    scopes[i].second = read_byte();
                }
                bool matched = false;
                for (uint8_t i = 0; i < count; ++i) {
                    CallFrame* cur = &m_frames.back();
                    JsValue obj = scopes[i].first
                        ? m_stack[cur->slots_offset + scopes[i].second]
                        : read_upvalue(m_stack[cur->slots_offset], scopes[i].second, false, nullptr);
                    push(obj);
                    if (js_with_has_binding(m_stack.back(), name)) {
                        matched = true;
                        break;
                    }
                    pop();
                }
                if (!matched) push(JsValue::make_undefined());
                frame = &m_frames.back();
                break;
            }

            case OpCode::OpSetPropertyWith: {
                const std::string prop = read_constant().string_val.str();
                JsValue obj = peek(0);
                JsValue val = peek(1);
                const bool is_strict = frame->function && frame->function->is_strict;
                if (is_strict && obj.object_val && !obj.object_val->exotic &&
                    !obj.has_property(prop)) {
                    js_throw_error(JsErrorKind::ReferenceError, prop + " is not defined");
                }
                const bool wrote = obj.set_property(prop, val);
                frame = &m_frames.back();
                if (!wrote && is_strict) {
                    js_throw_type_error(obj.set_refusal_text(prop, prop));
                }
                pop();
                break;
            }

            case OpCode::OpDeleteWith: {
                const std::string name = read_constant().string_val.str();
                const uint8_t count = read_byte();
                std::pair<uint8_t, uint8_t> scopes[256];
                for (uint8_t i = 0; i < count; ++i) {
                    scopes[i].first = read_byte();
                    scopes[i].second = read_byte();
                }
                bool matched = false;
                for (uint8_t i = 0; i < count; ++i) {
                    CallFrame* cur = &m_frames.back();
                    JsValue obj = scopes[i].first
                        ? m_stack[cur->slots_offset + scopes[i].second]
                        : read_upvalue(m_stack[cur->slots_offset], scopes[i].second, false, nullptr);
                    push(obj);
                    if (js_with_has_binding(m_stack.back(), name)) {
                        const bool deleted = m_stack.back().delete_property(name);
                        pop();
                        push(JsValue::make_boolean(deleted));
                        push(JsValue::make_boolean(true));
                        matched = true;
                        break;
                    }
                    pop();
                }
                if (!matched) push(JsValue::make_boolean(false));
                frame = &m_frames.back();
                break;
            }

            case OpCode::OpClosure: {
                const JsValue fn_proto = read_constant();
                const uint8_t upval_count = read_byte();
                JsValue closure;
                closure.type = JsType::Function;
                auto& fd = closure.ensure_function_data();
                if (const auto* proto_fd = fn_proto.function_data()) {
                    fd = *proto_fd;
                }
                fd.realm = &JsIntrinsics::get();
                if (m_interpreter) {
                    fd.script_or_module = m_interpreter->active_script_or_module();
                }

                std::vector<JsValue> captured;
                if (upval_count > 0) {
                    const size_t cur_frame_idx = m_frames.size() - 1;
                    const size_t cur_base = m_frames[cur_frame_idx].slots_offset;
                    JsValue parent_upvals = m_stack[cur_base].get_property("__upvalues__");
                    captured.reserve(upval_count);
                    for (uint8_t i = 0; i < upval_count; ++i) {
                        const uint8_t is_local = read_byte();
                        const uint8_t index = read_byte();
                        if (is_local) {
                            captured.push_back(capture_upvalue(cur_frame_idx, cur_base + index, index));
                        } else {
                            if (!parent_upvals.is_array() || index >= parent_upvals.array_elements().size()) {
                                throw std::runtime_error("Parent closure missing forwarded upvalue");
                            }
                            captured.push_back(parent_upvals.array_elements()[index]);
                        }
                    }
                }
                push(std::move(closure));
                JsValue& closure_slot = m_stack.back();
                if (JsObject* cell = closure_slot.property_cell(/*create=*/true)) {
                    cell->properties.entry("length").second = JsValue::make_number(fd.length);
                    cell->properties.entry("length").flags = PropertyMap::Configurable;
                    cell->properties.entry("name").second = JsValue::make_string(fd.name);
                    cell->properties.entry("name").flags = PropertyMap::Configurable;
                    const BytecodeFunction* bfn = fd.bytecode_fn.get();
                    const bool sloppy_ordinary = fd.is_constructor && !fd.is_class_constructor &&
                                                 !(bfn && (bfn->is_method || bfn->is_arrow ||
                                                           bfn->is_generator || bfn->is_async)) &&
                                                 !fd.is_strict;
                    if (sloppy_ordinary) {
                        for (const char* key : {"arguments", "caller"}) {
                            auto& entry = cell->properties.entry(key);
                            entry.second = JsValue::make_null();
                            entry.flags = 0;
                        }
                        auto& proto_entry = cell->properties.entry("prototype");
                        JsValue proto = JsValue::make_object();
                        proto.define_property("constructor", closure_slot, PropertyMap::Hidden);
                        proto_entry.second = proto;
                        proto_entry.flags = PropertyMap::Writable;
                    }
                    if (!captured.empty()) {
                        auto& uv_entry = cell->properties.entry("__upvalues__");
                        uv_entry.second = JsValue::make_array(captured);
                        uv_entry.flags = 0;
                    }
                }
                break;
            }
            case OpCode::OpGetUpvalue: {
                const uint8_t idx = read_byte();
                push(read_upvalue(m_stack[frame->slots_offset], idx, false, nullptr));
                break;
            }
            case OpCode::OpGetUpvalueChecked: {
                const uint8_t idx = read_byte();
                const std::string name = read_constant().string_val.str();
                push(read_upvalue(m_stack[frame->slots_offset], idx, true, &name));
                break;
            }
            case OpCode::OpSetUpvalue: {
                const uint8_t idx = read_byte();
                write_upvalue(m_stack[frame->slots_offset], idx, peek(0), false, nullptr);
                break;
            }
            case OpCode::OpSetUpvalueChecked: {
                const uint8_t idx = read_byte();
                const std::string name = read_constant().string_val.str();
                write_upvalue(m_stack[frame->slots_offset], idx, peek(0), true, &name);
                break;
            }
            case OpCode::OpCloseUpvalues: {
                const uint8_t from_slot = read_byte();
                close_upvalues(frame->slots_offset + from_slot);
                break;
            }

            case OpCode::OpThrow:
                js_throw(pop());

            case OpCode::OpCall: {
                uint8_t arg_count = read_byte();
                const size_t callee_idx = m_stack.size() - arg_count - 1;
                JsValue callee = m_stack[callee_idx];

                if (callee.type == JsType::Function && callee.function_bytecode()) {
                    const BytecodeFunction* sub_fn = callee.function_bytecode().get();
                    if (m_frames.size() >= 64) {
                        throw std::runtime_error("Stack overflow (Call frame limit 64 exceeded)");
                    }
                    std::optional<JsValue> args_val;
                    if (sub_fn->needs_args_array) {
                        std::vector<JsValue> passed(
                            m_stack.begin() + static_cast<std::ptrdiff_t>(callee_idx + 1),
                            m_stack.end());
                        args_val = JsValue::make_array(std::move(passed));
                    }
                    // Slots after the callee are parameters; ensure missing
                    // arguments and extra arguments do not shift local slots.
                    m_stack.resize(callee_idx + 1 + static_cast<size_t>(sub_fn->arity),
                                   JsValue::make_undefined());
                    enter_bytecode_frame(callee_idx, sub_fn, nullptr, nullptr, std::move(args_val));
                    frame = &m_frames.back();
                } else if (callee.is_function()) {
                    std::vector<JsValue> args(m_stack.begin() + static_cast<std::ptrdiff_t>(callee_idx + 1),
                                              m_stack.end());
                    static const JsValue undefined_this;
                    JsValue result = callee.call_with_this(undefined_this, args);
                    frame = &m_frames.back();
                    m_stack.resize(callee_idx);
                    push(std::move(result));
                } else {
                    // The arguments have already run. Reject the value without
                    // converting it: object conversion can invoke user code,
                    // but IsCallable does not. Throw a JavaScript TypeError so
                    // VM catch/finally and iterator cleanup see the right value.
                    js_throw_type_error("expression is not a function");
                }
                break;
            }

            case OpCode::OpCallSpread: {
                const size_t callee_idx = m_stack.size() - 2;
                JsValue callee = m_stack[callee_idx];
                JsValue args_arr = m_stack.back();

                if (callee.type == JsType::Function && callee.function_bytecode()) {
                    const BytecodeFunction* sub_fn = callee.function_bytecode().get();
                    if (m_frames.size() >= 64) {
                        throw std::runtime_error("Stack overflow (Call frame limit 64 exceeded)");
                    }
                    const auto& elems = args_arr.array_elements();
                    std::optional<JsValue> args_val;
                    if (sub_fn->needs_args_array) {
                        args_val = JsValue::make_array(std::vector<JsValue>(elems.begin(), elems.end()));
                    }
                    const size_t keep = std::min<size_t>(elems.size(), static_cast<size_t>(sub_fn->arity));
                    pop(); // args_arr
                    for (size_t i = 0; i < keep; ++i) {
                        push(elems[i]);
                    }
                    m_stack.resize(callee_idx + 1 + static_cast<size_t>(sub_fn->arity),
                                   JsValue::make_undefined());
                    enter_bytecode_frame(callee_idx, sub_fn, nullptr, nullptr, std::move(args_val));
                    frame = &m_frames.back();
                } else if (callee.is_function()) {
                    const auto& elems = args_arr.array_elements();
                    std::vector<JsValue> args(elems.begin(), elems.end());
                    static const JsValue undefined_this;
                    JsValue result = callee.call_with_this(undefined_this, args);
                    frame = &m_frames.back();
                    m_stack.resize(callee_idx);
                    push(std::move(result));
                } else {
                    js_throw_type_error("expression is not a function");
                }
                break;
            }

            case OpCode::OpCallMethod: {
                uint8_t arg_count = read_byte();
                const size_t recv_idx = m_stack.size() - arg_count - 2;
                const size_t callee_idx = recv_idx + 1;
                JsValue callee = m_stack[callee_idx];

                if (callee.type == JsType::Function && callee.function_bytecode()) {
                    const BytecodeFunction* sub_fn = callee.function_bytecode().get();
                    if (m_frames.size() >= 64) {
                        throw std::runtime_error("Stack overflow (Call frame limit 64 exceeded)");
                    }
                    JsValue receiver = std::move(m_stack[recv_idx]);
                    std::optional<JsValue> args_val;
                    if (sub_fn->needs_args_array) {
                        std::vector<JsValue> passed(
                            m_stack.begin() + static_cast<std::ptrdiff_t>(callee_idx + 1),
                            m_stack.end());
                        args_val = JsValue::make_array(std::move(passed));
                    }
                    const size_t keep = std::min<size_t>(arg_count, static_cast<size_t>(sub_fn->arity));
                    for (size_t i = 0; i <= keep; ++i) {
                        m_stack[recv_idx + i] = std::move(m_stack[callee_idx + i]);
                    }
                    m_stack.resize(recv_idx + 1 + keep);
                    m_stack.resize(recv_idx + 1 + static_cast<size_t>(sub_fn->arity),
                                   JsValue::make_undefined());
                    enter_bytecode_frame(recv_idx, sub_fn, &receiver, nullptr, std::move(args_val));
                    frame = &m_frames.back();
                } else if (callee.is_function()) {
                    JsValue receiver = m_stack[recv_idx];
                    std::vector<JsValue> args(m_stack.begin() + static_cast<std::ptrdiff_t>(callee_idx + 1),
                                              m_stack.end());
                    JsValue result = callee.call_with_this(receiver, args);
                    frame = &m_frames.back();
                    m_stack.resize(recv_idx);
                    push(std::move(result));
                } else {
                    js_throw_type_error("expression is not a function");
                }
                break;
            }

            case OpCode::OpCallMethodSpread: {
                const size_t recv_idx = m_stack.size() - 3;
                const size_t callee_idx = recv_idx + 1;
                JsValue callee = m_stack[callee_idx];
                JsValue args_arr = m_stack.back();

                if (callee.type == JsType::Function && callee.function_bytecode()) {
                    const BytecodeFunction* sub_fn = callee.function_bytecode().get();
                    if (m_frames.size() >= 64) {
                        throw std::runtime_error("Stack overflow (Call frame limit 64 exceeded)");
                    }
                    JsValue receiver = std::move(m_stack[recv_idx]);
                    const auto& elems = args_arr.array_elements();
                    std::optional<JsValue> args_val;
                    if (sub_fn->needs_args_array) {
                        args_val = JsValue::make_array(std::vector<JsValue>(elems.begin(), elems.end()));
                    }
                    m_stack[recv_idx] = std::move(callee);
                    m_stack.resize(recv_idx + 1);
                    const size_t keep = std::min<size_t>(elems.size(), static_cast<size_t>(sub_fn->arity));
                    for (size_t i = 0; i < keep; ++i) {
                        push(elems[i]);
                    }
                    m_stack.resize(recv_idx + 1 + static_cast<size_t>(sub_fn->arity),
                                   JsValue::make_undefined());
                    enter_bytecode_frame(recv_idx, sub_fn, &receiver, nullptr, std::move(args_val));
                    frame = &m_frames.back();
                } else if (callee.is_function()) {
                    JsValue receiver = m_stack[recv_idx];
                    const auto& elems = args_arr.array_elements();
                    std::vector<JsValue> args(elems.begin(), elems.end());
                    JsValue result = callee.call_with_this(receiver, args);
                    frame = &m_frames.back();
                    m_stack.resize(recv_idx);
                    push(std::move(result));
                } else {
                    js_throw_type_error("expression is not a function");
                }
                break;
            }

            case OpCode::OpConstruct: {
                uint8_t arg_count = read_byte();
                const size_t ctor_idx = m_stack.size() - arg_count - 1;
                JsValue ctor = m_stack[ctor_idx];
                std::vector<JsValue> args(m_stack.begin() + static_cast<std::ptrdiff_t>(ctor_idx + 1),
                                          m_stack.end());
                JsValue result = js_construct(ctor, args);
                frame = &m_frames.back();
                m_stack.resize(ctor_idx);
                push(std::move(result));
                break;
            }

            case OpCode::OpConstructSpread: {
                const size_t ctor_idx = m_stack.size() - 2;
                JsValue ctor = m_stack[ctor_idx];
                JsValue args_arr = m_stack.back();
                const auto& elems = args_arr.array_elements();
                std::vector<JsValue> args(elems.begin(), elems.end());
                JsValue result = js_construct(ctor, args);
                frame = &m_frames.back();
                m_stack.resize(ctor_idx);
                push(std::move(result));
                break;
            }

            case OpCode::OpGetArg: {
                const uint8_t args_slot = read_byte();
                const uint8_t arg_idx = read_byte();
                const JsValue& args_val = m_stack[frame->slots_offset + args_slot];
                const auto& elems = args_val.array_elements();
                push(arg_idx < elems.size() ? elems[arg_idx] : JsValue::make_undefined());
                break;
            }

            case OpCode::OpBuildRest: {
                const uint8_t args_slot = read_byte();
                const uint8_t start_idx = read_byte();
                const JsValue& args_val = m_stack[frame->slots_offset + args_slot];
                const auto& elems = args_val.array_elements();
                std::vector<JsValue> rest;
                if (start_idx < elems.size()) {
                    rest.assign(elems.begin() + static_cast<std::ptrdiff_t>(start_idx), elems.end());
                }
                push(JsValue::make_array(std::move(rest)));
                break;
            }

            case OpCode::OpCreateArguments: {
                const uint8_t args_slot = read_byte();
                const uint8_t flags = read_byte();
                const uint8_t map_count = read_byte();
                std::vector<uint8_t> map_slots;
                map_slots.reserve(map_count);
                for (uint8_t i = 0; i < map_count; ++i) {
                    map_slots.push_back(read_byte());
                }
                JsValue args_val = m_stack[frame->slots_offset + args_slot];
                JsValue callee = m_stack[frame->slots_offset];
                const auto& args_elems = args_val.array_elements();
                JsValue arguments = JsValue::make_array(
                    std::vector<JsValue>(args_elems.begin(), args_elems.end()));
                arguments.object_val->klass = ObjectClass::Arguments;
                {
                    auto& length_entry = arguments.object_val->properties.entry("length");
                    length_entry.second = JsValue::make_number(static_cast<double>(args_elems.size()));
                    length_entry.flags = PropertyMap::Writable | PropertyMap::Configurable;
                }
                JsObject* object_proto = JsIntrinsics::get().object_proto;
                JsObject* array_proto = JsIntrinsics::get().array_proto;
                arguments.object_val->prototype = object_proto;
                if (array_proto != nullptr) {
                    {
                        const auto found = array_proto->properties.find(kIteratorKey);
                        if (found != array_proto->properties.end())
                            arguments.define_property(kIteratorKey, found->second,
                                                      PropertyMap::Writable | PropertyMap::Configurable);
                    }
                }
                if (flags & 1) {
                    if (callee.is_function()) {
                        auto& callee_entry = arguments.object_val->properties.entry("callee");
                        callee_entry.second = callee;
                        callee_entry.flags = PropertyMap::Writable | PropertyMap::Configurable;
                    }
                    if (flags & 2) {
                        const size_t cur_frame_idx = m_frames.size() - 1;
                        const size_t mapped_count = std::min(args_elems.size(), map_slots.size());
                        std::vector<JsValue> cells(mapped_count, JsValue::make_undefined());
                        for (size_t i = 0; i < mapped_count; ++i) {
                            const uint8_t local_slot = map_slots[i];
                            if (local_slot == 0) continue;
                            cells[i] = capture_upvalue(cur_frame_idx,
                                                       frame->slots_offset + local_slot,
                                                       local_slot);
                        }
                        arguments.object_val->exotic =
                            std::make_shared<VmMappedArguments>(m_upvalue_state, std::move(cells));
                    }
                } else {
                    JsObject* function_proto = JsIntrinsics::get().function_proto;
                    if (function_proto != nullptr) {
                        const auto found = function_proto->properties.find("caller");
                        if (found != function_proto->properties.end()) {
                            arguments.define_accessor("callee", found->second, found->second, 0);
                        }
                    }
                }
                push(std::move(arguments));
                break;
            }

            case OpCode::OpGetHomeObject: {
                const JsValue& callee = m_stack[frame->slots_offset];
                const JsValue* home = nullptr;
                if (JsObject* cell = callee.property_cell()) {
                    home = cell->find_slot("home");
                }
                push(home ? *home : JsValue::make_undefined());
                break;
            }

            case OpCode::OpInitSuperState: {
                JsValue nt = pop();
                JsValue ctor = pop();
                JsValue raw_this = pop();
                JsValue state = JsValue::make_object();
                if (JsObject* cell = state.property_cell()) {
                    cell->slots["raw_this"] = std::move(raw_this);
                    cell->slots["ctor"] = std::move(ctor);
                    cell->slots["new_target"] = std::move(nt);
                    cell->slots["bound"] = JsValue::make_number(0);
                }
                push(std::move(state));
                break;
            }

            case OpCode::OpInitClassFields: {
                const uint8_t this_slot = read_byte();
                initialize_vm_fields(m_stack[frame->slots_offset],
                                     m_stack[frame->slots_offset + this_slot]);
                frame = &m_frames.back();
                break;
            }

            case OpCode::OpSuperBase: {
                JsValue home = pop();
                push(vm_super_base_of(home));
                break;
            }

            case OpCode::OpGetSuper: {
                const uint8_t flags = read_byte();
                const bool keep_recv = (flags & 1) != 0;
                const bool has_const = (flags & 2) != 0;
                std::string const_prop;
                if (has_const) {
                    const_prop = read_constant().string_val.str();
                }
                const size_t top_count = has_const ? 2 : 3;
                const size_t base_pos = m_stack.size() - top_count;
                const JsValue receiver = m_stack[base_pos];
                const JsValue home = m_stack[base_pos + 1];
                const JsValue raw_key = has_const ? JsValue::make_undefined() : m_stack[base_pos + 2];
                JsValue base = vm_super_base_of(home);
                if (base.is_nullish()) {
                    std::string message = std::string("Cannot read properties of ") +
                        (base.type == JsType::Null ? "null" : "undefined");
                    if (has_const) {
                        message += " (reading '" + const_prop + "')";
                    } else if (!raw_key.is_object_like()) {
                        message += " (reading '" + js_to_property_key(raw_key) + "')";
                    }
                    js_throw_type_error(message);
                }
                std::string key = has_const ? const_prop : js_to_property_key(raw_key);
                JsValue val = js_get_from_chain(base.property_cell(), key, receiver);
                frame = &m_frames.back();
                m_stack.resize(keep_recv ? base_pos + 1 : base_pos);
                push(std::move(val));
                break;
            }

            case OpCode::OpSuperGetRef: {
                const size_t n = m_stack.size();
                const JsValue receiver = m_stack[n - 3];
                const JsValue base = m_stack[n - 2];
                const JsValue raw_key = m_stack[n - 1];
                if (base.is_nullish()) {
                    std::string message = std::string("Cannot read properties of ") +
                        (base.type == JsType::Null ? "null" : "undefined");
                    if (!raw_key.is_object_like()) {
                        message += " (reading '" + js_to_property_key(raw_key) + "')";
                    }
                    js_throw_type_error(message);
                }
                const std::string key = js_to_property_key(raw_key);
                JsValue val = js_get_from_chain(base.property_cell(), key, receiver);
                frame = &m_frames.back();
                push(std::move(val));
                break;
            }

            case OpCode::OpSuperSetRef: {
                const uint8_t flags = read_byte();
                const bool is_strict = (flags & 1) != 0;
                const bool postfix = (flags & 2) != 0;
                const size_t n = m_stack.size();
                const size_t ref_base = n - (postfix ? 5 : 4);
                const JsValue receiver = m_stack[ref_base];
                const JsValue base = m_stack[ref_base + 1];
                const JsValue raw_key = m_stack[ref_base + 2];
                const JsValue old_val = postfix ? m_stack[ref_base + 3] : JsValue::make_undefined();
                const JsValue value = m_stack[n - 1];
                if (base.is_nullish()) {
                    std::string label = raw_key.is_object_like() ? std::string("<computed>")
                                                                 : js_to_property_key(raw_key);
                    js_throw_type_error(std::string("Cannot set properties of ") +
                                        (base.type == JsType::Null ? "null" : "undefined") +
                                        " (setting '" + label + "')");
                }
                const std::string key = js_to_property_key(raw_key);
                const bool ok = js_set_with_receiver(base.property_cell(), key, value, receiver);
                frame = &m_frames.back();
                if (!ok && is_strict) {
                    js_throw_type_error(receiver.is_object_like()
                                            ? receiver.set_refusal_text(key, key)
                                            : base.set_refusal_text(key, key));
                }
                m_stack.resize(ref_base);
                push(postfix ? old_val : value);
                break;
            }

            case OpCode::OpPackSuperRef: {
                JsValue raw_key = pop();
                JsValue base = pop();
                JsValue receiver = pop();
                push(JsValue::make_array({std::move(receiver), std::move(base), std::move(raw_key)}));
                break;
            }

            case OpCode::OpStorePackedSuper: {
                const uint8_t is_strict = read_byte();
                const size_t n = m_stack.size();
                const JsValue packed = m_stack[n - 2];
                const JsValue value = m_stack[n - 1];
                const auto& parts = packed.array_elements();
                const JsValue& receiver = parts[0];
                const JsValue& base = parts[1];
                const JsValue& raw_key = parts[2];
                if (base.is_nullish()) {
                    std::string label = raw_key.is_object_like() ? std::string("<computed>")
                                                                 : js_to_property_key(raw_key);
                    js_throw_type_error(std::string("Cannot set properties of ") +
                                        (base.type == JsType::Null ? "null" : "undefined") +
                                        " (setting '" + label + "')");
                }
                const std::string key = js_to_property_key(raw_key);
                const bool ok = js_set_with_receiver(base.property_cell(), key, value, receiver);
                frame = &m_frames.back();
                if (!ok && is_strict) {
                    js_throw_type_error(receiver.is_object_like()
                                            ? receiver.set_refusal_text(key, key)
                                            : base.set_refusal_text(key, key));
                }
                m_stack.resize(n - 2);
                break;
            }

            case OpCode::OpSuperCall: {
                const uint8_t state_is_local = read_byte();
                const uint8_t state_idx = read_byte();
                const uint8_t this_is_local = read_byte();
                const uint8_t this_idx = read_byte();
                const uint8_t argc = read_byte();
                const size_t cur_frame_idx = m_frames.size() - 1;

                std::vector<JsValue> args;
                if (argc == 255) {
                    JsValue arr = pop();
                    const auto& elems = arr.array_elements();
                    args.assign(elems.begin(), elems.end());
                } else {
                    const size_t args_start = m_stack.size() - argc;
                    args.assign(m_stack.begin() + static_cast<std::ptrdiff_t>(args_start), m_stack.end());
                    m_stack.resize(args_start);
                }

                auto read_slot_or_uv = [&](uint8_t is_local, uint8_t idx) -> JsValue {
                    if (is_local) return m_stack[m_frames[cur_frame_idx].slots_offset + idx];
                    return read_upvalue(m_stack[m_frames[cur_frame_idx].slots_offset], idx, false, nullptr);
                };
                JsValue state = read_slot_or_uv(state_is_local, state_idx);
                JsObject* state_cell = state.property_cell();
                if (!state_cell) {
                    js_throw_error(JsErrorKind::SyntaxError, "'super' keyword unexpected here");
                }
                const JsValue* ctor_slot = state_cell->find_slot("ctor");
                const JsValue* raw_this_slot = state_cell->find_slot("raw_this");
                const JsValue* nt_slot = state_cell->find_slot("new_target");
                const JsValue* bound_slot = state_cell->find_slot("bound");
                if (!ctor_slot || !ctor_slot->is_function()) {
                    js_throw_error(JsErrorKind::SyntaxError, "'super' keyword unexpected here");
                }
                JsValue ctor = *ctor_slot;
                JsValue raw_this = raw_this_slot ? *raw_this_slot : JsValue::make_undefined();
                JsValue nt_val = nt_slot ? *nt_slot : JsValue::make_undefined();
                const JsValue* new_target = nt_val.is_function() ? &nt_val : nullptr;

                JsValue parent;
                if (JsObject* link = ctor.prototype_object()) parent = JsValue::make_object(link);
                if (!js_is_constructor(parent)) {
                    js_throw_type_error("Super constructor is not a constructor");
                }

                JsValue spare;
                if (bound_slot && bound_slot->number_val != 0.0) {
                    spare = JsValue::make_object();
                    const JsValue proto = new_target ? new_target->get_property("prototype")
                                                     : JsValue::make_undefined();
                    if (proto.is_object_like()) {
                        if (JsObject* target = proto.as_prototype()) spare.object_val->prototype = target;
                    }
                }
                JsValue receiver = spare.is_object() ? spare : raw_this;

                const size_t root_base = m_stack.size();
                push(state);
                push(ctor);
                push(parent);
                push(receiver);
                push(nt_val);

                JsValue made;
                const auto* parent_fd = parent.function_data();
                if ((parent_fd && (parent_fd->node || parent_fd->bytecode_fn)) || parent.forwards_construct()) {
                    made = parent.construct(args, &receiver, new_target);
                    if (!made.is_object_like() || made.identity() == receiver.identity()) {
                        made = JsValue::make_undefined();
                    }
                } else {
                    const auto take_over = [](JsObject* from, JsObject* to) {
                        for (const auto& entry : from->properties) {
                            auto& slot = to->properties.entry(entry.first);
                            slot.second = entry.second;
                            slot.setter = entry.setter;
                            slot.flags = entry.flags;
                        }
                        to->is_array = from->is_array;
                        to->array_elements = from->array_elements;
                        to->array_holes = from->array_holes
                            ? std::make_unique<JsObject::Holes>(*from->array_holes)
                            : nullptr;
                        if (to->array_holes) {
                            to->array_elements.account_aux_growth(sizeof(JsObject::Holes));
                            to->account_array_hole_growth(0);
                        }
                        to->klass = from->klass;
                        to->internal = from->internal;
                        to->exotic = from->exotic;
                        to->trace_extra = from->trace_extra;
                        to->has_accessors = to->has_accessors || from->has_accessors;
                        to->has_legacy_getters = to->has_legacy_getters || from->has_legacy_getters;
                        if (from->dom_node) to->dom_node = from->dom_node;
                    };
                    JsValue in_place;
                    JsValue built = parent.construct_as_super(args, receiver, new_target, &in_place);
                    if (in_place.is_object()) {
                        made = in_place;
                        if (built.object_val && built.object_val != in_place.object_val) {
                            take_over(built.object_val, in_place.object_val);
                        }
                    } else if (built.is_function()) {
                        made = built;
                    } else if (built.object_val && receiver.object_val &&
                               built.object_val != receiver.object_val) {
                        if (receiver.object_val->dom_node) {
                            const JsValue proto = new_target ? new_target->get_property("prototype")
                                                             : JsValue::make_undefined();
                            if (proto.is_object_like()) {
                                if (JsObject* target = proto.as_prototype()) {
                                    js_set_prototype(built.object_val, target);
                                }
                            }
                            made = built;
                        } else {
                            take_over(built.object_val, receiver.object_val);
                        }
                    }
                }
                if (const auto* recheck = state_cell->find_slot("bound");
                    recheck && recheck->number_val != 0.0) {
                    m_stack.resize(root_base);
                    js_throw_error(JsErrorKind::ReferenceError, "Super constructor may only be called once");
                }
                state_cell->slots["bound"] = JsValue::make_number(made.is_object_like() ? 2.0 : 1.0);
                JsValue final_this = made.is_object_like() ? made : receiver;
                push(final_this);
                init_upvalue_or_local(cur_frame_idx, this_is_local, this_idx, final_this);
                initialize_vm_fields(ctor, final_this);
                m_stack.resize(root_base);
                frame = &m_frames.back();
                push(std::move(final_this));
                break;
            }

            case OpCode::OpNewPrivateName: {
                const std::string name = read_constant().string_val.str();
                push(JsValue::make_string("\x01vm" + std::to_string(++m_next_private_id) + ":" + name));
                break;
            }

            case OpCode::OpCheckPrivateBase: {
                const std::string display = read_constant().string_val.str();
                const JsValue& base = peek(0);
                if (base.is_nullish()) {
                    js_throw_type_error(std::string("Cannot write properties of ") +
                                        (base.type == JsType::Null ? "null" : "undefined") +
                                        " (writing '" + display + "')");
                }
                break;
            }

            case OpCode::OpGetPrivate: {
                const std::string display = read_constant().string_val.str();
                const size_t n = m_stack.size();
                const JsValue base = m_stack[n - 2];
                const JsValue priv_key = m_stack[n - 1];
                if (base.is_nullish()) {
                    js_throw_type_error(std::string("Cannot read properties of ") +
                                        (base.type == JsType::Null ? "null" : "undefined") +
                                        " (reading '" + display + "')");
                }
                JsValue val = base.get_private(priv_key.string_val.str(), display);
                frame = &m_frames.back();
                m_stack.resize(n - 2);
                push(std::move(val));
                break;
            }

            case OpCode::OpGetPrivateRef: {
                const std::string display = read_constant().string_val.str();
                const size_t n = m_stack.size();
                const JsValue& base = m_stack[n - 2];
                const JsValue& priv_key = m_stack[n - 1];
                JsValue val = base.get_private(priv_key.string_val.str(), display);
                frame = &m_frames.back();
                push(std::move(val));
                break;
            }

            case OpCode::OpSetPrivate: {
                const uint8_t flags = read_byte();
                const bool postfix = (flags & 1) != 0;
                const std::string display = read_constant().string_val.str();
                const size_t n = m_stack.size();
                const size_t ref_base = n - (postfix ? 4 : 3);
                JsValue base = m_stack[ref_base];
                const JsValue priv_key = m_stack[ref_base + 1];
                const JsValue old_val = postfix ? m_stack[ref_base + 2] : JsValue::make_undefined();
                const JsValue value = m_stack[n - 1];
                base.set_private(priv_key.string_val.str(), value, display);
                frame = &m_frames.back();
                m_stack.resize(ref_base);
                push(postfix ? old_val : value);
                break;
            }

            case OpCode::OpPackPrivateRef: {
                JsValue priv_key = pop();
                JsValue base = pop();
                push(JsValue::make_array({std::move(base), std::move(priv_key)}));
                break;
            }

            case OpCode::OpStorePackedPrivate: {
                const std::string display = read_constant().string_val.str();
                const size_t n = m_stack.size();
                const JsValue packed = m_stack[n - 2];
                const JsValue value = m_stack[n - 1];
                const auto& parts = packed.array_elements();
                JsValue base = parts[0];
                const std::string key = parts[1].string_val.str();
                base.set_private(key, value, display);
                frame = &m_frames.back();
                m_stack.resize(n - 2);
                break;
            }

            case OpCode::OpHasPrivate: {
                const std::string display = read_constant().string_val.str();
                const size_t n = m_stack.size();
                const JsValue obj = m_stack[n - 2];
                const JsValue priv_key = m_stack[n - 1];
                if (!obj.is_object_like()) {
                    js_throw_type_error("Cannot use 'in' operator to search for '" + display + "' in " +
                                        js_describe_thrown(obj));
                }
                const bool has = obj.has_private(priv_key.string_val.str());
                m_stack.resize(n - 2);
                push(JsValue::make_boolean(has));
                break;
            }

            case OpCode::OpSetFunctionName: {
                JsValue key_val = pop();
                JsValue& fn = m_stack.back();
                const std::string key = key_val.type == JsType::String ? key_val.string_val.str()
                                                                       : js_to_property_key(key_val);
                const std::string fn_name = js_defined_name(
                    key, key_val.type == JsType::Symbol ? &key_val : nullptr, "");
                vm_set_function_name(fn, fn_name);
                frame = &m_frames.back();
                break;
            }

            case OpCode::OpClassBuild: {
                const uint8_t has_super = read_byte();
                const size_t n = m_stack.size();
                const JsValue super_val = m_stack[n - 2];
                JsValue ctor = m_stack[n - 1];
                bool has_parent = false;
                if (has_super && super_val.type != JsType::Null) {
                    if (!js_is_constructor(super_val)) {
                        js_throw_type_error("Class extends value " + js_describe_thrown(super_val) +
                                            " is not a constructor or null");
                    }
                    has_parent = true;
                }
                JsValue proto = JsValue::make_object();
                push(proto); // root proto during parent_proto read
                if (has_parent) {
                    JsValue parent_proto = super_val.get_property("prototype");
                    frame = &m_frames.back();
                    if (parent_proto.is_object_like()) {
                        if (JsObject* target = parent_proto.as_prototype()) {
                            proto.object_val->prototype = target;
                        }
                    } else if (parent_proto.type == JsType::Null) {
                        proto.object_val->prototype = nullptr;
                    } else {
                        js_throw_type_error("Class extends value does not have valid prototype property " +
                                            js_describe_thrown(parent_proto));
                    }
                } else if (has_super) {
                    proto.object_val->prototype = nullptr;
                }
                ctor.define_property("prototype", proto, 0);
                proto.define_property("constructor", ctor, PropertyMap::Hidden);
                if (has_parent) ctor.function_cell()->prototype = super_val.as_prototype();
                if (JsObject* cell = ctor.property_cell(true)) {
                    cell->slots["home"] = proto;
                    cell->slots["vm_cls_flags"] = JsValue::make_number(0);
                }
                m_stack.resize(n - 2);
                push(std::move(ctor));
                push(std::move(proto));
                break;
            }

            case OpCode::OpClassCheckStaticProto: {
                JsValue key_val = pop();
                const std::string key = key_val.type == JsType::String ? key_val.string_val.str()
                                                                       : js_to_property_key(key_val);
                frame = &m_frames.back();
                if (key == "prototype") {
                    js_throw_type_error("Classes may not have a static property named 'prototype'");
                }
                break;
            }

            case OpCode::OpClassDefineMethod: {
                const uint8_t flags = read_byte();
                const std::string key_const = read_constant().string_val.str();
                const uint8_t kind = flags & 3;
                const bool is_static = (flags & 4) != 0;
                const bool is_private = (flags & 8) != 0;
                const bool has_key_slot = (flags & 16) != 0;
                const bool uses_super = (flags & 32) != 0;

                const size_t pop_count = (has_key_slot || is_private) ? 4 : 3;
                const size_t base = m_stack.size() - pop_count;
                JsValue ctor = m_stack[base];
                JsValue proto = m_stack[base + 1];
                JsValue key_val = (has_key_slot || is_private) ? m_stack[base + 2]
                                                               : JsValue::make_undefined();
                JsValue fn = m_stack.back();

                std::string key = key_const;
                if (is_private) {
                    key = key_val.string_val.str();
                } else if (has_key_slot) {
                    key = key_val.type == JsType::String ? key_val.string_val.str()
                                                         : js_to_property_key(key_val);
                }
                if (!is_private && is_static && key == "prototype") {
                    js_throw_type_error("Classes may not have a static property named 'prototype'");
                }

                const char* prefix = kind == 1 ? "get " : kind == 2 ? "set " : "";
                const std::string func_name = is_private
                    ? std::string(prefix) + key_const
                    : js_defined_name(key, (has_key_slot && key_val.type == JsType::Symbol) ? &key_val : nullptr,
                                      prefix);
                vm_set_function_name(fn, func_name);

                JsValue target = is_static ? ctor : proto;
                if (uses_super) {
                    if (JsObject* c = fn.property_cell(true)) c->slots["home"] = target;
                }
                if (!is_private && is_static && key == "name") {
                    if (JsObject* cell = ctor.property_cell(true)) {
                        double cur = 0;
                        if (auto* f = cell->find_slot("vm_cls_flags")) cur = f->number_val;
                        cell->slots["vm_cls_flags"] = JsValue::make_number(static_cast<int>(cur) | 1);
                    }
                }
                if (!is_private) {
                    if (kind == 0) {
                        target.define_property(key, fn, PropertyMap::Hidden);
                    } else {
                        JsValue getter;
                        JsValue setter;
                        JsObject* cell = target.property_cell(true);
                        auto existing = cell->properties.find(key);
                        if (existing != cell->properties.end() &&
                            (existing->flags & PropertyMap::Accessor)) {
                            getter = existing->second;
                            if (existing->setter) setter = *existing->setter;
                        }
                        if (kind == 1) getter = fn;
                        else setter = fn;
                        target.define_accessor(key, getter, setter, PropertyMap::Configurable);
                    }
                } else if (is_static) {
                    if (kind == 0) {
                        ctor.define_private(key, fn, PropertyMap::Configurable, /*reinstall=*/true);
                    } else {
                        JsValue getter;
                        JsValue setter;
                        ctor.private_accessor(key, getter, setter);
                        if (kind == 1) getter = fn;
                        else setter = fn;
                        ctor.define_private_accessor(key, getter, setter, PropertyMap::Configurable,
                                                     /*reinstall=*/true);
                    }
                } else {
                    JsObject* ctor_cell = ctor.property_cell(true);
                    const auto* existing_priv = ctor_cell->find_slot("privates");
                    std::vector<JsValue> rows;
                    if (existing_priv) {
                        const auto& elems = existing_priv->array_elements();
                        rows.assign(elems.begin(), elems.end());
                    }
                    if (kind == 0) {
                        rows.push_back(JsValue::make_array(
                            {JsValue::make_string(key), fn, JsValue::make_undefined(), JsValue::make_boolean(false)}));
                        ctor_cell->slots["privates"] = JsValue::make_array(std::move(rows));
                    } else {
                        bool merged = false;
                        for (auto& r : rows) {
                            const auto& pe = r.array_elements();
                            if (pe.size() >= 4 && pe[3].is_truthy() &&
                                pe[0].string_val.str() == key) {
                                std::vector<JsValue> parts(pe.begin(), pe.end());
                                if (kind == 1) parts[1] = fn;
                                else parts[2] = fn;
                                r = JsValue::make_array(std::move(parts));
                                merged = true;
                                break;
                            }
                        }
                        if (!merged) {
                            rows.push_back(JsValue::make_array({
                                JsValue::make_string(key),
                                kind == 1 ? fn : JsValue::make_undefined(),
                                kind == 2 ? fn : JsValue::make_undefined(),
                                JsValue::make_boolean(true)
                            }));
                        }
                        ctor_cell->slots["privates"] = JsValue::make_array(std::move(rows));
                    }
                }
                m_stack.resize(base);
                break;
            }

            case OpCode::OpClassAddInstanceField: {
                const uint8_t flags = read_byte();
                const std::string key_const = read_constant().string_val.str();
                const bool is_private = (flags & 1) != 0;
                const bool has_key_slot = (flags & 2) != 0;
                const bool has_init = (flags & 4) != 0;
                const bool takes_hint = (flags & 8) != 0;

                const size_t pop_count = 1 + ((is_private || has_key_slot) ? 1 : 0) + (has_init ? 1 : 0);
                const size_t base = m_stack.size() - pop_count;
                JsValue ctor = m_stack[base];
                JsValue key_val = (is_private || has_key_slot) ? m_stack[base + 1]
                                                               : JsValue::make_undefined();
                JsValue init_fn = has_init ? m_stack.back() : JsValue::make_undefined();
                std::string key = is_private ? key_val.string_val.str()
                                : has_key_slot ? (key_val.type == JsType::String ? key_val.string_val.str()
                                                                                 : js_to_property_key(key_val))
                                               : key_const;
                JsObject* ctor_cell = ctor.property_cell(true);
                if (has_init && init_fn.is_function()) {
                    if (const JsValue* home = ctor_cell->find_slot("home")) {
                        if (JsObject* icell = init_fn.property_cell(true)) {
                            icell->slots["home"] = *home;
                        }
                    }
                }
                std::vector<JsValue> rows;
                if (const auto* existing_fields = ctor_cell->find_slot("vm_fields")) {
                    const auto& elems = existing_fields->array_elements();
                    rows.assign(elems.begin(), elems.end());
                }
                rows.push_back(JsValue::make_array({
                    JsValue::make_string(key),
                    has_key_slot ? key_val : JsValue::make_undefined(),
                    init_fn,
                    JsValue::make_boolean(is_private),
                    JsValue::make_string(key_const),
                    JsValue::make_boolean(takes_hint)
                }));
                ctor_cell->slots["vm_fields"] = JsValue::make_array(std::move(rows));
                m_stack.resize(base);
                break;
            }

            case OpCode::OpClassSetName: {
                const uint8_t flags = read_byte();
                const std::string static_hint = read_constant().string_val.str();
                if (flags & 16) {
                    JsValue key_val = pop();
                    JsValue ctor = pop();
                    const std::string key = key_val.type == JsType::String ? key_val.string_val.str()
                                                                           : js_to_property_key(key_val);
                    frame = &m_frames.back();
                    if (key == "name") {
                        if (JsObject* cell = ctor.property_cell(true)) {
                            double cur = 0;
                            if (auto* f = cell->find_slot("vm_cls_flags")) cur = f->number_val;
                            cell->slots["vm_cls_flags"] = JsValue::make_number(static_cast<int>(cur) | 2);
                        }
                    }
                    break;
                }
                const bool has_stack_hint = (flags & 1) != 0;
                const bool name_from_def = (flags & 2) != 0;
                const bool static_def_name = (flags & 4) != 0;
                const bool has_own_name = (flags & 8) != 0;
                JsValue stack_hint = has_stack_hint ? pop() : JsValue::make_undefined();
                JsValue ctor = pop();
                JsObject* cell = ctor.property_cell(true);
                int cflags = 0;
                if (auto* f = cell->find_slot("vm_cls_flags")) cflags = static_cast<int>(f->number_val);
                const bool members_def_name = (cflags & 1) != 0;
                const bool computed_static_name = (cflags & 2) != 0;
                if (!static_def_name && !computed_static_name) {
                    if (has_own_name) {
                        if (!members_def_name) vm_set_function_name(ctor, static_hint);
                    } else if (has_stack_hint) {
                        const bool is_sym = stack_hint.type == JsType::Symbol;
                        const std::string h = is_sym
                            ? js_defined_name("", &stack_hint, "")
                            : stack_hint.to_string();
                        const bool sym_override = is_sym && name_from_def;
                        if (sym_override || (!members_def_name && !h.empty())) {
                            vm_set_function_name(ctor, h);
                        }
                    } else if (name_from_def) {
                        vm_set_function_name(ctor, static_hint);
                    } else if (!members_def_name && !static_hint.empty()) {
                        vm_set_function_name(ctor, static_hint);
                    }
                }
                frame = &m_frames.back();
                break;
            }

            case OpCode::OpClassDefineStaticField: {
                const uint8_t flags = read_byte();
                const std::string key_const = read_constant().string_val.str();
                const bool is_private = (flags & 1) != 0;
                const bool has_key_slot = (flags & 2) != 0;
                const bool has_init = (flags & 4) != 0;
                const bool takes_hint = (flags & 8) != 0;

                const size_t pop_count = 1 + ((is_private || has_key_slot) ? 1 : 0) + (has_init ? 1 : 0);
                const size_t base = m_stack.size() - pop_count;
                JsValue ctor = m_stack[base];
                JsValue key_val = (is_private || has_key_slot) ? m_stack[base + 1]
                                                               : JsValue::make_undefined();
                JsValue init_fn = has_init ? m_stack.back() : JsValue::make_undefined();
                std::string key = is_private ? key_val.string_val.str()
                                : has_key_slot ? (key_val.type == JsType::String ? key_val.string_val.str()
                                                                                 : js_to_property_key(key_val))
                                               : key_const;
                JsValue value = JsValue::make_undefined();
                if (has_init && init_fn.is_function()) {
                    if (JsObject* icell = init_fn.property_cell(true)) {
                        icell->slots["home"] = ctor;
                    }
                    if (takes_hint) value = init_fn.call_with_this(ctor, {key_val});
                    else value = init_fn.call_with_this(ctor, {});
                    frame = &m_frames.back();
                }
                if (is_private) {
                    ctor.define_private(key, value, PropertyMap::Default);
                } else {
                    ctor.define_property(key, value, PropertyMap::Default);
                }
                m_stack.resize(base);
                break;
            }

            case OpCode::OpClassRunStaticBlock: {
                const size_t base = m_stack.size() - 2;
                JsValue ctor = m_stack[base];
                JsValue block_fn = m_stack[base + 1];
                if (JsObject* c = block_fn.property_cell(true)) {
                    c->slots["home"] = ctor;
                }
                block_fn.call_with_this(ctor, {});
                frame = &m_frames.back();
                m_stack.resize(base);
                break;
            }

            case OpCode::OpReturn: {
                JsValue result = pop();
                size_t return_slot = frame->slots_offset;
                const bool is_derived = frame->function && frame->function->is_derived_constructor;
                JsValue derived_state;
                JsValue derived_this;
                if (is_derived) {
                    derived_state = m_stack[return_slot + frame->function->derived_state_slot];
                    derived_this = m_stack[return_slot + frame->function->derived_this_slot];
                }

                const bool pop_script_scope = m_frames.back().pushed_script_scope;
                close_upvalues(return_slot);
                m_frames.pop_back();
                if (pop_script_scope && m_interpreter) {
                    m_interpreter->pop_script_or_module();
                }
                while (!m_handlers.empty() && m_handlers.back().frame_depth > m_frames.size()) {
                    m_handlers.pop_back();
                }
                if (m_stack.size() > return_slot) {
                    m_stack.resize(return_slot);
                }
                if (is_derived && !result.is_object_like()) {
                    JsIntrinsics* caller_realm = js_caller_realm();
                    if (!caller_realm) caller_realm = &JsIntrinsics::get();
                    if (!result.is_undefined()) {
                        js_throw_error_in_realm(
                            JsErrorKind::TypeError,
                            "Derived constructors may only return object or undefined",
                            caller_realm);
                    }
                    int bound = 0;
                    if (derived_state.is_object_like()) {
                        if (auto* cell = derived_state.property_cell()) {
                            if (auto* b = cell->find_slot("bound")) bound = static_cast<int>(b->number_val);
                        }
                    }
                    if (bound == 0) {
                        js_throw_error_in_realm(
                            JsErrorKind::ReferenceError,
                            "Must call super constructor in derived class before accessing 'this' or "
                            "returning from derived constructor",
                            caller_realm);
                    }
                    if (derived_this.is_object_like()) {
                        result = std::move(derived_this);
                    }
                }
                if (m_frames.size() == stop_depth) {
                    return result;
                }

                push(result);
                frame = &m_frames.back();
                break;
            }
        }
        } catch (const std::exception& error) {
            // A re-entrant run may only handle its own frames. The caller's
            // C++ invocation must unwind before its handler resumes.
            if (m_handlers.empty() || m_handlers.back().frame_depth <= stop_depth) throw;
            JsValue value = js_value_from_exception(error);
            Handler handler = m_handlers.back();
            m_handlers.pop_back();
            close_upvalues(handler.stack_size);
            while (m_iterators.size() > handler.iterator_count) {
                auto cursor = std::move(m_iterators.back());
                m_iterators.pop_back();
                if (!cursor->next_threw()) cursor->close_quietly();
            }
            if (m_object_patterns.size() > handler.object_pattern_count) {
                m_object_patterns.resize(handler.object_pattern_count);
            }
            if (m_for_in_states.size() > handler.for_in_count) {
                m_for_in_states.resize(handler.for_in_count);
            }
            for (size_t fi = m_frames.size(); fi-- > handler.frame_depth;) {
                if (m_frames[fi].pushed_script_scope && m_interpreter) {
                    m_interpreter->pop_script_or_module();
                }
            }
            m_frames.resize(handler.frame_depth);
            m_stack.resize(handler.stack_size);
            frame = &m_frames.back();
            frame->ip = handler.target;
            push(std::move(value));
        }
    }
}

} // namespace litebird
