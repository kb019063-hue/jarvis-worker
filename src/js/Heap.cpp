#include "litebird/js/Heap.hpp"
#include "litebird/js/JsValue.hpp"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <limits>

namespace litebird {

namespace {
Heap::EnvironmentTracer g_environment_tracer;

size_t estimated_live_array_storage(const JsObject& object) {
    const size_t places = object.array_elements.size();
    const size_t block_places = std::max<size_t>(1, 512 / sizeof(JsValue));
    const size_t blocks = places / block_places + (places % block_places != 0);
    size_t bytes = places > std::numeric_limits<size_t>::max() / sizeof(JsValue)
        ? std::numeric_limits<size_t>::max() : places * sizeof(JsValue);
    const size_t block_bytes = blocks > std::numeric_limits<size_t>::max() / sizeof(void*)
        ? std::numeric_limits<size_t>::max() : blocks * sizeof(void*);
    if (bytes > std::numeric_limits<size_t>::max() - block_bytes)
        bytes = std::numeric_limits<size_t>::max();
    else
        bytes += block_bytes;
    if (object.array_holes) {
        const size_t words = object.array_holes->bits.size();
        const size_t bitmap_bytes = words > std::numeric_limits<size_t>::max() / sizeof(uint64_t)
            ? std::numeric_limits<size_t>::max() : words * sizeof(uint64_t);
        const size_t overhead = sizeof(JsObject::Holes);
        const size_t hole_bytes = bitmap_bytes > std::numeric_limits<size_t>::max() - overhead
            ? std::numeric_limits<size_t>::max() : bitmap_bytes + overhead;
        if (bytes > std::numeric_limits<size_t>::max() - hole_bytes)
            bytes = std::numeric_limits<size_t>::max();
        else
            bytes += hole_bytes;
    }
    return bytes;
}

thread_local uint32_t t_agent = 0;
std::atomic<uint32_t> g_next_agent{1};
// Collections are numbered across all heaps, so a scope visited by one heap
// is never mistaken for visited by another.
std::atomic<uint64_t> g_epoch{0};

// CellRef converts between JsObject* and HeapObject* without seeing JsObject's
// definition, which is only sound if the base sits at the start of the object.
[[maybe_unused]] const bool g_layout_checked = [] {
    JsObject probe;
    if (static_cast<void*>(static_cast<HeapObject*>(&probe)) != static_cast<void*>(&probe)) std::abort();
    return true;
}();
}

void ArrayElements::report_growth(size_t before) {
    if (!m_heap) return;
    const size_t old_places = std::bit_floor(before);
    const size_t places = std::bit_floor(size());
    const size_t added_places = places - old_places;
    size_t bytes = added_places > std::numeric_limits<size_t>::max() / sizeof(JsValue)
        ? std::numeric_limits<size_t>::max() : added_places * sizeof(JsValue);

    // std::deque does not expose its allocated blocks or map capacity. Include
    // a conservative estimate of one map pointer per 512 bytes of elements;
    // this follows the usual deque block scale without pretending to measure
    // allocator-specific slack. Charge only at the same power-of-two growth
    // points as the element estimate, keeping the hot push path logarithmic.
    const size_t block_places = std::max<size_t>(1, 512 / sizeof(JsValue));
    const size_t old_blocks = old_places / block_places + (old_places % block_places != 0);
    const size_t blocks = places / block_places + (places % block_places != 0);
    const size_t added_blocks = blocks - old_blocks;
    const size_t map_bytes = added_blocks > std::numeric_limits<size_t>::max() / sizeof(void*)
        ? std::numeric_limits<size_t>::max() : added_blocks * sizeof(void*);
    if (bytes > std::numeric_limits<size_t>::max() - map_bytes)
        bytes = std::numeric_limits<size_t>::max();
    else
        bytes += map_bytes;
    m_heap->account_array_growth(m_agent, bytes);
}

void ArrayElements::report_aux_growth(size_t bytes) {
    if (m_heap && bytes) m_heap->account_array_growth(m_agent, bytes);
}

PropertyMap* JsObject::private_map(bool create) {
    if (!private_slots && create) private_slots = std::make_unique<PropertyMap>();
    return private_slots.get();
}

void JsObject::trace(Heap& heap) {
    if (prototype) {
        heap.mark_object(prototype);
    }
    for (auto& entry : properties) {
        heap.mark_value(entry.second);
        if (entry.setter) heap.mark_shared_value(entry.setter);
    }
    for (auto& entry : slots) {
        heap.mark_value(entry.second);
    }
    if (private_slots) {
        for (auto& entry : *private_slots) {
            heap.mark_value(entry.second);
            if (entry.setter) heap.mark_shared_value(entry.setter);
        }
    }
    for (auto& elem : array_elements) {
        heap.mark_value(elem);
    }
    if (trace_extra) trace_extra(heap);
    if (exotic) exotic->trace(heap);
    if (dom_node && trace_dom_node) trace_dom_node(heap, *this);
    // The function this cell stands for. The copy is counted like a
    // property, and its payload holds the one handle to this cell
    // (count_value): that is what lets the pair be collected together.
    if (const JsValue* function = function_value()) heap.mark_held_value(*function, internal.use_count());
}

void JsObject::set_function_value(const JsValue& function) {
    klass = ObjectClass::Function;
    internal = std::make_shared<JsValue>(function);
}

void JsObject::release_contents() {
    // Everything is moved out before anything is destroyed: destroying one
    // member can run code (a DOM node's destructor, a suspended function being
    // unwound) that must find this cell empty, not half torn down.
    if (dom_node && release_dom_node) release_dom_node(*this);
    PropertyMap dropped_properties = std::move(properties);
    properties.clear();
    std::deque<JsValue> dropped_elements = std::move(array_elements);
    array_elements.clear();
    auto dropped_internal = std::move(internal);
    auto dropped_trace = std::move(trace_extra);
    auto dropped_fallback = std::move(lookup_fallback);
    auto dropped_hook = std::move(assign_hook);
    auto dropped_node = std::move(dom_node);
    auto dropped_exotic = std::move(exotic);
    // Private fields are values like any other: they are moved out first too,
    // so a destructor that runs while they are dropped finds this cell empty.
    auto dropped_privates = std::move(private_slots);
    auto dropped_slots = std::move(slots);
    exotic.reset();
    internal.reset();
    trace_extra = nullptr;
    lookup_fallback.reset();
    assign_hook.reset();
    dom_node.reset();
    prototype = nullptr;
}

void Heap::set_environment_tracer(EnvironmentTracer tracer) {
    g_environment_tracer = tracer;
}

uint32_t Heap::current_agent() {
    return t_agent;
}

uint32_t Heap::enter_new_agent() {
    t_agent = g_next_agent.fetch_add(1);
    return t_agent;
}

void Heap::join_agent(uint32_t agent) {
    t_agent = agent;
}

Heap::Heap() = default;

Heap::~Heap() {
    // Cells refer to each other, so every handle is dropped first and the
    // memory is freed only afterwards.
    for (HeapObject* cell = m_head; cell; cell = cell->next_cell) cell->release_contents();
    HeapObject* curr = m_head;
    while (curr) {
        HeapObject* next = curr->next_cell;
        delete curr;
        curr = next;
    }
    m_head = nullptr;
}

Heap& Heap::default_heap() {
    // Never destroyed. Values that live in static storage release their
    // handles while the process exits, in an order nobody controls, and a
    // handle must always point at a cell that still exists.
    static Heap* s_heap = new Heap();
    return *s_heap;
}

JsObject* Heap::allocate_object() {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto* obj = new JsObject(this, t_agent);
    obj->is_marked = false;
    obj->agent = t_agent;
    obj->next_cell = m_head;
    m_head = obj;

    m_stats.total_cells++;
    m_stats.alive_cells++;
    m_stats.bytes_allocated += sizeof(JsObject);

    // Collection stress: count down and raise a request at zero. The countdown
    // is armed again when a safe point serves the request, so a request that
    // nothing serves (native code allocating in a loop, say) does not stack up
    // a second one behind it.
    if (m_stress_enabled.load(std::memory_order_relaxed)) {
        if (m_stress_countdown > 0 && --m_stress_countdown == 0) {
            m_stress_pending.store(true, std::memory_order_relaxed);
        }
    } else if (m_auto_gc_enabled.load(std::memory_order_relaxed)) {
        // Automatic per-agent allocation threshold: once this agent allocates
        // `threshold` cells since its last collection, arm its safe-point flag.
        AgentAutoState& st = agent_auto_state_locked(t_agent);
        if (!st.pending && ++st.allocs_since_gc >= st.threshold) {
            st.pending = true;
            if (t_agent == 0) {
                m_main_auto_pending.store(true, std::memory_order_release);
            } else {
                const uint64_t bit = uint64_t(1) << (t_agent & 63);
                m_worker_pending_mask.fetch_or(bit, std::memory_order_release);
            }
        }
    }

    return obj;
}

void Heap::account_array_growth(uint32_t agent, size_t bytes) {
    account_spill(agent, bytes);
}

/// Storage that is not a cell: a property map's entries, a string's buffer.
/// It joins the same per-agent byte budget an array's places use (Phase 1091),
/// so a program whose garbage is all of that size is collected before the
/// process holds gigabytes of it.
void Heap::account_spill(uint32_t agent, size_t bytes) {
    if (bytes == 0) return;
    if (m_stress_enabled.load(std::memory_order_relaxed) ||
        !m_auto_gc_enabled.load(std::memory_order_relaxed)) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_stress_enabled.load(std::memory_order_relaxed) ||
        !m_auto_gc_enabled.load(std::memory_order_relaxed)) return;
    AgentAutoState& st = agent_auto_state_locked(agent);
    if (st.pending) return;
    const size_t remaining = st.byte_threshold - std::min(st.bytes_since_gc, st.byte_threshold);
    if (bytes < remaining) {
        st.bytes_since_gc += bytes;
        return;
    }
    st.bytes_since_gc = st.byte_threshold;
    st.pending = true;
    if (agent == 0) m_main_auto_pending.store(true, std::memory_order_release);
    else m_worker_pending_mask.fetch_or(uint64_t(1) << (agent & 63), std::memory_order_release);
}

namespace {
/// Spill bytes not yet handed to the heap. A property enters a map millions of
/// times in a run of a page, and each one is smaller than a cache line: taking
/// the heap's mutex for every entry cost 12 % of a loop of small objects, and
/// one for every kilobyte still cost 8 %, so the count is kept here and handed
/// over eight kilobytes at a time — a thousandth of the budget, which is far
/// finer than the moment a collection can be served at anyway.
thread_local size_t t_spill_pending = 0;
constexpr size_t kSpillBatchBytes = 8192;
}

void heap_account_spill(size_t bytes) {
    if (bytes == 0) return;
    t_spill_pending += bytes;
    if (t_spill_pending < kSpillBatchBytes) return;
    const size_t flush = t_spill_pending;
    t_spill_pending = 0;
    Heap& heap = Heap::default_heap();
    if (!heap.auto_gc_enabled()) return;
    heap.account_spill(t_agent, flush);
}

Heap::AgentAutoState& Heap::agent_auto_state_locked(uint32_t agent) {
    if (agent == 0) return m_main_agent_auto;
    auto [it, inserted] = m_worker_agent_auto.try_emplace(agent);
    if (inserted) {
        it->second.threshold = m_auto_min_threshold.load(std::memory_order_relaxed);
    }
    return it->second;
}

Heap::AgentAutoState* Heap::find_agent_auto_state_locked(uint32_t agent) {
    if (agent == 0) return &m_main_agent_auto;
    auto it = m_worker_agent_auto.find(agent);
    return it != m_worker_agent_auto.end() ? &it->second : nullptr;
}

void Heap::clear_auto_pending_locked(uint32_t agent, AgentAutoState& st) {
    st.pending = false;
    if (agent == 0) {
        m_main_auto_pending.store(false, std::memory_order_relaxed);
        return;
    }
    const uint32_t slot = agent & 63;
    for (const auto& [other_agent, other_state] : m_worker_agent_auto) {
        if (other_state.pending && (other_agent & 63) == slot) {
            return;
        }
    }
    m_worker_pending_mask.fetch_and(~(uint64_t(1) << slot), std::memory_order_relaxed);
}

void Heap::clear_all_auto_pending_locked() {
    m_main_agent_auto.pending = false;
    m_main_auto_pending.store(false, std::memory_order_relaxed);
    for (auto& [agent, st] : m_worker_agent_auto) {
        st.pending = false;
    }
    m_worker_pending_mask.store(0, std::memory_order_relaxed);
}

void Heap::reset_auto_gc_after_collect_locked(uint32_t agent, size_t agent_alive, size_t weighted_live_bytes) {
    AgentAutoState& st = agent_auto_state_locked(agent);
    if (st.pending) {
        clear_auto_pending_locked(agent, st);
    }
    st.allocs_since_gc = 0;
    st.bytes_since_gc = 0;
    // Every byte-triggered collection must mark the whole live agent, not
    // only its arrays. Weight the cell set too, so array churn beside many
    // frames or retained objects does not collect that set every 16 MiB.
    st.byte_threshold = std::max(kDefaultAutoGcMinBytes, weighted_live_bytes);
    const size_t min_threshold = m_auto_min_threshold.load(std::memory_order_relaxed);
    st.threshold = std::max(min_threshold, agent_alive);
}

void Heap::set_auto_gc_enabled(bool enabled) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_auto_gc_enabled.store(enabled, std::memory_order_release);
    if (!enabled) {
        clear_all_auto_pending_locked();
    }
}

void Heap::set_auto_gc_min_threshold(size_t min_cells) {
    std::lock_guard<std::mutex> lock(m_mutex);
    const size_t clamped = min_cells ? min_cells : 1;
    m_auto_min_threshold.store(clamped, std::memory_order_relaxed);
    m_main_agent_auto.threshold = clamped;
    m_main_agent_auto.allocs_since_gc = 0;
    m_main_agent_auto.bytes_since_gc = 0;
    for (auto& [agent, st] : m_worker_agent_auto) {
        st.threshold = clamped;
        st.allocs_since_gc = 0;
        st.bytes_since_gc = 0;
    }
    clear_all_auto_pending_locked();
}

uint64_t Heap::next_stress_random() {
    // splitmix64: the seed is the whole of the state, so a seed names one
    // sequence of collection points and nothing else does.
    uint64_t z = (m_stress_rng += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

void Heap::set_gc_stress(uint64_t seed, uint32_t interval) {
    std::lock_guard<std::mutex> lock(m_mutex);
    clear_all_auto_pending_locked();
    m_stress_enabled.store(true, std::memory_order_release);
    m_stress_rng = seed;
    m_stress_interval = interval ? interval : 1;
    m_stress_pending.store(false, std::memory_order_relaxed);
    m_stress_collections = 0;
    // The first request lands somewhere in the first interval rather than on
    // allocation zero, so a seed that starts collecting immediately is one a
    // seed can be chosen not to be.
    m_stress_countdown = 1 + static_cast<uint32_t>(next_stress_random() % m_stress_interval);
}

bool Heap::take_gc_stress_request() {
    if (m_stress_enabled.load(std::memory_order_relaxed)) {
        if (!m_stress_pending.exchange(false, std::memory_order_relaxed)) return false;
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stress_countdown = 1 + static_cast<uint32_t>(next_stress_random() % m_stress_interval);
        ++m_stress_collections;
        return true;
    }
    if (!m_auto_gc_enabled.load(std::memory_order_relaxed)) return false;
    const uint32_t agent = t_agent;
    if (agent == 0) {
        if (!m_main_auto_pending.load(std::memory_order_acquire)) return false;
    } else {
        const uint64_t bit = uint64_t(1) << (agent & 63);
        if ((m_worker_pending_mask.load(std::memory_order_acquire) & bit) == 0) return false;
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_stress_enabled.load(std::memory_order_relaxed) ||
        !m_auto_gc_enabled.load(std::memory_order_relaxed)) {
        return false;
    }
    AgentAutoState* st = find_agent_auto_state_locked(agent);
    if (!st || !st->pending) return false;
    clear_auto_pending_locked(agent, *st);
    st->allocs_since_gc = 0;
    st->bytes_since_gc = 0;
    m_auto_collections.fetch_add(1, std::memory_order_relaxed);
    return true;
}

void Heap::mark_value(const JsValue& val) {
    if (m_counting) {
        count_value(val);
        return;
    }
    if (val.object_val) {
        mark_object(val.object_val);
    }
    // A function keeps its own-property cell, if it has one, and the scopes
    // it closed over.
    if (JsObject* cell = val.payload_cell()) mark_object(cell);
    if (val.type == JsType::Function) {
        if (const auto* fd = val.function_data()) {
            if (fd->closure) mark_environment(fd->closure.get());
        }
    }
    // A native function keeps its properties in a shared table until it is
    // given a cell.
    if (const PropertyMap* map = val.loose_properties()) mark_property_map(map);
    // What the function's entry point captures is in the payload, not in the
    // cell, and so is a bound function's target: `count_value` counts both, so
    // the payload is owned from inside the heap and is no root, and the mark
    // pass is the only thing that keeps what they refer to alive. Without the
    // target here, an object that reaches a bound function only as its
    // prototype lost the bound `this` after a collection: the target's payload
    // was found owned and freed, while the live function went on reading it
    // (finding 212, `prototypes.dat`, "reachable only as a prototype").
    if (const std::vector<JsValue>* captured = val.payload_captured()) {
        for (const auto& kept : *captured) mark_value(kept);
    }
    if (const JsValue* target = val.payload_bound_target()) mark_value(*target);
}

void Heap::mark_shared_value(const std::shared_ptr<JsValue>& value) {
    if (value) mark_held_value(*value, value.use_count());
}

void Heap::mark_held_value(const JsValue& value, long holders) {
    if (m_counting) {
        // Counted only when this is the one holder: a second holder may be
        // native code, which would keep the value alive without us knowing.
        if (holders == 1) count_value(value);
        return;
    }
    mark_value(value);
}

// Counting pass: `val` is stored somewhere the collector can enumerate (a
// cell, a scope, a function's own property table), so every reference it
// holds is one the heap accounts for.
void Heap::count_value(const JsValue& val) {
    if (JsObject* cell = val.object_val) ++cell->gc_seen;

    const void* payload = val.payload_identity();
    if (!payload) return;
    auto [slot, fresh] = m_payloads.try_emplace(payload);
    PayloadInfo& info = slot->second;
    ++info.seen;
    if (!fresh) return;

    // First copy of this payload: note what the payload itself holds.
    info.owners = val.payload_owners();
    info.function = val.function_data();
    info.properties = val.payload_properties();
    info.cell = val.payload_cell();
    info.captured = val.payload_captured();
    info.bound_target = val.payload_bound_target();
    if (info.cell) ++info.cell->gc_seen;
    if (info.function) {
        if (info.function->closure) {
            auto scope = m_scopes.find(info.function->closure.get());
            if (scope != m_scopes.end()) ++scope->second.seen;
        }
    }
    // What the function's entry point captures is stored in the payload, not
    // in the callable, so it is one more reference the heap accounts for. A
    // value kept only inside the std::function would leave the payload looking
    // held from outside, and it would be rooted for ever; see Extra::captured.
    if (val.payload_captured()) {
        for (const auto& kept : *val.payload_captured()) count_value(kept);
    }
    // A bound function's target, for the same reason: it lives in the payload
    // rather than in the callable, and it is a reference the heap accounts for.
    if (const JsValue* target = val.payload_bound_target()) count_value(*target);
    if (info.properties) m_count_maps.push_back(info.properties);
}

// A payload native code holds a copy of: what it refers to is alive.
void Heap::mark_payload(const PayloadInfo& info) {
    if (info.cell) mark_object(info.cell);
    if (info.function) {
        if (info.function->closure) mark_environment(info.function->closure.get());
    }
    if (info.captured) {
        for (const auto& kept : *info.captured) mark_value(kept);
    }
    if (info.bound_target) mark_value(*info.bound_target);
    if (info.properties) mark_property_map(info.properties);
}

void Heap::mark_property_map(const PropertyMap* map) {
    if (m_counting) return;     // counted through the payload that owns it
    if (!map || map->empty()) return;
    if (std::find(m_visited_maps.begin(), m_visited_maps.end(), map) != m_visited_maps.end()) return;
    m_visited_maps.push_back(map);
    m_gray_maps.push_back(map);
}

void Heap::mark_environment(void* env) {
    if (m_counting) return;     // counted through the payload that closes over it
    if (!env || !g_environment_tracer.enter) return;
    if (g_environment_tracer.enter(env, m_epoch)) m_gray_environments.push_back(env);
}

void Heap::count_environment(void* env, size_t refs) {
    if (!m_counting || !env || refs == 0) return;
    auto scope = m_scopes.find(env);
    if (scope != m_scopes.end()) scope->second.seen += static_cast<long>(refs);
}

void Heap::mark_object(HeapObject* obj) {
    // A prototype link is a plain pointer, not a handle: nothing to count.
    if (m_counting) return;
    if (!obj || obj->is_marked) return;
    obj->is_marked = true;
    // Another agent's cell is kept, but never looked into: its owner may be
    // changing it on another thread right now.
    if (obj->agent != m_collecting_agent) return;
    m_gray_stack.push_back(obj);
}

/// Runs the gray work list to exhaustion. Returns true when a cell was
/// actually traced, which is what the ephemeron drain uses to tell a pass
/// that found something from one that did not.
bool Heap::drain_gray() {
    bool progress = false;
    while (!m_gray_stack.empty() || !m_gray_environments.empty() || !m_gray_maps.empty()) {
        if (!m_gray_stack.empty()) {
            HeapObject* obj = m_gray_stack.back();
            m_gray_stack.pop_back();
            obj->trace(*this);
            progress = true;
        } else if (!m_gray_environments.empty()) {
            void* env = m_gray_environments.back();
            m_gray_environments.pop_back();
            // Walk outwards; a scope already seen in this collection ends the walk.
            while (env) {
                void* parent = g_environment_tracer.trace(*this, env);
                env = (parent && g_environment_tracer.enter(parent, m_epoch)) ? parent : nullptr;
                progress = true;
            }
        } else {
            const PropertyMap* map = m_gray_maps.back();
            m_gray_maps.pop_back();
            for (const auto& entry : *map) {
                mark_value(entry.second);
                if (entry.setter) mark_value(*entry.setter);
            }
            progress = true;
        }
    }
    return progress;
}

/// Marks `value` and answers true when it was not already marked. A function
/// counts as newly marked when its own cell or its closure was.
bool Heap::mark_value_reporting(const JsValue& value) {
    bool was_new = false;
    if (value.object_val) was_new |= !value.object_val->is_marked;
    if (const JsObject* own = value.payload_cell()) was_new |= !own->is_marked;
    // Any function may have something to mark without having a cell: a bound
    // function's target and `this`, what a native one captures, a closure.
    if (!was_new && !value.is_function()) return false;
    mark_value(value);
    return was_new;
}

bool Heap::first_visit(const void* storage) {
    return m_visited_storage.insert(storage).second;
}

/// True when `value` is reachable in the pass that has just run: a live cell
/// carrying the mark, or a function keeping its own cell. An unmarked cell is
/// not reachable even when a stale handle count keeps its memory alive -- the
/// count is a memory question, the mark is the reach question, and a weak key
/// is asked the second (Phase 931).
bool Heap::is_marked_reachable(const JsValue& value) const {
    // Native and bound functions as much as script ones: a weak target is
    // given its cell when it is stored (ensure_weak_identity, finding 1371).
    if (const JsObject* own = value.payload_cell()) {
        if (own->is_marked) return true;
    }
    if (value.object_val) return value.object_val->is_marked;
    // A symbol is not a cell: its identity is the shared extra block that
    // carries its description, and a weak-keyed entry must follow the
    // symbol's own lifetime, or a key the script still holds would have its
    // entry dropped (Phase 931, suite 914's GC block). Nothing marks a
    // symbol, so asking whether one is reachable is asking whether it still
    // exists -- true for every symbol a table can name.
    if (value.type == JsType::Symbol) return true;
    // Anything else reaches nothing. A WeakMap refuses a primitive key, so
    // this answer only decides entries a broken table could not have made.
    return false;
}

Heap::WeakEntryDropper Heap::s_weak_entry_dropper{};

void Heap::set_weak_entry_dropper(WeakEntryDropper dropper) {
    s_weak_entry_dropper = dropper;
}

void Heap::mark_ephemeron(const JsValue& key, const JsValue& value, void* owner) {
    // The count pass is not a mark: an entry is storage a native holder may
    // keep alive, and must not be counted as a reference (Phase 931).
    if (m_counting) return;
    m_ephemerons.push_back(Ephemeron{key, value, owner});
}

void Heap::for_each_cell(const std::function<void(const JsObject&)>& visit) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const HeapObject* cell = m_head; cell; cell = cell->next_cell) {
        visit(*static_cast<const JsObject*>(cell));
    }
}

void Heap::register_root(JsValue* val) {
    if (val) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_registered_roots.push_back(val);
    }
}

void Heap::unregister_root(JsValue* val) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto it = m_registered_roots.begin(); it != m_registered_roots.end(); ++it) {
        if (*it == val) {
            m_registered_roots.erase(it);
            break;
        }
    }
}

void Heap::add_root_provider(const void* owner, RootProvider provider) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& entry : m_root_providers) {
        if (entry.owner == owner) {
            entry.provider = std::move(provider);
            return;
        }
    }
    m_root_providers.push_back({owner, std::move(provider)});
}

void Heap::remove_root_provider(const void* owner) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_root_providers.erase(
        std::remove_if(m_root_providers.begin(), m_root_providers.end(),
                       [owner](const RootProviderEntry& e) { return e.owner == owner; }),
        m_root_providers.end());
}

// Called with m_mutex already held by collect_garbage, so this must not lock.
void Heap::collect_roots(std::vector<JsValue*>& roots) const {
    for (const auto& entry : m_root_providers) {
        if (entry.provider) entry.provider(roots);
    }
}

// How a collection decides what is alive
// ------------------------------------
//
// Three kinds of things refer to each other: cells (objects), scopes (the
// variables of a function call or block) and payloads (what the copies of one
// function value share: its closure, its property cell). Each knows how many
// references to it exist in total: a cell counts its handles (CellRef), a
// scope and a payload are reference-counted by shared_ptr.
//
// Some of those references are stored where the collector can enumerate them:
// in a cell's properties, in a scope's bindings, in a payload. The rest are
// everywhere else: C++ locals of the interpreter, std::function captures of
// timers and DOM listeners, promise reactions, the native stack of a suspended
// generator. The collector never tries to find the second kind. It counts the
// first kind and compares with the total. Whatever has more references than
// the heap can account for is being held from outside, and is a root.
//
// From the roots it marks as usual. What is left unmarked is referenced only
// by other unmarked things: garbage, including cycles that run through
// closures. Unmarked scopes are emptied and unmarked cells freed.
//
// Two rules keep this sound:
//   - A reference is counted only if whatever stores it is itself subject to
//     this collection and cannot be kept alive behind the collector's back.
//     Storage that native code may co-own (a promise's reactions, a shared
//     property table) is left uncounted, which makes its contents roots.
//   - Every stored reference is counted at most once.
// Counting too little only keeps garbage alive. Counting too much would free
// live objects, so anything that looks over-counted is treated as a root.
GCStats Heap::collect_garbage(const std::vector<JsValue*>& roots) {
    const uint32_t collecting_agent = t_agent;
    std::vector<HeapObject*> garbage;
    std::vector<void*> dead_scopes;
    std::unordered_map<void*, ScopeInfo> scopes;
    // The weak entries of this pass. One of them can be the last owner of a
    // function whose captures run destructors, so they go with the lock off.
    std::vector<Ephemeron> settled;
    size_t agent_alive = 0;
    size_t weighted_live_bytes = 0;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stats.collections_count++;
        m_epoch = g_epoch.fetch_add(1) + 1;
        m_collecting_agent = collecting_agent;
        m_gray_stack.clear();
        m_gray_environments.clear();
        m_gray_maps.clear();
        m_visited_maps.clear();
        m_visited_storage.clear();
        m_payloads.clear();
        m_scopes.clear();
        m_count_maps.clear();

        // Scopes belong to the interpreter's heap. A separately constructed
        // Heap (unit tests) collects cells only and treats scopes as outside.
        const bool with_scopes = this == &default_heap() && g_environment_tracer.snapshot;
        if (with_scopes) {
            std::vector<std::shared_ptr<void>> alive_scopes;
            g_environment_tracer.snapshot(m_collecting_agent, alive_scopes);
            m_scopes.reserve(alive_scopes.size());
            for (auto& scope : alive_scopes) {
                void* key = scope.get();
                m_scopes[key].hold = std::move(scope);
            }
        }

        // 1. Count the references stored inside the heap.
        for (HeapObject* cell = m_head; cell; cell = cell->next_cell) {
            cell->gc_seen = 0;
            cell->is_marked = false;
        }
        m_counting = true;
        for (HeapObject* cell = m_head; cell; cell = cell->next_cell) {
            if (cell->agent == m_collecting_agent) cell->trace(*this);
        }
        for (auto& [scope, info] : m_scopes) {
            void* parent = g_environment_tracer.trace(*this, scope);
            if (!parent) continue;
            auto found = m_scopes.find(parent);
            if (found != m_scopes.end()) ++found->second.seen;
        }
        while (!m_count_maps.empty()) {
            const PropertyMap* map = m_count_maps.back();
            m_count_maps.pop_back();
            for (const auto& entry : *map) {
                count_value(entry.second);
                if (entry.setter) mark_shared_value(entry.setter);
            }
        }
        m_counting = false;
        m_visited_storage.clear();

        // 2. Roots: whatever is referenced from outside the heap.
        for (HeapObject* cell = m_head; cell; cell = cell->next_cell) {
            if (cell->agent != m_collecting_agent) {
                cell->is_marked = true;         // not ours to judge
            } else if (cell->handle_count != cell->gc_seen) {
                mark_object(cell);
            }
        }
        for (const auto& [payload, info] : m_payloads) {
            if (info.owners != info.seen) mark_payload(info);
        }
        for (const auto& [scope, info] : m_scopes) {
            // One owner is the snapshot's own.
            if (info.hold.use_count() - 1 != info.seen) mark_environment(scope);
        }
        // Roots handed over explicitly are marked as well.
        std::vector<JsValue*> all_roots = roots;
        collect_roots(all_roots);
        for (const auto* root : all_roots) {
            if (root) mark_value(*root);
        }
        for (const auto* root : m_registered_roots) {
            if (root) mark_value(*root);
        }

        // 3. Mark everything reachable from the roots.
        drain_gray();
        m_visited_storage.clear();

        // 3b. Drain the ephemerons (Phase 931). A weak collection's value is
        //     reachable only when its key is. Each pass marks the values whose
        //     keys are already marked and then finishes the ordinary drain,
        //     because that value may reach a cell whose trace reports another
        //     entry. A pass that marked nothing ends the loop; a pass always
        //     either marks a cell or leaves the next pass with nothing to do,
        //     so this terminates.
        m_draining_ephemerons = true;
        bool marked_in_pass = true;
        while (marked_in_pass) {
            marked_in_pass = false;
            for (auto& entry : m_ephemerons) {
                if (entry.done) continue;
                if (!is_marked_reachable(entry.key)) continue;
                entry.done = true;
                // Only a cell newly marked by the value counts: mark_value is
                // idempotent, so asking the cell first is what tells us.
                marked_in_pass |= mark_value_reporting(entry.value);
            }
            marked_in_pass |= drain_gray();
        }
        // A key nothing reached takes its whole entry with it, which is the
        // only way the collection's storage shrinks (Phase 931).
        if (s_weak_entry_dropper.drop) {
            for (const auto& entry : m_ephemerons) {
                if (is_marked_reachable(entry.key)) continue;
                s_weak_entry_dropper.drop(entry.owner, entry.key);
            }
        }
        settled.swap(m_ephemerons);
        m_draining_ephemerons = false;

        // 4. Take the garbage off the cell list and note the dead scopes. Both
        //    are torn down below, once the heap is unlocked.
        HeapObject** link = &m_head;
        size_t alive = 0;
        while (*link) {
            HeapObject* cell = *link;
            if (cell->is_marked) {
                cell->is_marked = false;
                link = &cell->next_cell;
                ++alive;
                if (cell->agent == collecting_agent) {
                    ++agent_alive;
                    const JsObject* object = static_cast<JsObject*>(cell);
                    // Array-marked cells are counted too, at a smaller
                    // empirical weight than cells that can trace a realm.
                    const size_t weight = object->is_array ? kAutoGcArrayCellWeightBytes : kAutoGcCellWeightBytes;
                    const size_t storage = estimated_live_array_storage(*object);
                    const size_t room = std::numeric_limits<size_t>::max() - weighted_live_bytes;
                    if (weight > room || storage > room - weight)
                        weighted_live_bytes = std::numeric_limits<size_t>::max();
                    else
                        weighted_live_bytes += weight + storage;
                }
            } else {
                *link = cell->next_cell;
                cell->next_cell = nullptr;
                garbage.push_back(cell);
            }
        }
        for (const auto& [scope, info] : m_scopes) {
            if (!g_environment_tracer.reached(scope, m_epoch)) dead_scopes.push_back(scope);
        }
        scopes = std::move(m_scopes);
        m_scopes.clear();
        m_payloads.clear();

        m_stats.alive_cells = alive;
        m_stats.total_cells = alive;
        m_stats.bytes_allocated = alive * sizeof(JsObject);
    }

    // 5. Tear the garbage down. Dropping what a cell or scope holds can run
    //    arbitrary destructors (a DOM node, a worker, a suspended function's
    //    thread), and those may call back into the heap, so the lock is not
    //    held here. Every garbage cell stays allocated, and every dead scope
    //    stays alive, until all of them are empty: they refer to each other.
    settled.clear();
    for (void* scope : dead_scopes) g_environment_tracer.clear(scope);
    for (HeapObject* cell : garbage) cell->release_contents();
    scopes.clear();

    size_t collected = 0;
    std::vector<HeapObject*> survivors;
    for (HeapObject* cell : garbage) {
        if (cell->handle_count == 0) {
            delete cell;
            ++collected;
        } else {
            // Something still holds a handle to this cell. Freeing it would
            // leave that handle dangling, so it goes back on the list, empty.
            survivors.push_back(cell);
        }
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    for (HeapObject* cell : survivors) {
        cell->next_cell = m_head;
        m_head = cell;
        m_stats.alive_cells++;
        m_stats.total_cells++;
        if (cell->agent == collecting_agent) ++agent_alive;
    }
    m_stats.bytes_allocated = m_stats.alive_cells * sizeof(JsObject);
    m_stats.collected_cells += collected;
    reset_auto_gc_after_collect_locked(collecting_agent, agent_alive, weighted_live_bytes);
    return m_stats;
}

} // namespace litebird
