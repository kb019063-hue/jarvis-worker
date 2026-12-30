// The `WebAssembly` namespace: the JavaScript interface of WebAssembly over
// the core in src/wasm/ (what a module is, and what runs it, is there).
//
// An object here is an ordinary cell with a JsExotic that carries the core's
// thing. For a Memory, a Table or a Global that is a pointer, since one that
// an instance defines belongs to the instance: the cell then keeps that
// instance alive while the thing itself remembers the cell, so the same
// memory is the same object however it is reached.

#include "litebird/js/BigInt.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/js/TypedArray.hpp"
#include "litebird/wasm/Wasm.hpp"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cctype>
#include <cmath>

namespace litebird {

namespace {

using Args = const std::vector<JsValue>&;
using wasm::Activation;
using wasm::Cell;
using wasm::ExternKind;
using wasm::ValType;

// ---------------------------------------------------------------------------
// The realm's prototypes
// ---------------------------------------------------------------------------

enum Proto {
    kModule, kInstance, kMemory, kTable, kGlobal,
    kCompileError, kLinkError, kRuntimeError,
    kProtoCount
};
const char* const kProtoNames[kProtoCount] = {"Module", "Instance", "Memory", "Table", "Global",
                                              "CompileError", "LinkError", "RuntimeError"};

/// The prototypes a realm's WebAssembly objects have. It hangs in a slot of
/// `Object.prototype`, which no script can reach and the realm keeps alive.
class RealmProtos : public JsExotic {
public:
    JsObject* protos[kProtoCount]{};
    JsIntrinsics* intrinsics{nullptr};
    /// False once the page the realm belongs to is gone.
    std::shared_ptr<const std::atomic<bool>> alive;
    void trace(Heap& heap) override {
        for (JsObject* proto : protos) if (proto) heap.mark_object(proto);
    }
};
const char* const kRealmSlot = "%webassembly";

RealmProtos* realm_protos() {
    const JsValue* slot = JsValue::default_proto_realm()->object_proto->find_slot(kRealmSlot);
    if (!slot) slot = JsIntrinsics::get().object_proto->find_slot(kRealmSlot);
    return slot ? static_cast<RealmProtos*>(slot->object_val->exotic.get()) : nullptr;
}
JsObject* realm_proto(Proto which) {
    const RealmProtos* realm = realm_protos();
    return realm ? realm->protos[which] : nullptr;
}

JsValue make_wasm_error(Proto kind, const std::string& message) {
    JsValue error = js_make_error(JsErrorKind::Error, message);
    if (JsObject* proto = realm_proto(kind)) error.object_val->prototype = proto;
    return error;
}
[[noreturn]] void throw_wasm_error(Proto kind, const std::string& message) { js_throw(make_wasm_error(kind, message)); }

/// Runs `body`, and turns what the core stops with into what a script sees.
template <typename Body>
auto with_traps(Body&& body) {
    try {
        return body();
    } catch (const wasm::Trap& trap) {
        throw_wasm_error(kRuntimeError, wasm::trap_message(trap.kind));
    } catch (const wasm::MemoryRefused& refused) {
        js_throw_range_error("WebAssembly.Instance(): Out of memory: Cannot allocate Wasm memory of " +
                             std::to_string(refused.pages) + " pages");
    }
}

// ---------------------------------------------------------------------------
// The objects
// ---------------------------------------------------------------------------

class ModuleObject : public JsExotic {
public:
    explicit ModuleObject(std::shared_ptr<const wasm::Module> module) : module(std::move(module)) {}
    std::shared_ptr<const wasm::Module> module;
};

class InstanceObject : public JsExotic {
public:
    wasm::Instance instance;
    void trace(Heap& heap) override { instance.trace(heap); }
};

void trace_owned(wasm::Memory& memory, Heap& heap) { memory.trace(heap); }
void trace_owned(wasm::Table& table, Heap& heap) { table.slots.trace(heap); }
void trace_owned(wasm::Global& global, Heap& heap) { global.ref.trace(heap); }

/// A Memory, a Table or a Global: the thing, and the thing's storage when the
/// script made it rather than an instance.
template <typename Thing>
class ThingObject : public JsExotic {
public:
    explicit ThingObject(Thing* thing) : thing(thing) {}
    explicit ThingObject(std::unique_ptr<Thing> made) : own(std::move(made)), thing(own.get()) {}
    std::unique_ptr<Thing> own;
    Thing* thing;
    void trace(Heap& heap) override {
        if (own) trace_owned(*own, heap);
        else heap.mark_object(thing->owner);
    }
};
using MemoryObject = ThingObject<wasm::Memory>;
using TableObject = ThingObject<wasm::Table>;
using GlobalObject = ThingObject<wasm::Global>;

template <typename Exotic>
Exotic* exotic_of(const JsValue& value) {
    if (!value.is_object() || !value.object_val || !value.object_val->exotic) return nullptr;
    return dynamic_cast<Exotic*>(value.object_val->exotic.get());
}
template <typename Thing>
Thing* thing_of(const JsValue& value) {
    auto* exotic = exotic_of<ThingObject<Thing>>(value);
    return exotic ? exotic->thing : nullptr;
}
template <typename Thing>
Thing& this_thing(const char* what) {
    Thing* thing = thing_of<Thing>(JsValue::current_this());
    if (!thing) js_throw_type_error(std::string(what) + ": Receiver is not the right kind of WebAssembly object");
    return *thing;
}

/// The object a constructor fills in: the subclass's own when there is one.
JsValue new_object(Proto which) {
    if (JsValue::current_is_construct()) {
        if (const JsValue* derived = JsValue::current_derived_this()) return *derived;
    }
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = realm_proto(which);
    return JsValue::make_object(cell);
}
JsValue bare_object(Proto which) {
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = realm_proto(which);
    return JsValue::make_object(cell);
}
void require_new(const char* name) {
    if (JsValue::current_requires_new()) {
        js_throw_type_error(std::string("WebAssembly.") + name + " must be invoked with 'new'");
    }
}

/// The script object of something an instance owns, made the first time.
template <typename Thing>
JsValue object_for(Thing& thing, Proto which) {
    if (thing.wrapper) return JsValue::make_object(thing.wrapper);
    JsValue object = bare_object(which);
    object.object_val->exotic = std::make_shared<ThingObject<Thing>>(&thing);
    thing.wrapper = object.object_val.get();
    return object;
}
/// Makes `object` the owner of a thing the script made.
template <typename Thing>
void give(JsValue& object, std::unique_ptr<Thing> thing) {
    thing->owner = thing->wrapper = object.object_val.get();
    object.object_val->exotic = std::make_shared<ThingObject<Thing>>(std::move(thing));
}

// ---------------------------------------------------------------------------
// Values: ToJSValue and ToWebAssemblyValue
// ---------------------------------------------------------------------------

JsValue call_exported(wasm::Func& func, Args args);

/// The entry point of an exported function. Its type is what tells such a
/// function from any other.
struct ExportedFunction {
    wasm::Func* func;
    JsValue operator()(Args args) const { return call_exported(*func, args); }
};
wasm::Func* exported_function(const JsValue& value) {
    if (value.type != JsType::NativeFunction) return nullptr;
    const auto* exported = value.native_function().target<ExportedFunction>();
    return exported ? exported->func : nullptr;
}
JsValue function_object(wasm::Func& func) {
    if (func.wrapper.is_function()) return func.wrapper;
    JsValue function = js_make_native(std::to_string(func.index).c_str(),
                                      static_cast<int>(func.type->params.size()), ExportedFunction{&func});
    function.mark_not_constructor();
    function.set_payload_captured({JsValue::make_object(func.owner)});
    func.wrapper = function;
    return function;
}

/// The cells an externref points at have to live; where the value goes into a
/// slot, the slot takes a copy. An Activation has to stand.
JsValue to_js(Cell cell, ValType type) {
    switch (type) {
        case ValType::I32: return JsValue::make_number(static_cast<int32_t>(static_cast<uint32_t>(cell)));
        case ValType::I64: return bigint_from_raw64(cell, true);
        case ValType::F32: return JsValue::make_number(std::bit_cast<float>(static_cast<uint32_t>(cell)));
        case ValType::F64: return JsValue::make_number(std::bit_cast<double>(cell));
        case ValType::FuncRef:
            return cell ? function_object(*reinterpret_cast<wasm::Func*>(static_cast<uintptr_t>(cell))) : JsValue::make_null();
        case ValType::ExternRef:
            return cell ? *reinterpret_cast<JsValue*>(static_cast<uintptr_t>(cell)) : JsValue::make_null();
        case ValType::Unknown: break;
    }
    return JsValue::make_undefined();
}
Cell to_wasm(const JsValue& value, ValType type, const char* what) {
    switch (type) {
        case ValType::I32: return static_cast<uint32_t>(js_to_int32(js_to_number(value)));
        case ValType::I64: return bigint_to_raw64(value);
        case ValType::F32: return std::bit_cast<uint32_t>(static_cast<float>(js_to_number(value)));
        case ValType::F64: return std::bit_cast<uint64_t>(js_to_number(value));
        case ValType::FuncRef: {
            if (value.type == JsType::Null) return 0;
            wasm::Func* func = exported_function(value);
            if (!func) js_throw_type_error(std::string(what) + ": function-typed object expected");
            return static_cast<Cell>(reinterpret_cast<uintptr_t>(func));
        }
        case ValType::ExternRef: return value.type == JsType::Null ? 0 : Activation::keep(value);
        case ValType::Unknown: break;
    }
    return 0;
}
/// DefaultValue: what a slot holds that nothing was given for.
Cell default_value(ValType type) {
    return type == ValType::ExternRef ? Activation::keep(JsValue::make_undefined()) : 0;
}

JsValue call_exported(wasm::Func& func, Args args) {
    const Activation activation;
    Activation::keep_owner(func.owner);
    const wasm::FuncType& type = *func.type;
    std::vector<Cell> cells(std::max(type.params.size(), type.results.size()) + 1);
    for (size_t i = 0; i < type.params.size(); ++i) {
        cells[i] = to_wasm(js_arg(args, i), type.params[i], "type incompatibility when transforming from/to JS");
    }
    with_traps([&] { wasm::call(func, cells.data()); });
    if (type.results.empty()) return JsValue::make_undefined();
    if (type.results.size() == 1) return to_js(cells[0], type.results[0]);
    std::vector<JsValue> results;
    for (size_t i = 0; i < type.results.size(); ++i) results.push_back(to_js(cells[i], type.results[i]));
    return JsValue::make_array(results);
}

void call_host_function(wasm::Func& func, Cell* cells) {
    const wasm::FuncType& type = *func.type;
    std::vector<JsValue> args;
    args.reserve(type.params.size());
    for (size_t i = 0; i < type.params.size(); ++i) args.push_back(to_js(cells[i], type.params[i]));
    const JsValue host = func.host;
    const JsValue result = js_call(host, JsValue::make_undefined(), args);
    const char* const what = "type incompatibility when transforming from/to JS";
    if (type.results.empty()) return;
    if (type.results.size() == 1) {
        cells[0] = to_wasm(result, type.results[0], what);
        return;
    }
    if (!result.is_object_like()) js_throw_type_error("multi-return value must be iterable");
    const std::vector<JsValue> values = js_iterable_to_vector(result);
    if (values.size() != type.results.size()) js_throw_type_error("multi-return length mismatch");
    for (size_t i = 0; i < values.size(); ++i) cells[i] = to_wasm(values[i], type.results[i], what);
}

// ---------------------------------------------------------------------------
// Arguments
// ---------------------------------------------------------------------------

/// `[EnforceRange] unsigned long`.
uint32_t enforce_u32(const JsValue& value, const std::string& what) {
    const double number = js_to_number(value);
    if (!std::isfinite(number)) js_throw_type_error(what + " must be convertible to a valid number");
    const double integer = std::trunc(number);
    if (integer < 0) js_throw_type_error(what + " must be non-negative");
    if (integer > 4294967295.0) js_throw_type_error(what + " must be in the unsigned long range");
    return static_cast<uint32_t>(integer);
}
const JsValue& require_descriptor(Args args, const char* constructor, const char* what) {
    const JsValue& descriptor = js_arg(args, 0);
    if (!descriptor.is_object_like()) {
        js_throw_type_error(std::string("WebAssembly.") + constructor + "(): Argument 0 must be a " + what + " descriptor");
    }
    return descriptor;
}
/// The `initial` and `maximum` of a descriptor. `most` is the limit on the
/// first, past which there is no such thing to make.
wasm::Limits read_limits(const JsValue& descriptor, const std::string& where, uint32_t most) {
    wasm::Limits limits;
    const JsValue initial = descriptor.get_property("initial");
    if (initial.is_undefined()) js_throw_type_error(where + ": Property 'initial' is required");
    limits.min = enforce_u32(initial, where + ": Property 'initial'");
    const JsValue maximum = descriptor.get_property("maximum");
    if (!maximum.is_undefined()) {
        limits.has_max = true;
        limits.max = enforce_u32(maximum, where + ": Property 'maximum'");
        if (limits.max < limits.min) {
            js_throw_range_error(where + ": Property 'maximum': value " + std::to_string(limits.max) +
                                 " is below the lower bound " + std::to_string(limits.min));
        }
    }
    if (limits.min > most) {
        js_throw_range_error(where + ": Property 'initial': value " + std::to_string(limits.min) +
                             " is above the upper bound " + std::to_string(most));
    }
    return limits;
}

std::string bytes_argument(Args args, const std::string& where) {
    std::string bytes;
    const JsValue& source = js_arg(args, 0);
    if (!is_buffer_source(source)) {
        js_throw_type_error(where + ": Argument 0 must be a buffer source");
    }
    typed_array_bytes(source, bytes);  // a detached buffer has none
    return bytes;
}
const std::shared_ptr<const wasm::Module>& module_argument(Args args, const std::string& where) {
    const auto* module = exotic_of<ModuleObject>(js_arg(args, 0));
    if (!module) js_throw_type_error(where + ": Argument 0 must be a WebAssembly.Module");
    return module->module;
}
JsValue imports_argument(Args args, const std::string& where) {
    const JsValue& imports = js_arg(args, 1);
    if (!imports.is_undefined() && !imports.is_object_like()) {
        js_throw_type_error(where + ": Argument 1 must be an object");
    }
    return imports;
}

// ---------------------------------------------------------------------------
// Modules and instances
// ---------------------------------------------------------------------------

std::shared_ptr<const wasm::Module> compile_or_throw(const std::string& bytes, const std::string& where) {
    try {
        return wasm::compile(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
    } catch (const wasm::CompileFailure& failure) {
        throw_wasm_error(kCompileError, where + ": " + failure.message + " @+" + std::to_string(failure.offset));
    }
}
void fill_module(JsValue& object, std::shared_ptr<const wasm::Module> module) {
    object.object_val->exotic = std::make_shared<ModuleObject>(std::move(module));
}

wasm::Instance& instance_in(const JsValue& object) { return exotic_of<InstanceObject>(object)->instance; }

/// "Read the imports": `object` becomes the instance, with everything it
/// imports in its lists and nothing of its own yet.
void read_imports(JsValue& object, std::shared_ptr<const wasm::Module> module, const JsValue& imports,
                  const std::string& where) {
    if (!module->imports.empty() && imports.is_undefined()) {
        js_throw_type_error(where + ": Imports argument must be present and must be an object");
    }
    const auto holder = std::make_shared<InstanceObject>();
    wasm::Instance& instance = holder->instance;
    instance.module = module;
    instance.owner = object.object_val.get();
    // Reading an import runs script, so what has been read is where the
    // collector finds it.
    object.object_val->exotic = holder;

    const Activation activation;
    for (size_t i = 0; i < module->imports.size(); ++i) {
        const wasm::Import& import = module->imports[i];
        const std::string at = where + ": Import #" + std::to_string(i) + " \"" + import.module + "\"";
        const JsValue from = imports.get_property(import.module);
        if (!from.is_object_like()) js_throw_type_error(at + ": module is not an object or function");
        const JsValue value = from.get_property(import.name);
        const auto refuse = [&](const std::string& why) {
            throw_wasm_error(kLinkError, at + " \"" + import.name + "\": " + why);
        };
        switch (import.kind) {
            case ExternKind::Func: {
                if (!value.is_function()) refuse("function import requires a callable");
                const wasm::FuncType& type = module->types[import.type_index];
                if (wasm::Func* exported = exported_function(value)) {
                    if (!(*exported->type == type)) refuse("imported function does not match the expected type");
                    instance.funcs.push_back(exported);
                    break;
                }
                wasm::Func& func = instance.own_funcs.emplace_back();
                func.type = &type;
                func.owner = instance.owner;
                func.instance = &instance;
                func.index = static_cast<uint32_t>(instance.funcs.size());
                func.host = value;
                instance.funcs.push_back(&func);
                break;
            }
            case ExternKind::Table: {
                wasm::Table* table = thing_of<wasm::Table>(value);
                if (!table) refuse("table import requires a WebAssembly.Table");
                const wasm::Limits& wanted = import.table.limits;
                if (table->slots.size() < wanted.min) {
                    refuse("table import has " + std::to_string(table->slots.size()) + " elements, which is less than the required minimum " + std::to_string(wanted.min));
                }
                if (wanted.has_max) {
                    if (!table->type.limits.has_max) refuse("table import has no maximum length; required: " + std::to_string(wanted.max));
                    if (table->type.limits.max > wanted.max) {
                        refuse("table import has maximum " + std::to_string(table->type.limits.max) + " larger than the module's declared maximum " + std::to_string(wanted.max));
                    }
                }
                if (table->type.element != import.table.element) refuse("imported table does not match the expected type");
                instance.tables.push_back(table);
                break;
            }
            case ExternKind::Memory: {
                wasm::Memory* memory = thing_of<wasm::Memory>(value);
                if (!memory) refuse("memory import must be a WebAssembly.Memory object");
                if (memory->pages() < import.memory.min) {
                    refuse("memory import has " + std::to_string(memory->pages()) + " pages which is smaller than the declared initial of " + std::to_string(import.memory.min));
                }
                if (import.memory.has_max) {
                    if (!memory->limits.has_max) refuse("memory import has no maximum limit, expected at most " + std::to_string(import.memory.max));
                    if (memory->limits.max > import.memory.max) {
                        refuse("memory import has a larger maximum size " + std::to_string(memory->limits.max) + " than the module's declared maximum " + std::to_string(import.memory.max));
                    }
                }
                instance.memories.push_back(memory);
                break;
            }
            case ExternKind::Global: {
                if (wasm::Global* global = thing_of<wasm::Global>(value)) {
                    if (global->type.is_mutable != import.global.is_mutable) refuse("imported global does not match the expected mutability");
                    if (global->type.type != import.global.type) refuse("imported global does not match the expected type");
                    instance.globals.push_back(global);
                    break;
                }
                if (import.global.is_mutable) refuse("imported mutable global must be a WebAssembly.Global object");
                const ValType type = import.global.type;
                if (type == ValType::I64 ? !value.is_bigint() : (!wasm::is_ref(type) && value.type != JsType::Number)) {
                    refuse(type == ValType::I64 ? "global import must be a BigInt" : "global import must be a number, valid Wasm reference, or WebAssembly.Global object");
                }
                if (type == ValType::FuncRef && value.type != JsType::Null && !exported_function(value)) {
                    refuse("imported funcref global must be null or WebAssembly function (type 'funcref') object");
                }
                wasm::Global& global = instance.own_globals.emplace_back(import.global);
                global.owner = instance.owner;
                instance.globals.push_back(&global);
                global.set(to_wasm(value, type, "global import"));
                break;
            }
        }
    }
}

/// "Instantiate the core of a module", and the object its exports are in.
void finish_instance(JsValue& object) {
    wasm::Instance& instance = instance_in(object);
    const Activation activation;
    with_traps([&] { wasm::initialize(instance); });

    JsObject* exports = Heap::default_heap().allocate_object();
    exports->prototype = nullptr;
    instance.exports = exports;
    JsValue holder = JsValue::make_object(exports);
    for (const wasm::Export& item : instance.module->exports) {
        JsValue value;
        switch (item.kind) {
            case ExternKind::Func: value = function_object(*instance.funcs[item.index]); break;
            case ExternKind::Table: value = object_for(*instance.tables[item.index], kTable); break;
            case ExternKind::Memory: value = object_for(*instance.memories[item.index], kMemory); break;
            case ExternKind::Global: value = object_for(*instance.globals[item.index], kGlobal); break;
        }
        holder.define_property(item.name, value, PropertyMap::Enumerable);
    }
    exports->extensible = false;
    exports->sealed = true;
    exports->frozen = true;
}

const char* kind_name(ExternKind kind) {
    switch (kind) {
        case ExternKind::Func: return "function";
        case ExternKind::Table: return "table";
        case ExternKind::Memory: return "memory";
        case ExternKind::Global: return "global";
    }
    return "";
}

void define_plain(JsValue& object, const char* name, JsValue value) {
    object.define_property(name, std::move(value), PropertyMap::Default);
}

JsValue module_exports(Args args) {
    const auto module = module_argument(args, "WebAssembly.Module.exports()");
    std::vector<JsValue> out;
    for (const wasm::Export& item : module->exports) {
        JsValue entry = JsValue::make_object();
        define_plain(entry, "name", JsValue::make_string(item.name));
        define_plain(entry, "kind", JsValue::make_string(kind_name(item.kind)));
        out.push_back(entry);
    }
    return JsValue::make_array(out);
}
JsValue module_imports(Args args) {
    const auto module = module_argument(args, "WebAssembly.Module.imports()");
    std::vector<JsValue> out;
    for (const wasm::Import& item : module->imports) {
        JsValue entry = JsValue::make_object();
        define_plain(entry, "module", JsValue::make_string(item.module));
        define_plain(entry, "name", JsValue::make_string(item.name));
        define_plain(entry, "kind", JsValue::make_string(kind_name(item.kind)));
        out.push_back(entry);
    }
    return JsValue::make_array(out);
}
JsValue module_custom_sections(Args args) {
    const auto module = module_argument(args, "WebAssembly.Module.customSections()");
    if (js_arg(args, 1).is_undefined()) {
        js_throw_type_error("WebAssembly.Module.customSections(): Argument 1 is required");
    }
    const std::string name = js_to_string(args[1]);
    std::vector<JsValue> out;
    for (const auto& [section, bytes] : module->custom_sections) {
        if (section == name) out.push_back(array_buffer_from_bytes(bytes));
    }
    return JsValue::make_array(out);
}

// ---------------------------------------------------------------------------
// The functions that answer a promise
// ---------------------------------------------------------------------------

/// Settles `promise` with what `body` answers, or with what it throws.
void settle_with(const std::shared_ptr<PromiseData>& promise, const std::function<JsValue()>& body) {
    JsValue value, thrown;
    if (js_capture_throw([&] { value = body(); }, thrown)) Promise::resolve(promise, value);
    else Promise::reject(promise, thrown);
}
/// The same, as a task of its own: what the standard does in parallel and
/// then queues a task for.
void settle_later(const std::shared_ptr<PromiseData>& promise, std::vector<JsValue> values,
                  std::function<JsValue(std::vector<JsValue>&)> body) {
    const auto held = std::make_shared<std::vector<JsValue>>(std::move(values));
    held->push_back(Promise::create_promise_instance(promise));
    const RealmProtos* protos = realm_protos();
    if (!protos) return;
    EventLoop::default_loop().post_task(
        [promise, held, realm = protos->intrinsics, alive = protos->alive, body = std::move(body)] {
            if (!alive->load()) return;
            struct Restore {
                JsIntrinsics* before{&JsIntrinsics::get()};
                ~Restore() { JsIntrinsics::set_current(before); }
            } restore;
            JsIntrinsics::set_current(realm);
            settle_with(promise, [&] { return body(*held); });
        },
        {held});
}

JsValue async_compile(const std::shared_ptr<PromiseData>& promise, std::string bytes, std::string where) {
    settle_later(promise, {}, [bytes = std::move(bytes), where = std::move(where)](std::vector<JsValue>&) {
        JsValue object = bare_object(kModule);
        fill_module(object, compile_or_throw(bytes, where));
        return object;
    });
    return Promise::create_promise_instance(promise);
}
/// Compiles, reads the imports and instantiates, for the answer
/// `{module, instance}`.
JsValue async_instantiate(const std::shared_ptr<PromiseData>& promise, std::string bytes, JsValue imports, std::string where) {
    settle_later(promise, {std::move(imports)},
                 [bytes = std::move(bytes), where = std::move(where)](std::vector<JsValue>& values) {
        JsValue module = bare_object(kModule);
        fill_module(module, compile_or_throw(bytes, where));
        JsValue instance = bare_object(kInstance);
        read_imports(instance, exotic_of<ModuleObject>(module)->module, values[0], where);
        finish_instance(instance);
        JsValue result = JsValue::make_object();
        define_plain(result, "module", module);
        define_plain(result, "instance", instance);
        return result;
    });
    return Promise::create_promise_instance(promise);
}

/// A promise function: what goes wrong before the work starts is a rejection.
template <typename Body>
JsValue promise_function(Body&& body) {
    JsValue result, thrown;
    if (js_capture_throw([&] { result = body(); }, thrown)) return result;
    return Promise::make_rejected(thrown);
}

JsValue wasm_compile(Args args) {
    return promise_function([&] {
        const std::string where = "WebAssembly.compile()";
        return async_compile(std::make_shared<PromiseData>(), bytes_argument(args, where), where);
    });
}
JsValue wasm_instantiate(Args args) {
    return promise_function([&] {
        const std::string where = "WebAssembly.instantiate()";
        const JsValue& source = js_arg(args, 0);
        const auto* module = exotic_of<ModuleObject>(source);
        if (!module) {
            if (!is_buffer_source(source)) {
                js_throw_type_error(where + ": Argument 0 must be a buffer source or a WebAssembly object");
            }
            const JsValue imports = imports_argument(args, where);
            return async_instantiate(std::make_shared<PromiseData>(), bytes_argument(args, where), imports, where);
        }
        const JsValue imports = imports_argument(args, where);
        const auto promise = std::make_shared<PromiseData>();
        JsValue instance = bare_object(kInstance);
        read_imports(instance, module->module, imports, where);
        settle_later(promise, {instance}, [](std::vector<JsValue>& values) {
            finish_instance(values[0]);
            return values[0];
        });
        return Promise::create_promise_instance(promise);
    });
}

/// The bytes of a `Response`, for the streaming functions: checked as the Web
/// interface says, then read whole. (Nothing here compiles while it loads.)
JsValue with_response(const JsValue& source, std::vector<JsValue> values,
                      std::function<void(const std::shared_ptr<PromiseData>&, std::string, std::vector<JsValue>&)> then) {
    const auto promise = std::make_shared<PromiseData>();
    const auto held = std::make_shared<std::vector<JsValue>>(std::move(values));
    const JsValue result = Promise::create_promise_instance(promise);
    held->push_back(result);
    Promise::subscribe(Promise::to_promise(source), [promise, held, then](bool rejected, const JsValue& response) {
        if (rejected) return Promise::reject(promise, response);
        JsValue thrown;
        JsValue body;
        if (!js_capture_throw([&] {
                const JsValue read = response.is_object_like() ? response.get_property("arrayBuffer") : JsValue();
                const JsValue headers = response.is_object_like() ? response.get_property("headers") : JsValue();
                if (!read.is_function() || !headers.is_object_like()) {
                    js_throw_type_error("WebAssembly: Argument 0 must be a Response or a Promise resolving to one");
                }
                const JsValue type = js_call(headers.get_property("get"), headers, {JsValue::make_string("Content-Type")});
                std::string mime = type.is_nullish() ? "" : js_to_string(type);
                std::transform(mime.begin(), mime.end(), mime.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                const size_t from = mime.find_first_not_of(" \t\r\n");
                mime = from == std::string::npos ? "" : mime.substr(from, mime.find_last_not_of(" \t\r\n") - from + 1);
                if (mime != "application/wasm") {
                    js_throw_type_error("WebAssembly: Incorrect response MIME type. Expected 'application/wasm'.");
                }
                if (!response.get_property("ok").is_truthy()) js_throw_type_error("WebAssembly: HTTP status code is not ok");
                body = js_call(read, response, {});
            }, thrown)) {
            return Promise::reject(promise, thrown);
        }
        Promise::subscribe(Promise::to_promise(body), [promise, held, then](bool failed, const JsValue& buffer) {
            if (failed) return Promise::reject(promise, buffer);
            std::string bytes;
            typed_array_bytes(buffer, bytes);
            then(promise, std::move(bytes), *held);
        }, held);
    }, held);
    return result;
}
JsValue wasm_compile_streaming(Args args) {
    return promise_function([&] {
        return with_response(js_arg(args, 0), {}, [](const std::shared_ptr<PromiseData>& promise, std::string bytes, std::vector<JsValue>&) {
            async_compile(promise, std::move(bytes), "WebAssembly.compileStreaming()");
        });
    });
}
JsValue wasm_instantiate_streaming(Args args) {
    return promise_function([&] {
        const std::string where = "WebAssembly.instantiateStreaming()";
        return with_response(js_arg(args, 0), {imports_argument(args, where)},
                             [where](const std::shared_ptr<PromiseData>& promise, std::string bytes, std::vector<JsValue>& values) {
            async_instantiate(promise, std::move(bytes), values[0], where);
        });
    });
}

// ---------------------------------------------------------------------------
// Memory, Table and Global
// ---------------------------------------------------------------------------

/// The ArrayBuffer of a memory that has grown is detached; the next read of
/// `buffer` makes another over the bytes there are now. A resizable buffer is
/// the exception: its bytes are the memory's bytes, so growing the memory
/// grows that buffer in place and keeps its identity.
void detach_buffer(wasm::Memory& memory) {
    if (memory.buffer.is_undefined()) return;
    if (array_buffer_is_resizable(memory.buffer)) return;
    array_buffer_release_external(memory.buffer, memory.bytes);
    memory.buffer = JsValue::make_undefined();
}

/// ArrayBuffer.prototype.resize on a memory-backed resizable buffer is a
/// memory growth operation, not an independent resize of the JavaScript vector.
/// WebAssembly memories grow in whole pages and cannot shrink through this API.
void resize_memory_buffer(void* context, std::size_t new_byte_length) {
    wasm::Memory& memory = *static_cast<wasm::Memory*>(context);
    const std::size_t current = memory.bytes->size();
    if (new_byte_length % wasm::kPageSize != 0)
        js_throw_range_error("WebAssembly.Memory buffer resize: newByteLength must be a page multiple");
    if (new_byte_length < current)
        js_throw_range_error("WebAssembly.Memory buffer resize: cannot shrink a memory buffer");
    if (new_byte_length == current) return;
    const std::size_t pages = (new_byte_length - current) / wasm::kPageSize;
    if (pages > wasm::kMaxPages || memory.grow(static_cast<uint32_t>(pages)) < 0)
        js_throw_range_error("WebAssembly.Memory buffer resize: Maximum memory size exceeded");
}

/// Make the one cached buffer with the requested resizability. Changing that
/// bit detaches the old buffer; the bytes themselves stay with the memory.
JsValue memory_buffer_with_resizability(wasm::Memory& memory, bool resizable) {
    if (!memory.buffer.is_undefined()) array_buffer_release_external(memory.buffer, memory.bytes);
    const std::size_t maximum = resizable
        ? static_cast<std::size_t>(memory.limits.has_max ? memory.limits.max : wasm::kMaxPages) * wasm::kPageSize
        : memory.bytes->size();
    memory.buffer = array_buffer_over_external(
        memory.bytes, resizable, maximum,
        resizable ? resize_memory_buffer : nullptr,
        resizable ? static_cast<void*>(&memory) : nullptr, memory.owner);
    return memory.buffer;
}

JsValue construct_memory(Args args) {
    require_new("Memory");
    const std::string where = "WebAssembly.Memory()";
    const wasm::Limits limits = read_limits(require_descriptor(args, "Memory", "memory"), where, wasm::kMaxPages);
    if (limits.has_max && limits.max > wasm::kMaxPages) {
        js_throw_range_error(where + ": Property 'maximum': value " + std::to_string(limits.max) +
                             " is above the upper bound " + std::to_string(wasm::kMaxPages));
    }
    JsValue object = new_object(kMemory);
    auto memory = std::make_unique<wasm::Memory>();
    memory->limits = limits;
    if (memory->grow(limits.min) < 0) js_throw_range_error(where + ": could not allocate memory");
    give(object, std::move(memory));
    return object;
}
JsValue memory_buffer(Args) {
    wasm::Memory& memory = this_thing<wasm::Memory>("WebAssembly.Memory.buffer");
    if (memory.buffer.is_undefined()) memory_buffer_with_resizability(memory, false);
    return memory.buffer;
}

JsValue memory_to_resizable_buffer(Args args) {
    wasm::Memory& memory = this_thing<wasm::Memory>("WebAssembly.Memory.toResizableBuffer");
    const JsValue current = memory_buffer(args);
    if (array_buffer_is_resizable(current)) return current;
    return memory_buffer_with_resizability(memory, true);
}

JsValue memory_to_fixed_length_buffer(Args args) {
    wasm::Memory& memory = this_thing<wasm::Memory>("WebAssembly.Memory.toFixedLengthBuffer");
    const JsValue current = memory_buffer(args);
    if (!array_buffer_is_resizable(current)) return current;
    return memory_buffer_with_resizability(memory, false);
}

JsValue memory_grow(Args args) {
    wasm::Memory& memory = this_thing<wasm::Memory>("WebAssembly.Memory.grow()");
    const JsValue self = JsValue::current_this();
    const uint32_t delta = enforce_u32(js_arg(args, 0), "WebAssembly.Memory.grow(): Argument 0");
    const int64_t before = memory.grow(delta);
    if (before < 0) js_throw_range_error("WebAssembly.Memory.grow(): Maximum memory size exceeded");
    detach_buffer(memory);
    return JsValue::make_number(static_cast<double>(before));
}

JsValue construct_table(Args args) {
    require_new("Table");
    const std::string where = "WebAssembly.Table()";
    const JsValue& descriptor = require_descriptor(args, "Table", "table");
    wasm::TableType type;
    const JsValue element = descriptor.get_property("element");
    const std::string name = element.is_undefined() ? "" : js_to_string(element);
    if (name == "externref") type.element = ValType::ExternRef;
    else if (name != "anyfunc") js_throw_type_error(where + ": Descriptor property 'element' must be a WebAssembly reference type");
    type.limits = read_limits(descriptor, where, wasm::kMaxTableSize);
    const Activation activation;
    const JsValue& value = js_arg(args, 1);
    const Cell cell = value.is_undefined() ? default_value(type.element)
                                           : to_wasm(value, type.element, "WebAssembly.Table(): Argument 1 is invalid");
    JsValue object = new_object(kTable);
    auto table = std::make_unique<wasm::Table>(type);
    table->slots.grow(type.limits.min, cell);
    give(object, std::move(table));
    return object;
}
uint32_t table_index(const wasm::Table& table, Args args, const std::string& where) {
    const uint32_t index = enforce_u32(js_arg(args, 0), where + ": Argument 0");
    if (index >= table.slots.size()) {
        js_throw_range_error(where + ": invalid address " + std::to_string(index) + " in " +
                             wasm::type_name(table.type.element) + " table of size " + std::to_string(table.slots.size()));
    }
    return index;
}
/// The optional value of `set` and `grow`.
Cell table_value(const wasm::Table& table, Args args, const char* where) {
    return args.size() < 2 ? default_value(table.type.element) : to_wasm(args[1], table.type.element, where);
}
JsValue table_get(Args args) {
    wasm::Table& table = this_thing<wasm::Table>("WebAssembly.Table.get()");
    const uint32_t index = table_index(table, args, "WebAssembly.Table.get()");
    return to_js(table.slots.get(index), table.type.element);
}
JsValue table_set(Args args) {
    wasm::Table& table = this_thing<wasm::Table>("WebAssembly.Table.set()");
    const JsValue self = JsValue::current_this();
    const uint32_t index = table_index(table, args, "WebAssembly.Table.set()");
    const Activation activation;
    table.slots.set(index, table_value(table, args, "WebAssembly.Table.set(): Argument 1 is invalid for table"));
    return JsValue::make_undefined();
}
JsValue table_grow(Args args) {
    wasm::Table& table = this_thing<wasm::Table>("WebAssembly.Table.grow()");
    const JsValue self = JsValue::current_this();
    const uint32_t delta = enforce_u32(js_arg(args, 0), "WebAssembly.Table.grow(): Argument 0");
    const Activation activation;
    const Cell value = table_value(table, args, "WebAssembly.Table.grow(): Argument 1 is invalid");
    const int64_t before = table.grow(delta, value);
    if (before < 0) js_throw_range_error("WebAssembly.Table.grow(): failed to grow table by " + std::to_string(delta));
    return JsValue::make_number(static_cast<double>(before));
}

JsValue construct_global(Args args) {
    require_new("Global");
    const std::string where = "WebAssembly.Global()";
    const JsValue& descriptor = require_descriptor(args, "Global", "global");
    wasm::GlobalType type;
    type.is_mutable = descriptor.get_property("mutable").is_truthy();
    const JsValue named = descriptor.get_property("value");
    const std::string name = named.is_undefined() ? "" : js_to_string(named);
    if (name == "i32") type.type = ValType::I32;
    else if (name == "i64") type.type = ValType::I64;
    else if (name == "f32") type.type = ValType::F32;
    else if (name == "f64") type.type = ValType::F64;
    else if (name == "externref") type.type = ValType::ExternRef;
    else if (name == "anyfunc") type.type = ValType::FuncRef;
    else js_throw_type_error(where + ": Descriptor property 'value' must be a WebAssembly type");
    const Activation activation;
    const JsValue& value = js_arg(args, 1);
    const Cell cell = value.is_undefined() ? default_value(type.type)
                                           : to_wasm(value, type.type, "WebAssembly.Global(): The value of funcref globals must be null or an exported function");
    JsValue object = new_object(kGlobal);
    auto global = std::make_unique<wasm::Global>(type);
    global->set(cell);
    give(object, std::move(global));
    return object;
}
JsValue global_value(Args) {
    const wasm::Global& global = this_thing<wasm::Global>("get WebAssembly.Global.value");
    return to_js(global.get(), global.type.type);
}
JsValue set_global_value(Args args) {
    wasm::Global& global = this_thing<wasm::Global>("set WebAssembly.Global.value");
    const JsValue self = JsValue::current_this();
    if (!global.type.is_mutable) js_throw_type_error("set WebAssembly.Global.value: Can't set the value of an immutable global.");
    const Activation activation;
    global.set(to_wasm(js_arg(args, 0), global.type.type, "set WebAssembly.Global.value"));
    return JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// Installing
// ---------------------------------------------------------------------------

/// Web IDL's operations and attributes enumerate, unlike the language's own.
void define_operation(JsValue& object, const char* name, int length, JsValue::NativeFn fn) {
    object.define_property(name, js_make_method(name, length, std::move(fn)), PropertyMap::Default);
}
void define_attribute(JsValue& object, const std::string& name, JsValue::NativeFn getter, JsValue::NativeFn setter = nullptr) {
    object.define_accessor(name, js_make_method(("get " + name).c_str(), 0, std::move(getter)),
                           setter ? js_make_method(("set " + name).c_str(), 1, std::move(setter)) : JsValue::make_undefined(),
                           PropertyMap::Enumerable | PropertyMap::Configurable);
}

}  // namespace

void install_webassembly_builtins(JsEnvironment& global, std::shared_ptr<const std::atomic<bool>> alive) {
    wasm::call_host = call_host_function;
    wasm::memory_grown = detach_buffer;

    JsIntrinsics& intrinsics = JsIntrinsics::get();
    const auto protos = std::make_shared<RealmProtos>();
    protos->intrinsics = &intrinsics;
    protos->alive = std::move(alive);
    JsObject* const holder = Heap::default_heap().allocate_object();
    holder->exotic = protos;
    intrinsics.object_proto->slots[kRealmSlot] = JsValue::make_object(holder);

    JsValue wasm_object = JsValue::make_object();
    JsValue proto_values[kProtoCount];
    JsValue constructors[kProtoCount];
    const auto install = [&](Proto which, JsValue constructor) {
        JsValue proto = JsValue::make_object();
        protos->protos[which] = proto.object_val.get();
        proto.define_property("constructor", constructor, PropertyMap::Hidden);
        constructor.define_property("prototype", proto, 0);
        if (which >= kCompileError) {
            proto.object_val->prototype = intrinsics.error_protos[static_cast<int>(JsErrorKind::Error)];
            js_define_hidden(proto.object_val.get(), "name", JsValue::make_string(kProtoNames[which]));
            js_define_hidden(proto.object_val.get(), "message", JsValue::make_string(""));
            const JsValue error = proto.object_val->prototype->properties.entry("constructor").second;
            js_set_prototype(constructor.function_cell(), error.as_prototype());
        } else {
            proto.define_property("@@toStringTag", JsValue::make_string(std::string("WebAssembly.") + kProtoNames[which]),
                                  PropertyMap::Configurable);
        }
        wasm_object.define_property(kProtoNames[which], constructor, PropertyMap::Hidden);
        proto_values[which] = proto;
        constructors[which] = constructor;
    };

    install(kModule, js_make_native("Module", 1, [](Args args) {
        require_new("Module");
        const std::string where = "WebAssembly.Module()";
        auto module = compile_or_throw(bytes_argument(args, where), where);
        JsValue object = new_object(kModule);
        fill_module(object, std::move(module));
        return object;
    }));
    install(kInstance, js_make_native("Instance", 1, [](Args args) {
        require_new("Instance");
        const std::string where = "WebAssembly.Instance()";
        const auto module = module_argument(args, where);
        const JsValue imports = imports_argument(args, where);
        JsValue object = new_object(kInstance);
        read_imports(object, module, imports, where);
        finish_instance(object);
        return object;
    }));
    install(kMemory, js_make_native("Memory", 1, construct_memory));
    install(kTable, js_make_native("Table", 1, construct_table));
    install(kGlobal, js_make_native("Global", 1, construct_global));
    for (const Proto which : {kCompileError, kLinkError, kRuntimeError}) {
        install(which, js_make_native(kProtoNames[which], 1, [which](Args args) {
            JsValue error = js_make_bare_error(JsErrorKind::Error, JsValue::default_proto_realm());
            if (JsObject* proto = realm_proto(which)) error.object_val->prototype = proto;
            const JsValue& message = js_arg(args, 0);
            if (!message.is_undefined()) {
                error.define_property("message", JsValue::make_string(js_to_string(message)), PropertyMap::Hidden);
            }
            const JsValue& options = js_arg(args, 1);
            if (options.is_object_like() && options.has_property("cause")) {
                error.define_property("cause", options.get_property("cause"), PropertyMap::Hidden);
            }
            return error;
        }));
    }

    define_operation(constructors[kModule], "exports", 1, module_exports);
    define_operation(constructors[kModule], "imports", 1, module_imports);
    define_operation(constructors[kModule], "customSections", 2, module_custom_sections);
    define_attribute(proto_values[kInstance], "exports", [](Args) {
        const auto* instance = exotic_of<InstanceObject>(JsValue::current_this());
        if (!instance) js_throw_type_error("WebAssembly.Instance.exports: Receiver is not a WebAssembly.Instance");
        return JsValue::make_object(instance->instance.exports);
    });
    define_operation(proto_values[kMemory], "grow", 1, memory_grow);
    define_operation(proto_values[kMemory], "toResizableBuffer", 0, memory_to_resizable_buffer);
    define_operation(proto_values[kMemory], "toFixedLengthBuffer", 0, memory_to_fixed_length_buffer);
    define_attribute(proto_values[kMemory], "buffer", memory_buffer);
    define_operation(proto_values[kTable], "grow", 1, table_grow);
    define_operation(proto_values[kTable], "set", 1, table_set);
    define_operation(proto_values[kTable], "get", 1, table_get);
    define_attribute(proto_values[kTable], "length", [](Args) {
        return JsValue::make_number(static_cast<double>(this_thing<wasm::Table>("WebAssembly.Table.length").slots.size()));
    });
    define_operation(proto_values[kGlobal], "valueOf", 0, global_value);
    define_attribute(proto_values[kGlobal], "value", global_value, set_global_value);

    define_operation(wasm_object, "compile", 1, wasm_compile);
    define_operation(wasm_object, "validate", 1, [](Args args) {
        const std::string bytes = bytes_argument(args, "WebAssembly.validate()");
        try {
            wasm::compile(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
        } catch (const wasm::CompileFailure&) {
            return JsValue::make_boolean(false);
        }
        return JsValue::make_boolean(true);
    });
    define_operation(wasm_object, "instantiate", 1, wasm_instantiate);
    define_operation(wasm_object, "compileStreaming", 1, wasm_compile_streaming);
    define_operation(wasm_object, "instantiateStreaming", 1, wasm_instantiate_streaming);
    wasm_object.define_property("@@toStringTag", JsValue::make_string("WebAssembly"), PropertyMap::Configurable);
    global.define("WebAssembly", wasm_object);
}

/// The structured clone algorithm's `WebAssembly.Module` (js-api §5.1: the
/// interface is `[Serializable]`). The compiled code is shared, not copied:
/// the clone is a second script object over the same `wasm::Module`, so a
/// module posted to a frame or a worker runs there without recompiling and
/// without the bytes ever being read again. Chromium 158 and Node v22.22.3
/// both answer a module here; this engine refused it as a host object.
std::shared_ptr<const wasm::Module> js_wasm_module_of(const JsValue& value) {
    auto* exotic = exotic_of<ModuleObject>(value);
    return exotic ? exotic->module : nullptr;
}

JsValue js_wasm_module_object(const std::shared_ptr<const wasm::Module>& module) {
    JsValue object = bare_object(kModule);
    fill_module(object, module);
    return object;
}

bool js_wasm_module_clone(const JsValue& value, JsValue& out) {
    const auto module = js_wasm_module_of(value);
    if (!module) return false;
    out = js_wasm_module_object(module);
    return true;
}

}  // namespace litebird
