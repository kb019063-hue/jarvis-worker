// The Streams Standard: ReadableStream (with byte streams and BYOB readers),
// WritableStream, TransformStream and the two queuing strategies.
//
// The abstract operations of the standard are functions here, under short
// names; a comment names the operation where the short name does not say it.
// Three rules hold throughout the file:
//
//   - A stream, reader, writer, controller, tee and pipe is a script object
//     whose state is its JsExotic. States point at one another through
//     JsValues that `trace` reports, never through captured closures, so the
//     collector sees every cycle a stream makes.
//   - A reaction to a promise names the objects it needs in `keep`, and gets
//     them back as its first argument (see `upon`). A closure that captured
//     them instead would be a root nobody can see into.
//   - Functions take their JsValues by value. Most of them end by clearing a
//     slot, and a reference into that slot would be gone when it is next used.

#include "litebird/js/Streams.hpp"

#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/js/TypedArray.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <type_traits>

namespace litebird {
namespace dom {

namespace {

using V = JsValue;

// ---------------------------------------------------------------------------
// Promises
// ---------------------------------------------------------------------------

V new_promise() { return Promise::create_promise_instance(std::make_shared<PromiseData>()); }

void resolve(const V& promise, V value) { Promise::resolve(Promise::state_of(promise), std::move(value)); }
void reject(const V& promise, V reason) { Promise::reject(Promise::state_of(promise), std::move(reason)); }
bool is_pending(const V& promise) { return Promise::state_of(promise)->state == PromiseState::Pending; }
/// "Set promise.[[PromiseIsHandled]] to true": its rejection is not reported.
void set_handled(const V& promise) { Promise::state_of(promise)->handled = true; }

/// "A promise resolved with": always a new promise, also for a promise.
V resolved(V value = V()) {
    V promise = new_promise();
    resolve(promise, std::move(value));
    return promise;
}
V rejected(V reason) {
    V promise = new_promise();
    reject(promise, std::move(reason));
    return promise;
}

V type_error(const std::string& message) { return js_make_error(JsErrorKind::TypeError, message); }

using Kept = std::vector<JsValue>;

/// Reactions and microtasks run in whichever realm the loop was in; the
/// objects they make belong to the realm that asked.
struct RealmScope {
    JsIntrinsics* previous;
    explicit RealmScope(Realm& realm) : previous(&JsIntrinsics::get()) {
        if (realm.intrinsics) JsIntrinsics::set_current(realm.intrinsics);
    }
    ~RealmScope() { JsIntrinsics::set_current(previous); }
    RealmScope(const RealmScope&) = delete;
    RealmScope& operator=(const RealmScope&) = delete;
};

/// PerformPromiseThen without a derived promise: `fn(kept, rejected, value)`.
template <typename Fn> void upon(const V& promise, std::initializer_list<V> keep, Fn fn) {
    Realm* realm = &current_realm();
    JsRootSet roots = js_roots(keep);
    Promise::subscribe(Promise::state_of(promise),
                       [realm, roots, fn](bool failed, const V& value) {
                           if (!realm->alive) return;
                           RealmScope scope(*realm);
                           fn(*roots, failed, value);
                       },
                       roots);
}

/// The same with the derived promise: `fn` answers its value or throws its
/// reason.
template <typename Fn> V transform(const V& promise, std::initializer_list<V> keep, Fn fn) {
    V derived = new_promise();
    Realm* realm = &current_realm();
    JsRootSet roots = js_roots(keep);
    roots->push_back(derived);
    Promise::subscribe(Promise::state_of(promise),
                       [realm, roots, fn](bool failed, const V& value) {
                           if (!realm->alive) return;
                           RealmScope scope(*realm);
                           V result;
                           V thrown;
                           const bool ok = js_capture_throw([&] { result = fn(*roots, failed, value); }, thrown);
                           if (ok) resolve(roots->back(), result);
                           else reject(roots->back(), thrown);
                       },
                       roots);
    return derived;
}

/// `promise.then(() => undefined)`: the outcome without the value.
V without_value(const V& promise) {
    return transform(promise, {}, [](Kept&, bool failed, const V& value) {
        if (failed) js_throw(value);
        return V();
    });
}

template <typename Fn> void microtask(Fn fn) {
    Realm* realm = &current_realm();
    // What `fn` captured is a handle the collector cannot account for, which
    // roots it until the microtask has run.
    EventLoop::default_loop().post_microtask([realm, fn]() {
        if (!realm->alive) return;
        RealmScope scope(*realm);
        fn();
    });
}

/// Calls a script's algorithm whose answer is Promise<T>: a throw is a
/// rejection.
V call_promise(const V& fn, const V& self, const std::vector<V>& args) {
    V result;
    V thrown;
    if (!js_capture_throw([&] { result = js_call(fn, self, args); }, thrown)) return rejected(thrown);
    return resolved(result);
}

// ---------------------------------------------------------------------------
// Web IDL conversions
// ---------------------------------------------------------------------------

/// The state of an object made here, when its kind is known.
template <typename T> T& st(const V& value) { return static_cast<T&>(*value.object_val->exotic); }

template <typename T> T& brand(const V& value, const char* iface) {
    T* state = state_of<T>(value);
    if (!state) throw_illegal_invocation(iface);
    return *state;
}

void require_dictionary(const V& value, const char* what) {
    if (!value.is_nullish() && !value.is_object_like())
        js_throw_type_error(std::string(what) + " is not an object.");
}

/// A callback member of a dictionary: undefined when it is not there.
V callback_member(const V& dict, const char* name) {
    V fn = member(dict, name);
    if (!fn.is_undefined() && !fn.is_function()) js_throw_type_error(std::string("'") + name + "' is not a function.");
    return fn;
}

/// [EnforceRange] unsigned long long.
double enforce_range(const V& value, const char* what) {
    const double number = js_to_number(value);
    if (!std::isfinite(number)) js_throw_type_error(std::string(what) + " is not a finite number.");
    const double whole = std::trunc(number);
    if (whole < 0 || whole > 9007199254740991.0)
        js_throw_type_error(std::string(what) + " is outside the range of an unsigned long long.");
    return whole + 0.0;
}

V iter_result(V value, bool done) {
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = JsIntrinsics::get().object_proto;
    V result = V::make_object(cell);
    result.define_property("value", std::move(value), PropertyMap::Default);
    result.define_property("done", V::make_boolean(done), PropertyMap::Default);
    return result;
}

struct Strategy {
    std::optional<double> high_water_mark;
    V size;
};

Strategy to_strategy(const V& value) {
    require_dictionary(value, "The queuing strategy");
    Strategy strategy;
    const V mark = member(value, "highWaterMark");
    if (!mark.is_undefined()) strategy.high_water_mark = js_to_number(mark);
    strategy.size = callback_member(value, "size");
    return strategy;
}

double extract_high_water_mark(const Strategy& strategy, double fallback) {
    if (!strategy.high_water_mark) return fallback;
    const double mark = *strategy.high_water_mark;
    if (std::isnan(mark) || mark < 0) js_throw_range_error("The highWaterMark must be a non-negative number.");
    return mark;
}

// ---------------------------------------------------------------------------
// Queue-with-sizes
// ---------------------------------------------------------------------------

struct SizedQueue {
    struct Entry {
        V value;
        double size;
        bool close{false};      // the writable stream's close sentinel
    };
    std::deque<Entry> entries;
    double total{0};

    bool empty() const { return entries.empty(); }
    void enqueue(V value, double size) {
        if (!(size >= 0) || std::isinf(size))
            js_throw_range_error("The size of a chunk must be a finite, non-negative number.");
        entries.push_back({std::move(value), size});
        total += size;
    }
    V dequeue() {
        Entry entry = std::move(entries.front());
        entries.pop_front();
        total -= entry.size;
        if (total < 0) total = 0;       // rounding
        return entry.value;
    }
    void reset() {
        entries.clear();
        total = 0;
    }
    void trace(Heap& heap) {
        for (auto& entry : entries) heap.mark_value(entry.value);
    }
};

double chunk_size(const V& size, const V& chunk) {
    return size.is_undefined() ? 1 : js_to_number(js_call(size, V(), {chunk}));
}

// ===========================================================================
// Readable streams: the types
// ===========================================================================

/// What waits for a chunk: a `read()` promise, a tee, a pipe. `close`'s chunk
/// is undefined except for a BYOB read, which gets its buffer back.
struct ReadRequest {
    virtual ~ReadRequest() = default;
    virtual void chunk(V chunk) = 0;
    virtual void close(V chunk) = 0;
    virtual void error(V reason) = 0;
    virtual void trace(Heap&) {}
};
using Request = std::shared_ptr<ReadRequest>;

struct SourceAlgorithms {
    virtual ~SourceAlgorithms() = default;
    virtual V start(const V& controller) { (void)controller; return V(); }
    virtual V pull(const V& controller) = 0;
    virtual V cancel(const V& reason) = 0;
    virtual void trace(Heap&) {}
};
using Source = std::shared_ptr<SourceAlgorithms>;

/// Storage two cells may share is reported once per pass.
template <typename T> void trace_shared(Heap& heap, const std::shared_ptr<T>& shared) {
    if (shared && heap.first_visit(shared.get())) shared->trace(heap);
}

enum class RState { Readable, Closed, Errored };

struct ReadableState final : JsExotic {
    Realm* realm = &current_realm();  // the one it was made in, whose objects its methods answer
    RState state{RState::Readable};
    bool disturbed{false};
    V controller;
    V reader;
    V stored_error;
    void trace(Heap& heap) override {
        heap.mark_value(controller);
        heap.mark_value(reader);
        heap.mark_value(stored_error);
    }
};

struct ReaderBase : JsExotic {
    V stream;
    V closed;
    std::deque<Request> requests;
    void trace(Heap& heap) override {
        heap.mark_value(stream);
        heap.mark_value(closed);
        for (auto& request : requests) trace_shared(heap, request);
    }
};
struct DefaultReader final : ReaderBase {};
struct ByobReader final : ReaderBase {};

struct ReadableController : JsExotic {
    V stream;
    Source source;          // null once the algorithms are cleared
    double high_water_mark{0};
    bool started{false};
    bool close_requested{false};
    bool pulling{false};
    bool pull_again{false};

    virtual V cancel_steps(V reason) = 0;
    virtual void pull_steps(V self, Request request) = 0;
    virtual void release_steps() {}
    void trace(Heap& heap) override {
        heap.mark_value(stream);
        trace_shared(heap, source);
    }
};

struct DefaultController final : ReadableController {
    SizedQueue queue;
    V size;                 // undefined: every chunk counts 1
    V cancel_steps(V reason) override;
    void pull_steps(V self, Request request) override;
    void trace(Heap& heap) override {
        ReadableController::trace(heap);
        queue.trace(heap);
        heap.mark_value(size);
    }
};

enum class ReaderKind { Default, Byob, None };

constexpr int kDataView = -1;
constexpr int kUint8 = 1;       // the index of Uint8Array (see BufferViewInfo::element_type)

struct PullInto {
    V buffer;
    std::size_t buffer_length{0};
    std::size_t offset{0};
    std::size_t length{0};
    std::size_t filled{0};
    std::size_t minimum_fill{1};
    std::size_t element_size{1};
    int view_type{kUint8};
    ReaderKind reader{ReaderKind::None};
};

struct ByteController final : ReadableController {
    struct Chunk {
        V buffer;
        std::size_t offset;
        std::size_t length;
    };
    std::deque<Chunk> queue;
    std::size_t total{0};
    std::deque<PullInto> pending;
    double auto_allocate{0};            // 0: not asked for
    V byob_request;
    V cancel_steps(V reason) override;
    void pull_steps(V self, Request request) override;
    void release_steps() override {
        if (pending.empty()) return;
        pending.front().reader = ReaderKind::None;
        pending.resize(1);
    }
    void trace(Heap& heap) override {
        ReadableController::trace(heap);
        for (auto& chunk : queue) heap.mark_value(chunk.buffer);
        for (auto& into : pending) heap.mark_value(into.buffer);
        heap.mark_value(byob_request);
    }
};

struct ByobRequest final : JsExotic {
    V controller;
    V view = V::make_null();
    void trace(Heap& heap) override {
        heap.mark_value(controller);
        heap.mark_value(view);
    }
};

bool has_default_reader(const V& stream) {
    return state_of<DefaultReader>(st<ReadableState>(stream).reader) != nullptr;
}
bool has_byob_reader(const V& stream) {
    return state_of<ByobReader>(st<ReadableState>(stream).reader) != nullptr;
}
std::size_t waiting_reads(const V& stream) {
    const V& reader = st<ReadableState>(stream).reader;
    return reader.is_undefined() ? 0 : st<ReaderBase>(reader).requests.size();
}
bool is_locked(const V& stream) { return !st<ReadableState>(stream).reader.is_undefined(); }

// ---------------------------------------------------------------------------
// ReadableStream operations
// ---------------------------------------------------------------------------

void rs_error(V stream, V reason) {
    ReadableState& s = st<ReadableState>(stream);
    s.state = RState::Errored;
    s.stored_error = reason;
    const V reader = s.reader;
    if (reader.is_undefined()) return;
    ReaderBase& r = st<ReaderBase>(reader);
    reject(r.closed, reason);
    set_handled(r.closed);
    auto requests = std::move(r.requests);
    r.requests.clear();
    for (auto& request : requests) request->error(reason);
}

void rs_close(V stream) {
    ReadableState& s = st<ReadableState>(stream);
    s.state = RState::Closed;
    const V reader = s.reader;
    if (reader.is_undefined()) return;
    ReaderBase& r = st<ReaderBase>(reader);
    resolve(r.closed, V());
    if (!state_of<DefaultReader>(reader)) return;
    auto requests = std::move(r.requests);
    r.requests.clear();
    for (auto& request : requests) request->close(V());
}

/// ReadableStreamFulfillReadRequest and …FulfillReadIntoRequest.
void fulfill_read(V stream, V chunk, bool done) {
    const V reader = st<ReadableState>(stream).reader;
    auto& requests = st<ReaderBase>(reader).requests;
    const Request request = std::move(requests.front());
    requests.pop_front();
    if (done) request->close(std::move(chunk));
    else request->chunk(std::move(chunk));
}

V rs_cancel(V stream, V reason) {
    ReadableState& s = st<ReadableState>(stream);
    s.disturbed = true;
    if (s.state == RState::Closed) return resolved();
    if (s.state == RState::Errored) return rejected(s.stored_error);
    rs_close(stream);
    const V reader = s.reader;
    if (state_of<ByobReader>(reader)) {
        auto requests = std::move(st<ReaderBase>(reader).requests);
        st<ReaderBase>(reader).requests.clear();
        for (auto& request : requests) request->close(V());
    }
    const V controller = s.controller;
    return without_value(st<ReadableController>(controller).cancel_steps(reason));
}

// --- Readers ---------------------------------------------------------------

void reader_initialize(V reader, V stream) {
    ReadableState& s = st<ReadableState>(stream);
    if (!s.reader.is_undefined())
        js_throw_type_error("This stream has already been locked for exclusive reading by another reader");
    if (state_of<ByobReader>(reader) && !state_of<ByteController>(s.controller))
        js_throw_type_error("Cannot construct a ReadableStreamBYOBReader for a stream not constructed with a byte source");
    ReaderBase& r = st<ReaderBase>(reader);
    r.stream = stream;
    s.reader = reader;
    if (s.state == RState::Readable) {
        r.closed = new_promise();
    } else if (s.state == RState::Closed) {
        r.closed = resolved();
    } else {
        r.closed = rejected(s.stored_error);
        set_handled(r.closed);
    }
}

V acquire_default_reader(V stream) {
    V reader = current_realm().make("ReadableStreamDefaultReader", std::make_shared<DefaultReader>());
    reader_initialize(reader, stream);
    return reader;
}
V acquire_byob_reader(V stream) {
    V reader = current_realm().make("ReadableStreamBYOBReader", std::make_shared<ByobReader>());
    reader_initialize(reader, stream);
    return reader;
}

/// ReadableStreamDefaultReaderRelease and ReadableStreamBYOBReaderRelease.
void reader_release(V reader) {
    ReaderBase& r = st<ReaderBase>(reader);
    const V stream = r.stream;
    ReadableState& s = st<ReadableState>(stream);
    const V reason = type_error("Reader was released and can no longer be used to monitor the stream's closedness");
    if (s.state == RState::Readable) reject(r.closed, reason);
    else r.closed = rejected(reason);
    set_handled(r.closed);
    st<ReadableController>(s.controller).release_steps();
    s.reader = V();
    r.stream = V();
    if (r.requests.empty()) return;
    const V lost = type_error("Reader was released");
    auto requests = std::move(r.requests);
    r.requests.clear();
    for (auto& request : requests) request->error(lost);
}

void default_reader_read(V reader, Request request) {
    const V stream = st<ReaderBase>(reader).stream;
    ReadableState& s = st<ReadableState>(stream);
    s.disturbed = true;
    if (s.state == RState::Closed) return request->close(V());
    if (s.state == RState::Errored) return request->error(s.stored_error);
    const V controller = s.controller;
    st<ReadableController>(controller).pull_steps(controller, std::move(request));
}

V reader_cancel(V reader, V reason) { return rs_cancel(st<ReaderBase>(reader).stream, reason); }

struct PromiseRequest final : ReadRequest {
    V promise;
    explicit PromiseRequest(V p) : promise(std::move(p)) {}
    void chunk(V chunk) override { resolve(promise, iter_result(std::move(chunk), false)); }
    void close(V chunk) override { resolve(promise, iter_result(std::move(chunk), true)); }
    void error(V reason) override { reject(promise, std::move(reason)); }
    void trace(Heap& heap) override { heap.mark_value(promise); }
};

// --- What the two controllers share ----------------------------------------

double queued_size(const V& controller) {
    if (const DefaultController* c = state_of<DefaultController>(controller)) return c->queue.total;
    return static_cast<double>(st<ByteController>(controller).total);
}

/// Null for an errored stream.
std::optional<double> desired_size(const V& controller) {
    ReadableController& c = st<ReadableController>(controller);
    const RState state = st<ReadableState>(c.stream).state;
    if (state == RState::Errored) return std::nullopt;
    if (state == RState::Closed) return 0.0;
    return c.high_water_mark - queued_size(controller);
}

bool can_close_or_enqueue(const V& controller) {
    ReadableController& c = st<ReadableController>(controller);
    return !c.close_requested && st<ReadableState>(c.stream).state == RState::Readable;
}

/// The byte controller counts BYOB reads too, and only a byte stream has any.
bool should_pull(const V& controller) {
    ReadableController& c = st<ReadableController>(controller);
    if (!can_close_or_enqueue(controller) || !c.started) return false;
    return waiting_reads(c.stream) > 0 || *desired_size(controller) > 0;
}

void controller_error(V controller, V reason);

void pull_if_needed(V controller) {
    if (!should_pull(controller)) return;
    ReadableController& c = st<ReadableController>(controller);
    if (c.pulling) {
        c.pull_again = true;
        return;
    }
    c.pulling = true;
    const Source source = c.source;
    upon(source->pull(controller), {controller}, [](Kept& kept, bool failed, const V& value) {
        if (failed) return controller_error(kept[0], value);
        ReadableController& c = st<ReadableController>(kept[0]);
        c.pulling = false;
        if (c.pull_again) {
            c.pull_again = false;
            pull_if_needed(kept[0]);
        }
    });
}

/// SetUpReadable…StreamController, from the point where both do the same.
void start_controller(V stream, V controller, Source source, double high_water_mark) {
    ReadableController& c = st<ReadableController>(controller);
    c.stream = stream;
    c.source = source;
    c.high_water_mark = high_water_mark;
    st<ReadableState>(stream).controller = controller;
    const V result = source->start(controller);
    upon(resolved(result), {controller}, [](Kept& kept, bool failed, const V& value) {
        if (failed) return controller_error(kept[0], value);
        st<ReadableController>(kept[0]).started = true;
        pull_if_needed(kept[0]);
    });
}

// --- ReadableStreamDefaultController ---------------------------------------

void clear_algorithms(DefaultController& c) {
    c.source.reset();
    c.size = V();
}

void default_error(V controller, V reason) {
    DefaultController& c = st<DefaultController>(controller);
    if (st<ReadableState>(c.stream).state != RState::Readable) return;
    c.queue.reset();
    clear_algorithms(c);
    rs_error(c.stream, reason);
}

void default_close(V controller) {
    if (!can_close_or_enqueue(controller)) return;
    DefaultController& c = st<DefaultController>(controller);
    c.close_requested = true;
    if (c.queue.empty()) {
        clear_algorithms(c);
        rs_close(c.stream);
    }
}

void default_enqueue(V controller, V chunk) {
    if (!can_close_or_enqueue(controller)) return;
    DefaultController& c = st<DefaultController>(controller);
    if (waiting_reads(c.stream) > 0) {
        fulfill_read(c.stream, chunk, false);
    } else {
        V thrown;
        const V size = c.size;
        if (!js_capture_throw([&] { c.queue.enqueue(chunk, chunk_size(size, chunk)); }, thrown)) {
            default_error(controller, thrown);
            js_throw(thrown);
        }
    }
    pull_if_needed(controller);
}

V DefaultController::cancel_steps(V reason) {
    queue.reset();
    // None when a transform stream was terminated with chunks still queued.
    const Source algorithms = source;
    const V result = algorithms ? algorithms->cancel(reason) : resolved();
    clear_algorithms(*this);
    return result;
}

void DefaultController::pull_steps(V self, Request request) {
    if (queue.empty()) {
        st<ReaderBase>(st<ReadableState>(stream).reader).requests.push_back(std::move(request));
        return pull_if_needed(self);
    }
    V chunk = queue.dequeue();
    if (close_requested && queue.empty()) {
        clear_algorithms(*this);
        rs_close(stream);
    } else {
        pull_if_needed(self);
    }
    request->chunk(std::move(chunk));
}

void set_up_default_controller(V stream, V controller, Source source, double high_water_mark, V size) {
    st<DefaultController>(controller).size = std::move(size);
    start_controller(stream, controller, std::move(source), high_water_mark);
}

V create_readable_stream(Source source, double high_water_mark = 1, V size = V()) {
    Realm& realm = current_realm();
    V stream = realm.make("ReadableStream", std::make_shared<ReadableState>());
    V controller = realm.make("ReadableStreamDefaultController", std::make_shared<DefaultController>());
    set_up_default_controller(stream, controller, std::move(source), high_water_mark, std::move(size));
    return stream;
}

// ---------------------------------------------------------------------------
// Byte streams
// ---------------------------------------------------------------------------

V make_view(int type, const V& buffer, std::size_t offset, std::size_t bytes) {
    return type == kDataView ? data_view_over(buffer, offset, bytes)
                             : typed_array_view_over(type, buffer, offset, bytes, false);
}

std::size_t element_size_of(int type) {
    static constexpr std::size_t kSizes[kTypedArrayElementTypeCount] = {1, 1, 1, 2, 2, 4, 4, 4, 8, 8, 8};
    return type == kDataView ? 1 : kSizes[type];
}

struct ViewInfo {
    V buffer;
    std::size_t buffer_length{0};
    std::size_t offset{0};
    std::size_t length{0};
    int type{kUint8};
};

void require_view(const V& value) {
    if (!is_buffer_source(value) || value_is_array_buffer(value))
        js_throw_type_error("The value is not of type 'ArrayBufferView'.");
}

/// An ArrayBufferView whose buffer is attached: a TypeError otherwise.
ViewInfo view_info(const V& value) {
    require_view(value);
    BufferViewInfo info;
    if (!buffer_view_info(value, info)) js_throw_type_error("The view's ArrayBuffer is detached.");
    ViewInfo out;
    out.buffer = info.buffer;
    out.offset = info.byte_offset;
    out.length = info.byte_length;
    out.type = info.kind == 3 ? kDataView : info.element_type;
    BufferViewInfo buffer;
    if (buffer_view_info(info.buffer, buffer)) out.buffer_length = buffer.byte_length;
    return out;
}

/// TransferArrayBuffer: a detached or undetachable buffer is a TypeError.
V transfer(const V& buffer) {
    V out;
    if (!array_buffer_is_transferable(buffer) || !array_buffer_transfer(buffer, out))
        js_throw_type_error("The ArrayBuffer is detached or cannot be transferred.");
    return out;
}

std::string read_bytes(const V& buffer, std::size_t offset, std::size_t length) {
    std::string bytes;
    if (length > 0) typed_array_bytes(make_view(kUint8, buffer, offset, length), bytes);
    return bytes;
}

void byte_reset(ByteController& c) {
    c.queue.clear();
    c.total = 0;
}

void byte_invalidate_request(ByteController& c) {
    if (c.byob_request.is_undefined()) return;
    ByobRequest& request = st<ByobRequest>(c.byob_request);
    request.controller = V();
    request.view = V::make_null();
    c.byob_request = V();
}

void byte_error(V controller, V reason) {
    ByteController& c = st<ByteController>(controller);
    if (st<ReadableState>(c.stream).state != RState::Readable) return;
    byte_invalidate_request(c);
    c.pending.clear();
    byte_reset(c);
    c.source.reset();
    rs_error(c.stream, reason);
}

void controller_error(V controller, V reason) {
    if (state_of<DefaultController>(controller)) default_error(std::move(controller), std::move(reason));
    else byte_error(std::move(controller), std::move(reason));
}

void byte_close(V controller) {
    if (!can_close_or_enqueue(controller)) return;
    ByteController& c = st<ByteController>(controller);
    if (c.total > 0) {
        c.close_requested = true;
        return;
    }
    if (!c.pending.empty() && c.pending.front().filled % c.pending.front().element_size != 0) {
        const V reason = type_error("Insufficient bytes to fill elements in the given buffer");
        byte_error(controller, reason);
        js_throw(reason);
    }
    c.source.reset();
    rs_close(c.stream);
}

void byte_enqueue_chunk(ByteController& c, V buffer, std::size_t offset, std::size_t length) {
    c.queue.push_back({std::move(buffer), offset, length});
    c.total += length;
}

void byte_enqueue_clone(V controller, V buffer, std::size_t offset, std::size_t length) {
    V clone;
    V thrown;
    if (!js_capture_throw([&] { clone = array_buffer_from_bytes(read_bytes(buffer, offset, length)); }, thrown)) {
        byte_error(controller, thrown);
        js_throw(thrown);
    }
    byte_enqueue_chunk(st<ByteController>(controller), clone, 0, length);
}

/// ConvertPullIntoDescriptor.
V byte_filled_view(const PullInto& into) {
    return make_view(into.view_type, transfer(into.buffer), into.offset, into.filled);
}

void byte_commit(const V& stream, const PullInto& into) {
    const bool done = st<ReadableState>(stream).state == RState::Closed;
    fulfill_read(stream, byte_filled_view(into), done);
}
void byte_commit_all(const V& stream, const std::vector<PullInto>& filled) {
    for (const auto& into : filled) byte_commit(stream, into);
}

PullInto byte_shift(ByteController& c) {
    PullInto first = std::move(c.pending.front());
    c.pending.pop_front();
    return first;
}

/// EnqueueDetachedPullIntoToQueue, for a pull-into whose reader is gone.
void byte_requeue_first(V controller) {
    ByteController& c = st<ByteController>(controller);
    const PullInto first = c.pending.front();
    if (first.filled > 0) byte_enqueue_clone(controller, first.buffer, first.offset, first.filled);
    byte_shift(c);
}

/// FillPullIntoDescriptorFromQueue: true when `into` has what it asked for.
bool byte_fill_from_queue(ByteController& c, PullInto& into) {
    const std::size_t most = std::min(c.total, into.length - into.filled);
    const std::size_t most_filled = into.filled + most;
    const std::size_t aligned = most_filled - most_filled % into.element_size;
    const bool ready = aligned >= into.minimum_fill;
    std::size_t remaining = ready ? aligned - into.filled : most;
    std::string bytes;
    while (bytes.size() < remaining) {
        ByteController::Chunk& head = c.queue.front();
        const std::size_t count = std::min(remaining - bytes.size(), head.length);
        bytes += read_bytes(head.buffer, head.offset, count);
        if (head.length == count) {
            c.queue.pop_front();
        } else {
            head.offset += count;
            head.length -= count;
        }
    }
    if (!bytes.empty()) {
        typed_array_write(make_view(kUint8, into.buffer, into.offset + into.filled, bytes.size()),
                          reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
    }
    c.total -= remaining;
    into.filled += remaining;
    return ready;
}

/// ProcessPullIntoDescriptorsUsingQueue: what became ready, in order. The
/// caller commits them once its own state is settled.
std::vector<PullInto> byte_fill_pending(ByteController& c) {
    std::vector<PullInto> filled;
    while (!c.pending.empty() && c.total > 0) {
        if (byte_fill_from_queue(c, c.pending.front())) filled.push_back(byte_shift(c));
    }
    return filled;
}

void byte_queue_drained(V controller) {
    ByteController& c = st<ByteController>(controller);
    if (c.total == 0 && c.close_requested) {
        c.source.reset();
        rs_close(c.stream);
    } else {
        pull_if_needed(controller);
    }
}

void byte_fill_request_from_queue(V controller, Request request) {
    ByteController& c = st<ByteController>(controller);
    const ByteController::Chunk head = c.queue.front();
    c.queue.pop_front();
    c.total -= head.length;
    byte_queue_drained(controller);
    request->chunk(make_view(kUint8, head.buffer, head.offset, head.length));
}

void byte_enqueue(V controller, V chunk) {
    if (!can_close_or_enqueue(controller)) return;
    ByteController& c = st<ByteController>(controller);
    const V stream = c.stream;
    const ViewInfo view = view_info(chunk);
    const V buffer = transfer(view.buffer);
    if (!c.pending.empty()) {
        // The buffer of a request the source did not answer, and took away.
        const V moved = transfer(c.pending.front().buffer);
        byte_invalidate_request(c);
        c.pending.front().buffer = moved;
        if (c.pending.front().reader == ReaderKind::None) byte_requeue_first(controller);
    }
    if (has_default_reader(stream)) {
        // ProcessReadRequestsUsingQueue
        const V reader = st<ReadableState>(stream).reader;
        auto& requests = st<ReaderBase>(reader).requests;
        while (!requests.empty() && c.total > 0) {
            const Request request = std::move(requests.front());
            requests.pop_front();
            byte_fill_request_from_queue(controller, request);
        }
        if (requests.empty()) {
            byte_enqueue_chunk(c, buffer, view.offset, view.length);
        } else {
            if (!c.pending.empty()) byte_shift(c);
            fulfill_read(stream, make_view(kUint8, buffer, view.offset, view.length), false);
        }
    } else {
        byte_enqueue_chunk(c, buffer, view.offset, view.length);
        if (has_byob_reader(stream)) byte_commit_all(stream, byte_fill_pending(c));
    }
    pull_if_needed(controller);
}

/// ReadableByteStreamControllerGetBYOBRequest: null when nothing asks.
V byte_get_request(V controller) {
    ByteController& c = st<ByteController>(controller);
    if (c.byob_request.is_undefined() && !c.pending.empty()) {
        const PullInto& first = c.pending.front();
        auto state = std::make_shared<ByobRequest>();
        state->controller = controller;
        state->view = make_view(kUint8, first.buffer, first.offset + first.filled, first.length - first.filled);
        c.byob_request = current_realm().make("ReadableStreamBYOBRequest", state);
    }
    return c.byob_request.is_undefined() ? V::make_null() : c.byob_request;
}

void byte_respond_closed(V controller) {
    ByteController& c = st<ByteController>(controller);
    const V stream = c.stream;
    if (c.pending.front().reader == ReaderKind::None) byte_shift(c);
    if (!has_byob_reader(stream)) return;
    std::vector<PullInto> filled;
    const std::size_t count = waiting_reads(stream);
    while (filled.size() < count && !c.pending.empty()) filled.push_back(byte_shift(c));
    byte_commit_all(stream, filled);
}

void byte_respond_readable(V controller, std::size_t written) {
    ByteController& c = st<ByteController>(controller);
    const V stream = c.stream;
    c.pending.front().filled += written;
    if (c.pending.front().reader == ReaderKind::None) {
        byte_requeue_first(controller);
        return byte_commit_all(stream, byte_fill_pending(c));
    }
    if (c.pending.front().filled < c.pending.front().minimum_fill) return;
    PullInto into = byte_shift(c);
    const std::size_t rest = into.filled % into.element_size;
    if (rest > 0) {
        byte_enqueue_clone(controller, into.buffer, into.offset + into.filled - rest, rest);
        into.filled -= rest;
    }
    const auto filled = byte_fill_pending(c);
    byte_commit(stream, into);
    byte_commit_all(stream, filled);
}

void byte_respond_internal(V controller, std::size_t written) {
    ByteController& c = st<ByteController>(controller);
    byte_invalidate_request(c);
    if (st<ReadableState>(c.stream).state == RState::Closed) byte_respond_closed(controller);
    else byte_respond_readable(controller, written);
    pull_if_needed(controller);
}

void byte_respond(V controller, double written) {
    ByteController& c = st<ByteController>(controller);
    PullInto& first = c.pending.front();
    if (st<ReadableState>(c.stream).state == RState::Closed) {
        if (written != 0) js_throw_type_error("bytesWritten must be 0 when calling respond() on a closed stream");
    } else {
        if (written == 0)
            js_throw_type_error("bytesWritten must be greater than 0 when calling respond() on a readable stream");
        if (static_cast<double>(first.filled) + written > static_cast<double>(first.length))
            js_throw_range_error("bytesWritten out of range");
    }
    first.buffer = transfer(first.buffer);
    byte_respond_internal(controller, static_cast<std::size_t>(written));
}

void byte_respond_with_view(V controller, V value) {
    ByteController& c = st<ByteController>(controller);
    const ViewInfo view = view_info(value);
    PullInto& first = c.pending.front();
    if (st<ReadableState>(c.stream).state == RState::Closed) {
        if (view.length != 0)
            js_throw_type_error("The view's length must be 0 when calling respondWithNewView() on a closed stream");
    } else if (view.length == 0) {
        js_throw_type_error("The view's length must be greater than 0 when calling respondWithNewView() on a readable stream");
    }
    if (first.offset + first.filled != view.offset)
        js_throw_range_error("The region specified by view does not match byobRequest");
    if (first.buffer_length != view.buffer_length)
        js_throw_range_error("The buffer of view has different capacity than byobRequest");
    if (first.filled + view.length > first.length)
        js_throw_range_error("The region specified by view is larger than byobRequest");
    first.buffer = transfer(view.buffer);
    byte_respond_internal(controller, view.length);
}

V ByteController::cancel_steps(V reason) {
    byte_invalidate_request(*this);
    pending.clear();
    byte_reset(*this);
    const Source algorithms = source;
    const V result = algorithms->cancel(reason);
    source.reset();
    return result;
}

void ByteController::pull_steps(V self, Request request) {
    if (total > 0) return byte_fill_request_from_queue(self, request);
    if (auto_allocate > 0) {
        PullInto into;
        V thrown;
        if (!js_capture_throw([&] {
                // The limit `new ArrayBuffer(n)` has, and its error.
                if (auto_allocate > 2147483648.0) js_throw_range_error("Array buffer allocation failed");
                into.buffer = array_buffer_from_bytes(std::string(static_cast<std::size_t>(auto_allocate), '\0'));
            }, thrown)) {
            return request->error(thrown);
        }
        into.buffer_length = into.length = static_cast<std::size_t>(auto_allocate);
        into.reader = ReaderKind::Default;
        pending.push_back(std::move(into));
    }
    st<ReaderBase>(st<ReadableState>(stream).reader).requests.push_back(std::move(request));
    pull_if_needed(self);
}

/// ReadableStreamBYOBReaderRead with ReadableByteStreamControllerPullInto, for
/// arguments that were checked.
void byob_reader_read(V reader, V value, std::size_t minimum, Request request) {
    const V stream = st<ReaderBase>(reader).stream;
    ReadableState& s = st<ReadableState>(stream);
    s.disturbed = true;
    if (s.state == RState::Errored) return request->error(s.stored_error);
    const V controller = s.controller;
    ByteController& c = st<ByteController>(controller);
    PullInto into;
    V thrown;
    if (!js_capture_throw([&] {
            const ViewInfo view = view_info(value);
            into.view_type = view.type;
            into.element_size = element_size_of(view.type);
            into.minimum_fill = minimum * into.element_size;
            into.offset = view.offset;
            into.length = view.length;
            into.buffer_length = view.buffer_length;
            into.reader = ReaderKind::Byob;
            into.buffer = transfer(view.buffer);
        }, thrown)) {
        return request->error(thrown);
    }
    auto& requests = st<ReaderBase>(reader).requests;
    if (!c.pending.empty()) {
        c.pending.push_back(std::move(into));
        requests.push_back(std::move(request));
        return;
    }
    if (s.state == RState::Closed) return request->close(make_view(into.view_type, into.buffer, into.offset, 0));
    if (c.total > 0) {
        if (byte_fill_from_queue(c, into)) {
            const V view = byte_filled_view(into);
            byte_queue_drained(controller);
            return request->chunk(view);
        }
        if (c.close_requested) {
            const V reason = type_error("Insufficient bytes to fill elements in the given buffer");
            byte_error(controller, reason);
            return request->error(reason);
        }
    }
    c.pending.push_back(std::move(into));
    requests.push_back(std::move(request));
    pull_if_needed(controller);
}

V create_byte_stream(Source source) {
    Realm& realm = current_realm();
    V stream = realm.make("ReadableStream", std::make_shared<ReadableState>());
    V controller = realm.make("ReadableByteStreamController", std::make_shared<ByteController>());
    start_controller(stream, controller, std::move(source), 0);
    return stream;
}

// ---------------------------------------------------------------------------
// tee()
// ---------------------------------------------------------------------------

/// An object only the engine sees, whose state others hold through it.
V hidden_object(std::shared_ptr<JsExotic> state) {
    JsObject* cell = Heap::default_heap().allocate_object();
    const V object = V::make_object(cell);
    cell->exotic = std::move(state);
    return object;
}

struct TeeState final : JsExotic {
    V stream, reader, cancel_promise;
    V branch[2], reason[2];
    bool canceled[2]{false, false};
    bool reading{false};
    bool again[2]{false, false};        // a default tee uses the first only
    void trace(Heap& heap) override {
        heap.mark_value(stream);
        heap.mark_value(reader);
        heap.mark_value(cancel_promise);
        for (int i = 0; i < 2; ++i) {
            heap.mark_value(branch[i]);
            heap.mark_value(reason[i]);
        }
    }
    V controller(int i) const { return st<ReadableState>(branch[i]).controller; }
    void finish() {
        if (!canceled[0] || !canceled[1]) resolve(cancel_promise, V());
    }
};

V tee_pull(V tee, int which);

struct TeeSource final : SourceAlgorithms {
    V tee;
    int which;
    TeeSource(V t, int w) : tee(std::move(t)), which(w) {}
    V pull(const V&) override { return tee_pull(tee, which); }
    V cancel(const V& reason) override {
        TeeState& t = st<TeeState>(tee);
        t.canceled[which] = true;
        t.reason[which] = reason;
        if (t.canceled[1 - which])
            resolve(t.cancel_promise, rs_cancel(t.stream, V::make_array({t.reason[0], t.reason[1]})));
        return t.cancel_promise;
    }
    void trace(Heap& heap) override { heap.mark_value(tee); }
};

struct TeeRequest final : ReadRequest {
    V tee;
    explicit TeeRequest(V t) : tee(std::move(t)) {}
    void chunk(V chunk) override {
        // Later than now: `closed` of the reader must be able to reject first.
        microtask([tee = tee, chunk]() {
            TeeState& t = st<TeeState>(tee);
            t.again[0] = false;
            for (int i = 0; i < 2; ++i) {
                if (!t.canceled[i]) default_enqueue(t.controller(i), chunk);
            }
            t.reading = false;
            if (t.again[0]) tee_pull(tee, 0);
        });
    }
    void close(V) override {
        TeeState& t = st<TeeState>(tee);
        t.reading = false;
        for (int i = 0; i < 2; ++i) {
            if (!t.canceled[i]) default_close(t.controller(i));
        }
        t.finish();
    }
    void error(V) override { st<TeeState>(tee).reading = false; }
    void trace(Heap& heap) override { heap.mark_value(tee); }
};

/// ReadableByteStreamTee's two kinds of read: `into` is the branch whose BYOB
/// request is being filled, or -1 for a read of the queue.
struct ByteTeeRequest final : ReadRequest {
    V tee;
    int into;
    ByteTeeRequest(V t, int i) : tee(std::move(t)), into(i) {}

    void chunk(V chunk) override {
        microtask([tee = tee, into = into, chunk]() {
            TeeState& t = st<TeeState>(tee);
            t.again[0] = t.again[1] = false;
            const int first = into < 0 ? 0 : into;
            const int second = 1 - first;
            // The branches must not share a buffer: one gets a copy, made
            // before the other takes the original away.
            V copy = chunk;
            if (into < 0 ? !t.canceled[0] && !t.canceled[1] : !t.canceled[second]) {
                V thrown;
                if (!js_capture_throw([&] {
                        const ViewInfo view = view_info(chunk);
                        copy = typed_array_from_bytes(read_bytes(view.buffer, view.offset, view.length));
                    }, thrown)) {
                    byte_error(t.controller(0), thrown);
                    byte_error(t.controller(1), thrown);
                    return resolve(t.cancel_promise, rs_cancel(t.stream, thrown));
                }
            }
            if (!t.canceled[first]) {
                if (into < 0) byte_enqueue(t.controller(first), chunk);
                else byte_respond_with_view(t.controller(first), chunk);
            }
            if (!t.canceled[second]) byte_enqueue(t.controller(second), copy);
            t.reading = false;
            if (t.again[0]) tee_pull(tee, 0);
            else if (t.again[1]) tee_pull(tee, 1);
        });
    }
    void close(V chunk) override {
        TeeState& t = st<TeeState>(tee);
        t.reading = false;
        for (int i = 0; i < 2; ++i) {
            if (!t.canceled[i]) byte_close(t.controller(i));
        }
        for (int i = 0; i < 2; ++i) {
            const V controller = t.controller(i);
            const bool waiting = !st<ByteController>(controller).pending.empty();
            if (into < 0) {
                if (waiting) byte_respond(controller, 0);
            } else if (!chunk.is_undefined() && !t.canceled[i]) {
                if (i == into) byte_respond_with_view(controller, chunk);
                else if (waiting) byte_respond(controller, 0);
            }
        }
        t.finish();
    }
    void error(V) override { st<TeeState>(tee).reading = false; }
    void trace(Heap& heap) override { heap.mark_value(tee); }
};

/// The branches fail when the stream does. A byte tee changes its reader; the
/// old one's `closed`, rejected by the release, says nothing.
void tee_forward_error(const V& tee) {
    const V reader = st<TeeState>(tee).reader;
    upon(st<ReaderBase>(reader).closed, {tee, reader}, [](Kept& kept, bool failed, const V& reason) {
        TeeState& t = st<TeeState>(kept[0]);
        if (!failed || t.reader.identity() != kept[1].identity()) return;
        controller_error(t.controller(0), reason);
        controller_error(t.controller(1), reason);
        t.finish();
    });
}

void tee_change_reader(const V& tee, bool byob) {
    TeeState& t = st<TeeState>(tee);
    if ((state_of<ByobReader>(t.reader) != nullptr) == byob) return;
    reader_release(t.reader);
    t.reader = byob ? acquire_byob_reader(t.stream) : acquire_default_reader(t.stream);
    tee_forward_error(tee);
}

V tee_pull(V tee, int which) {
    TeeState& t = st<TeeState>(tee);
    const bool bytes = state_of<ByteController>(t.controller(0)) != nullptr;
    if (t.reading) {
        t.again[bytes ? which : 0] = true;
        return resolved();
    }
    t.reading = true;
    if (!bytes) {
        default_reader_read(t.reader, std::make_shared<TeeRequest>(tee));
        return resolved();
    }
    const V request = byte_get_request(t.controller(which));
    if (request.is_object()) {
        const V view = st<ByobRequest>(request).view;
        tee_change_reader(tee, true);
        byob_reader_read(t.reader, view, 1, std::make_shared<ByteTeeRequest>(tee, which));
    } else {
        tee_change_reader(tee, false);
        default_reader_read(t.reader, std::make_shared<ByteTeeRequest>(tee, -1));
    }
    return resolved();
}

std::pair<V, V> rs_tee(V stream) {
    auto state = std::make_shared<TeeState>();
    state->stream = stream;
    state->reader = acquire_default_reader(stream);
    state->cancel_promise = new_promise();
    const V tee = hidden_object(state);
    const bool bytes = state_of<ByteController>(st<ReadableState>(stream).controller) != nullptr;
    for (int i = 0; i < 2; ++i) {
        const Source source = std::make_shared<TeeSource>(tee, i);
        state->branch[i] = bytes ? create_byte_stream(source) : create_readable_stream(source);
    }
    tee_forward_error(tee);
    return {state->branch[0], state->branch[1]};
}

// ---------------------------------------------------------------------------
// ReadableStream.from
// ---------------------------------------------------------------------------

struct IteratorSource final : SourceAlgorithms {
    V iterator, next;
    V pull(const V& controller) override {
        return transform(call_promise(next, iterator, {}), {controller}, [](Kept& kept, bool failed, const V& result) {
            if (failed) js_throw(result);
            if (!result.is_object_like())
                js_throw_type_error("The promise returned by the iterator.next() method must fulfill with an object");
            if (to_bool(result.get_property("done"))) default_close(kept[0]);
            else default_enqueue(kept[0], result.get_property("value"));
            return V();
        });
    }
    V cancel(const V& reason) override {
        V method;
        V thrown;
        if (!js_capture_throw([&] {
                method = iterator.get_property("return");
                if (!method.is_nullish() && !method.is_function()) js_throw_type_error("iterator.return is not a function");
            }, thrown)) {
            return rejected(thrown);
        }
        if (method.is_nullish()) return resolved();
        return transform(call_promise(method, iterator, {reason}), {}, [](Kept&, bool failed, const V& result) {
            if (failed) js_throw(result);
            if (!result.is_object_like())
                js_throw_type_error("The promise returned by the iterator.return() method must fulfill with an object");
            return V();
        });
    }
    void trace(Heap& heap) override {
        heap.mark_value(iterator);
        heap.mark_value(next);
    }
};

V readable_from(const V& iterable) {
    if (iterable.is_nullish()) js_throw_type_error("ReadableStream.from: the argument is not iterable");
    const auto method_of = [&](const char* key) {
        V method = iterable.get_property(key);
        if (method.is_nullish()) return V();
        if (!method.is_function()) js_throw_type_error("ReadableStream.from: the iterator method is not a function");
        return method;
    };
    auto source = std::make_shared<IteratorSource>();
    V method = method_of(kAsyncIteratorKey);
    const bool async = !method.is_undefined();
    if (!async) method = method_of(kIteratorKey);
    if (method.is_undefined()) js_throw_type_error("ReadableStream.from: the argument is not iterable");
    source->iterator = js_call(method, iterable, {});
    if (!source->iterator.is_object_like())
        js_throw_type_error("ReadableStream.from: the iterator method must return an object");
    if (!async) source->iterator = js_create_async_from_sync_iterator(source->iterator);
    source->next = source->iterator.get_property("next");
    return create_readable_stream(source, 0);
}

// ===========================================================================
// Writable streams
// ===========================================================================

struct SinkAlgorithms {
    virtual ~SinkAlgorithms() = default;
    virtual V start(const V& controller) { (void)controller; return V(); }
    virtual V write(const V& chunk, const V& controller) = 0;
    virtual V close() = 0;
    virtual V abort(const V& reason) = 0;
    virtual void trace(Heap&) {}
};
using Sink = std::shared_ptr<SinkAlgorithms>;

enum class WState { Writable, Erroring, Errored, Closed };

struct WritableState final : JsExotic {
    Realm* realm = &current_realm();
    WState state{WState::Writable};
    V stored_error, writer, controller;
    std::deque<V> write_requests;
    V in_flight_write, close_request, in_flight_close;      // promises; undefined for none
    V abort_promise, abort_reason;                          // the pending abort request
    bool was_already_erroring{false};
    bool backpressure{false};
    void trace(Heap& heap) override {
        for (const V* value : {&stored_error, &writer, &controller, &in_flight_write, &close_request, &in_flight_close,
                               &abort_promise, &abort_reason}) {
            heap.mark_value(*value);
        }
        for (auto& request : write_requests) heap.mark_value(request);
    }
    /// WritableStreamCloseQueuedOrInFlight.
    bool close_queued() const { return !close_request.is_undefined() || !in_flight_close.is_undefined(); }
    /// The pending abort's promise, which is no longer pending.
    V take_abort() {
        const V promise = abort_promise;
        abort_promise = V();
        abort_reason = V();
        return promise;
    }
};

struct WriterState final : JsExotic {
    V stream, closed, ready;
    void trace(Heap& heap) override {
        heap.mark_value(stream);
        heap.mark_value(closed);
        heap.mark_value(ready);
    }
};

struct WritableController final : JsExotic {
    V stream, signal, size;
    Sink sink;              // null once the algorithms are cleared
    SizedQueue queue;
    double high_water_mark{1};
    bool started{false};
    void trace(Heap& heap) override {
        heap.mark_value(stream);
        heap.mark_value(signal);
        heap.mark_value(size);
        queue.trace(heap);
        trace_shared(heap, sink);
    }
    void clear_algorithms() {
        sink.reset();
        size = V();
    }
    double desired_size() const { return high_water_mark - queue.total; }
};

void ws_reject_close_and_closed(V stream) {
    WritableState& s = st<WritableState>(stream);
    if (!s.close_request.is_undefined()) {
        reject(s.close_request, s.stored_error);
        s.close_request = V();
    }
    if (!s.writer.is_undefined()) {
        const V closed = st<WriterState>(s.writer).closed;
        reject(closed, s.stored_error);
        set_handled(closed);
    }
}

void ws_finish_erroring(V stream) {
    WritableState& s = st<WritableState>(stream);
    s.state = WState::Errored;
    const V controller = s.controller;
    WritableController& c = st<WritableController>(controller);
    c.queue.reset();
    for (const V& request : s.write_requests) reject(request, s.stored_error);
    s.write_requests.clear();
    if (s.abort_promise.is_undefined()) return ws_reject_close_and_closed(stream);
    const V reason = s.abort_reason;
    const V promise = s.take_abort();
    if (s.was_already_erroring) {
        reject(promise, s.stored_error);
        return ws_reject_close_and_closed(stream);
    }
    const Sink sink = c.sink;
    const V result = sink->abort(reason);
    c.clear_algorithms();
    upon(result, {stream, promise}, [](Kept& kept, bool failed, const V& value) {
        if (failed) reject(kept[1], value);
        else resolve(kept[1], V());
        ws_reject_close_and_closed(kept[0]);
    });
}

/// WritableStreamDefaultWriterEnsure{Ready,Closed}PromiseRejected.
void ensure_rejected(V& promise, const V& reason) {
    if (is_pending(promise)) reject(promise, reason);
    else promise = rejected(reason);
    set_handled(promise);
}

void ws_start_erroring(V stream, V reason) {
    WritableState& s = st<WritableState>(stream);
    s.state = WState::Erroring;
    s.stored_error = reason;
    if (!s.writer.is_undefined()) ensure_rejected(st<WriterState>(s.writer).ready, reason);
    if (s.in_flight_write.is_undefined() && s.in_flight_close.is_undefined() &&
        st<WritableController>(s.controller).started) {
        ws_finish_erroring(stream);
    }
}

void ws_deal_with_rejection(V stream, V reason) {
    if (st<WritableState>(stream).state == WState::Writable) ws_start_erroring(stream, reason);
    else ws_finish_erroring(stream);
}

/// WritableStreamUpdateBackpressure, with what the controller's queue says.
void ws_update_backpressure(V stream) {
    WritableState& s = st<WritableState>(stream);
    const bool backpressure = st<WritableController>(s.controller).desired_size() <= 0;
    if (!s.writer.is_undefined() && backpressure != s.backpressure) {
        WriterState& w = st<WriterState>(s.writer);
        if (backpressure) w.ready = new_promise();
        else resolve(w.ready, V());
    }
    s.backpressure = backpressure;
}

/// WritableStreamDefaultControllerErrorIfNeeded.
void ws_controller_error(V controller, V reason) {
    WritableController& c = st<WritableController>(controller);
    if (st<WritableState>(c.stream).state != WState::Writable) return;
    c.clear_algorithms();
    ws_start_erroring(c.stream, reason);
}

void ws_process_close(V controller) {
    WritableController& c = st<WritableController>(controller);
    WritableState& s = st<WritableState>(c.stream);
    s.in_flight_close = s.close_request;
    s.close_request = V();
    c.queue.dequeue();
    const Sink sink = c.sink;
    const V promise = sink->close();
    c.clear_algorithms();
    upon(promise, {c.stream}, [](Kept& kept, bool failed, const V& reason) {
        WritableState& s = st<WritableState>(kept[0]);
        const V close = s.in_flight_close;
        s.in_flight_close = V();
        if (failed) {
            reject(close, reason);
            if (!s.abort_promise.is_undefined()) reject(s.take_abort(), reason);
            return ws_deal_with_rejection(kept[0], reason);
        }
        resolve(close, V());
        if (s.state == WState::Erroring) {
            // The close was in time: what went wrong since does not matter.
            s.stored_error = V();
            if (!s.abort_promise.is_undefined()) resolve(s.take_abort(), V());
        }
        s.state = WState::Closed;
        if (!s.writer.is_undefined()) resolve(st<WriterState>(s.writer).closed, V());
    });
}

void ws_advance_queue(V controller);

void ws_process_write(V controller, V chunk) {
    WritableController& c = st<WritableController>(controller);
    WritableState& s = st<WritableState>(c.stream);
    s.in_flight_write = s.write_requests.front();
    s.write_requests.pop_front();
    const Sink sink = c.sink;
    upon(sink->write(chunk, controller), {controller}, [](Kept& kept, bool failed, const V& reason) {
        WritableController& c = st<WritableController>(kept[0]);
        const V stream = c.stream;
        WritableState& s = st<WritableState>(stream);
        const V write = s.in_flight_write;
        s.in_flight_write = V();
        if (failed) {
            if (s.state == WState::Writable) c.clear_algorithms();
            reject(write, reason);
            return ws_deal_with_rejection(stream, reason);
        }
        resolve(write, V());
        c.queue.dequeue();
        if (!s.close_queued() && s.state == WState::Writable) ws_update_backpressure(stream);
        ws_advance_queue(kept[0]);
    });
}

void ws_advance_queue(V controller) {
    WritableController& c = st<WritableController>(controller);
    WritableState& s = st<WritableState>(c.stream);
    if (!c.started || !s.in_flight_write.is_undefined()) return;
    if (s.state == WState::Erroring) return ws_finish_erroring(c.stream);
    if (c.queue.empty()) return;
    if (c.queue.entries.front().close) ws_process_close(controller);
    else ws_process_write(controller, c.queue.entries.front().value);
}

V ws_abort(V stream, V reason) {
    WritableState& s = st<WritableState>(stream);
    if (s.state == WState::Closed || s.state == WState::Errored) return resolved();
    abort_signal(current_realm(), st<WritableController>(s.controller).signal, reason);
    // A listener of the signal may have ended the stream.
    if (s.state == WState::Closed || s.state == WState::Errored) return resolved();
    if (!s.abort_promise.is_undefined()) return s.abort_promise;
    const bool erroring = s.state == WState::Erroring;
    const V promise = new_promise();
    s.abort_promise = promise;
    s.abort_reason = erroring ? V() : reason;
    s.was_already_erroring = erroring;
    if (!erroring) ws_start_erroring(stream, reason);
    return promise;
}

V ws_close(V stream) {
    WritableState& s = st<WritableState>(stream);
    if (s.state == WState::Closed || s.state == WState::Errored)
        return rejected(type_error("The stream is not in the writable state and cannot be closed"));
    const V promise = new_promise();
    s.close_request = promise;
    if (!s.writer.is_undefined() && s.backpressure && s.state == WState::Writable)
        resolve(st<WriterState>(s.writer).ready, V());
    st<WritableController>(s.controller).queue.entries.push_back({V(), 0, true});
    ws_advance_queue(s.controller);
    return promise;
}

void set_up_writable_controller(V stream, V controller, Sink sink, double high_water_mark, V size) {
    WritableController& c = st<WritableController>(controller);
    c.stream = stream;
    c.sink = sink;
    c.signal = new_abort_signal(current_realm());
    c.high_water_mark = high_water_mark;
    c.size = std::move(size);
    st<WritableState>(stream).controller = controller;
    ws_update_backpressure(stream);
    const V result = sink->start(controller);
    upon(resolved(result), {controller}, [](Kept& kept, bool failed, const V& reason) {
        WritableController& c = st<WritableController>(kept[0]);
        c.started = true;
        if (failed) ws_deal_with_rejection(c.stream, reason);
        else ws_advance_queue(kept[0]);
    });
}

V create_writable_stream(Sink sink, double high_water_mark, V size) {
    Realm& realm = current_realm();
    V stream = realm.make("WritableStream", std::make_shared<WritableState>());
    V controller = realm.make("WritableStreamDefaultController", std::make_shared<WritableController>());
    set_up_writable_controller(stream, controller, std::move(sink), high_water_mark, std::move(size));
    return stream;
}

// --- WritableStreamDefaultWriter -------------------------------------------

void writer_initialize(V writer, V stream) {
    WritableState& s = st<WritableState>(stream);
    if (!s.writer.is_undefined())
        js_throw_type_error("This stream has already been locked for exclusive writing by another writer");
    WriterState& w = st<WriterState>(writer);
    w.stream = stream;
    s.writer = writer;
    const bool failing = s.state == WState::Erroring || s.state == WState::Errored;
    if (failing) {
        w.ready = rejected(s.stored_error);
        set_handled(w.ready);
    } else {
        w.ready = s.state == WState::Writable && !s.close_queued() && s.backpressure ? new_promise() : resolved();
    }
    if (s.state == WState::Errored) {
        w.closed = rejected(s.stored_error);
        set_handled(w.closed);
    } else {
        w.closed = s.state == WState::Closed ? resolved() : new_promise();
    }
}

V acquire_writer(V stream) {
    V writer = current_realm().make("WritableStreamDefaultWriter", std::make_shared<WriterState>());
    writer_initialize(writer, stream);
    return writer;
}

void writer_release(V writer) {
    WriterState& w = st<WriterState>(writer);
    const V reason = type_error("Writer was released and can no longer be used to monitor the stream's closedness");
    ensure_rejected(w.ready, reason);
    ensure_rejected(w.closed, reason);
    st<WritableState>(w.stream).writer = V();
    w.stream = V();
}

V writer_write(V writer, V chunk) {
    WriterState& w = st<WriterState>(writer);
    const V stream = w.stream;
    WritableState& s = st<WritableState>(stream);
    const V controller = s.controller;
    WritableController& c = st<WritableController>(controller);
    double size = 1;
    V thrown;
    const V size_fn = c.size;
    if (!js_capture_throw([&] { size = chunk_size(size_fn, chunk); }, thrown)) {
        ws_controller_error(controller, thrown);
        size = 1;
    }
    // size() is script: it may have released the writer or ended the stream.
    if (w.stream.identity() != stream.identity())
        return rejected(type_error("Cannot write to a stream using a released writer"));
    if (s.state == WState::Errored) return rejected(s.stored_error);
    if (s.close_queued() || s.state == WState::Closed)
        return rejected(type_error("The stream is closing or closed and cannot be written to"));
    if (s.state == WState::Erroring) return rejected(s.stored_error);
    const V promise = new_promise();
    s.write_requests.push_back(promise);
    // WritableStreamDefaultControllerWrite
    if (!js_capture_throw([&] { c.queue.enqueue(chunk, size); }, thrown)) {
        ws_controller_error(controller, thrown);
        return promise;
    }
    ws_update_backpressure(stream);
    ws_advance_queue(controller);
    return promise;
}

// ---------------------------------------------------------------------------
// pipeTo
// ---------------------------------------------------------------------------

struct PipeOptions {
    bool prevent_abort{false}, prevent_cancel{false}, prevent_close{false};
    V signal;
};

PipeOptions to_pipe_options(const V& value) {
    require_dictionary(value, "The pipe options");
    PipeOptions options;
    options.prevent_abort = to_bool(member(value, "preventAbort"));
    options.prevent_cancel = to_bool(member(value, "preventCancel"));
    options.prevent_close = to_bool(member(value, "preventClose"));
    options.signal = member(value, "signal");
    bool aborted = false;
    if (!options.signal.is_undefined() && !on_abort(options.signal, nullptr, aborted))
        js_throw_type_error("The 'signal' member is not an AbortSignal.");
    return options;
}

/// What a pipe does before it ends.
enum class PipeAction { None, AbortDest, CancelSource, CloseDest, Signal };

struct PipeState final : JsExotic {
    V source, dest, reader, writer, promise, current_write, error;
    PipeOptions options;
    bool shutting_down{false};
    bool failed{false};             // the outcome, with `error`
    void trace(Heap& heap) override {
        for (const V* value : {&source, &dest, &reader, &writer, &promise, &current_write, &error, &options.signal})
            heap.mark_value(*value);
    }
};

void pipe_finalize(V pipe, bool failed, V error) {
    PipeState& p = st<PipeState>(pipe);
    writer_release(p.writer);
    reader_release(p.reader);
    if (failed) reject(p.promise, error);
    else resolve(p.promise, V());
}

/// `Promise.all` of two.
V both(const V& first, const V& second) {
    const V all = new_promise();
    auto left = std::make_shared<int>(2);
    for (const V& one : {first, second}) {
        upon(one, {all}, [left](Kept& kept, bool failed, const V& reason) {
            if (failed) reject(kept[0], reason);
            else if (--*left == 0) resolve(kept[0], V());
        });
    }
    return all;
}

V pipe_action(PipeState& p, PipeAction action) {
    WritableState& dest = st<WritableState>(p.dest);
    switch (action) {
        case PipeAction::None: break;
        case PipeAction::AbortDest: return ws_abort(p.dest, p.error);
        case PipeAction::CancelSource: return rs_cancel(p.source, p.error);
        case PipeAction::CloseDest:
            // WritableStreamDefaultWriterCloseWithErrorPropagation
            if (dest.close_queued() || dest.state == WState::Closed) return resolved();
            if (dest.state == WState::Errored) return rejected(dest.stored_error);
            return ws_close(p.dest);
        case PipeAction::Signal: {
            const V abort = p.options.prevent_abort || dest.state != WState::Writable
                ? resolved() : ws_abort(p.dest, p.error);
            const V cancel = p.options.prevent_cancel || st<ReadableState>(p.source).state != RState::Readable
                ? resolved() : rs_cancel(p.source, p.error);
            return both(abort, cancel);
        }
    }
    return resolved();
}

void pipe_finish(V pipe, PipeAction action) {
    PipeState& p = st<PipeState>(pipe);
    if (action == PipeAction::None) return pipe_finalize(pipe, p.failed, p.error);
    upon(pipe_action(p, action), {pipe}, [](Kept& kept, bool failed, const V& reason) {
        PipeState& p = st<PipeState>(kept[0]);
        if (failed) pipe_finalize(kept[0], true, reason);
        else pipe_finalize(kept[0], p.failed, p.error);
    });
}

/// Waits until the last write, and any that began meanwhile, has settled.
void pipe_wait_for_writes(V pipe, PipeAction action) {
    PipeState& p = st<PipeState>(pipe);
    upon(p.current_write, {pipe, p.current_write}, [action](Kept& kept, bool, const V&) {
        if (st<PipeState>(kept[0]).current_write.identity() != kept[1].identity()) pipe_wait_for_writes(kept[0], action);
        else pipe_finish(kept[0], action);
    });
}

void pipe_shutdown(V pipe, PipeAction action, bool failed, V error) {
    PipeState& p = st<PipeState>(pipe);
    if (p.shutting_down) return;
    p.shutting_down = true;
    p.failed = failed;
    p.error = error;
    const WritableState& dest = st<WritableState>(p.dest);
    if (dest.state == WState::Writable && !dest.close_queued()) pipe_wait_for_writes(pipe, action);
    else pipe_finish(pipe, action);
}

void pipe_step(V pipe);

struct PipeRequest final : ReadRequest {
    V pipe;
    explicit PipeRequest(V p) : pipe(std::move(p)) {}
    void chunk(V chunk) override {
        // Not inside whoever enqueued: the source's enqueue() must be over
        // before the sink hears of the chunk.
        microtask([pipe = pipe, chunk]() {
            PipeState& p = st<PipeState>(pipe);
            if (st<WriterState>(p.writer).stream.is_undefined()) return;       // the destination failed; lost
            p.current_write = transform(writer_write(p.writer, chunk), {}, [](Kept&, bool, const V&) { return V(); });
            pipe_step(pipe);
        });
    }
    void close(V) override {}       // `closed` of the reader says it
    void error(V) override {}
    void trace(Heap& heap) override { heap.mark_value(pipe); }
};

void pipe_step(V pipe) {
    PipeState& p = st<PipeState>(pipe);
    if (p.shutting_down) return;
    upon(st<WriterState>(p.writer).ready, {pipe}, [](Kept& kept, bool failed, const V&) {
        PipeState& p = st<PipeState>(kept[0]);
        if (failed || p.shutting_down) return;
        default_reader_read(p.reader, std::make_shared<PipeRequest>(kept[0]));
    });
}

void pipe_source_errored(V pipe, V error) {
    pipe_shutdown(pipe, st<PipeState>(pipe).options.prevent_abort ? PipeAction::None : PipeAction::AbortDest, true, error);
}
void pipe_dest_errored(V pipe, V error) {
    pipe_shutdown(pipe, st<PipeState>(pipe).options.prevent_cancel ? PipeAction::None : PipeAction::CancelSource, true, error);
}
void pipe_source_closed(V pipe) {
    pipe_shutdown(pipe, st<PipeState>(pipe).options.prevent_close ? PipeAction::None : PipeAction::CloseDest, false, V());
}

V rs_pipe_to(V source, V dest, PipeOptions options) {
    auto state = std::make_shared<PipeState>();
    PipeState& p = *state;
    p.source = source;
    p.dest = dest;
    p.options = std::move(options);
    p.reader = acquire_default_reader(source);
    p.writer = acquire_writer(dest);
    p.promise = new_promise();
    p.current_write = resolved();
    ReadableState& s = st<ReadableState>(source);
    WritableState& d = st<WritableState>(dest);
    s.disturbed = true;
    const V pipe = hidden_object(state);
    const V promise = p.promise;

    if (!p.options.signal.is_undefined()) {
        bool aborted = false;
        Realm* realm = &current_realm();
        JsObject* cell = pipe.object_val;
        // The signal may outlive the pipe, and must not keep it.
        on_abort(p.options.signal, [weak = std::weak_ptr<PipeState>(state), realm, cell]() {
            const auto alive = weak.lock();
            if (!alive || !realm->alive) return;
            RealmScope scope(*realm);
            pipe_shutdown(V::make_object(cell), PipeAction::Signal, true, abort_signal_reason(alive->options.signal));
        }, aborted);
        if (aborted) {
            pipe_shutdown(pipe, PipeAction::Signal, true, abort_signal_reason(p.options.signal));
            return promise;
        }
    }

    if (s.state == RState::Errored) pipe_source_errored(pipe, s.stored_error);
    if (d.state == WState::Errored) pipe_dest_errored(pipe, d.stored_error);
    if (s.state == RState::Closed) pipe_source_closed(pipe);
    if (d.close_queued() || d.state == WState::Closed)
        pipe_dest_errored(pipe, type_error("The destination writable stream closed before all data could be piped to it"));
    if (p.shutting_down) return promise;
    upon(st<ReaderBase>(p.reader).closed, {pipe}, [](Kept& kept, bool failed, const V& reason) {
        if (failed) pipe_source_errored(kept[0], reason);
        else pipe_source_closed(kept[0]);
    });
    upon(st<WriterState>(p.writer).closed, {pipe}, [](Kept& kept, bool failed, const V& reason) {
        if (failed) pipe_dest_errored(kept[0], reason);
    });
    pipe_step(pipe);
    return promise;
}

// ===========================================================================
// Transform streams
// ===========================================================================

struct TransformAlgorithms {
    virtual ~TransformAlgorithms() = default;
    virtual V run(const V& chunk, const V& controller) = 0;
    virtual V flush(const V& controller) = 0;
    virtual V cancel(const V& reason) = 0;
    virtual void trace(Heap&) {}
};

struct TransformState final : JsExotic {
    V readable, writable, controller, backpressure_change;
    bool backpressure{false};
    void trace(Heap& heap) override {
        heap.mark_value(readable);
        heap.mark_value(writable);
        heap.mark_value(controller);
        heap.mark_value(backpressure_change);
    }
    ReadableState& readable_state() const { return st<ReadableState>(readable); }
    WritableState& writable_state() const { return st<WritableState>(writable); }
};

struct TransformController final : JsExotic {
    V stream, finish;       // `finish`: the promise of a flush or cancel that began
    std::shared_ptr<TransformAlgorithms> algorithms;
    void trace(Heap& heap) override {
        heap.mark_value(stream);
        heap.mark_value(finish);
        trace_shared(heap, algorithms);
    }
};

void ts_set_backpressure(V stream, bool backpressure) {
    TransformState& t = st<TransformState>(stream);
    if (!t.backpressure_change.is_undefined()) resolve(t.backpressure_change, V());
    t.backpressure_change = new_promise();
    t.backpressure = backpressure;
}

/// TransformStreamErrorWritableAndUnblockWrite.
void ts_error_writable(V stream, V reason) {
    TransformState& t = st<TransformState>(stream);
    st<TransformController>(t.controller).algorithms.reset();
    ws_controller_error(t.writable_state().controller, reason);
    if (t.backpressure) ts_set_backpressure(stream, false);
}

void ts_error(V stream, V reason) {
    default_error(st<TransformState>(stream).readable_state().controller, reason);
    ts_error_writable(stream, reason);
}

void ts_enqueue(V controller, V chunk) {
    const V stream = st<TransformController>(controller).stream;
    TransformState& t = st<TransformState>(stream);
    const V readable = t.readable_state().controller;
    if (!can_close_or_enqueue(readable))
        js_throw_type_error("The readable side of the transform stream is not in a state that permits enqueue");
    V thrown;
    if (!js_capture_throw([&] { default_enqueue(readable, chunk); }, thrown)) {
        ts_error_writable(stream, thrown);
        js_throw(t.readable_state().stored_error);
    }
    if (should_pull(readable) == t.backpressure) ts_set_backpressure(stream, true);
}

V ts_perform_transform(V controller, V chunk) {
    const auto algorithms = st<TransformController>(controller).algorithms;
    if (!algorithms) return resolved();
    return transform(algorithms->run(chunk, controller), {controller}, [](Kept& kept, bool failed, const V& reason) {
        if (failed) {
            ts_error(st<TransformController>(kept[0]).stream, reason);
            js_throw(reason);
        }
        return V();
    });
}

/// Runs the transformer's last algorithm, once, and hands its outcome to
/// `end(stream, promise, why, failed, reason)`, which settles `promise`.
template <typename Run, typename End> V ts_finish(V stream, V why, Run run, End end) {
    const V controller = st<TransformState>(stream).controller;
    TransformController& c = st<TransformController>(controller);
    if (!c.finish.is_undefined()) return c.finish;
    const V finish = c.finish = new_promise();
    const auto algorithms = c.algorithms;
    const V result = algorithms ? run(*algorithms, controller) : resolved();
    c.algorithms.reset();
    upon(result, {stream, finish, why},
         [end](Kept& kept, bool failed, const V& reason) { end(kept[0], kept[1], kept[2], failed, reason); });
    return finish;
}

struct TransformSink final : SinkAlgorithms {
    V stream, start_promise;
    TransformSink(V s, V start) : stream(std::move(s)), start_promise(std::move(start)) {}
    V start(const V&) override { return start_promise; }
    V write(const V& chunk, const V&) override {
        TransformState& t = st<TransformState>(stream);
        if (!t.backpressure) return ts_perform_transform(t.controller, chunk);
        return transform(t.backpressure_change, {stream, chunk}, [](Kept& kept, bool failed, const V& reason) {
            if (failed) js_throw(reason);
            TransformState& t = st<TransformState>(kept[0]);
            const WritableState& w = t.writable_state();
            if (w.state == WState::Erroring) js_throw(w.stored_error);
            return ts_perform_transform(t.controller, kept[1]);
        });
    }
    V close() override {
        return ts_finish(stream, V(),
            [](TransformAlgorithms& algorithms, const V& controller) { return algorithms.flush(controller); },
            [](const V& stream, const V& finish, const V&, bool failed, const V& reason) {
                ReadableState& r = st<TransformState>(stream).readable_state();
                if (failed) {
                    default_error(r.controller, reason);
                    reject(finish, reason);
                } else if (r.state == RState::Errored) {
                    reject(finish, r.stored_error);
                } else {
                    default_close(r.controller);
                    resolve(finish, V());
                }
            });
    }
    V abort(const V& why) override {
        return ts_finish(stream, why,
            [&why](TransformAlgorithms& algorithms, const V&) { return algorithms.cancel(why); },
            [](const V& stream, const V& finish, const V& why, bool failed, const V& reason) {
                ReadableState& r = st<TransformState>(stream).readable_state();
                if (failed) {
                    default_error(r.controller, reason);
                    reject(finish, reason);
                } else if (r.state == RState::Errored) {
                    reject(finish, r.stored_error);
                } else {
                    default_error(r.controller, why);
                    resolve(finish, V());
                }
            });
    }
    void trace(Heap& heap) override {
        heap.mark_value(stream);
        heap.mark_value(start_promise);
    }
};

struct TransformSource final : SourceAlgorithms {
    V stream, start_promise;
    TransformSource(V s, V start) : stream(std::move(s)), start_promise(std::move(start)) {}
    V start(const V&) override { return start_promise; }
    V pull(const V&) override {
        ts_set_backpressure(stream, false);
        return st<TransformState>(stream).backpressure_change;
    }
    V cancel(const V& why) override {
        return ts_finish(stream, why,
            [&why](TransformAlgorithms& algorithms, const V&) { return algorithms.cancel(why); },
            [](const V& stream, const V& finish, const V& why, bool failed, const V& reason) {
                TransformState& t = st<TransformState>(stream);
                WritableState& w = t.writable_state();
                if (!failed && w.state == WState::Errored) return reject(finish, w.stored_error);
                ws_controller_error(w.controller, failed ? reason : why);
                if (t.backpressure) ts_set_backpressure(stream, false);
                if (failed) reject(finish, reason);
                else resolve(finish, V());
            });
    }
    void trace(Heap& heap) override {
        heap.mark_value(stream);
        heap.mark_value(start_promise);
    }
};

struct TransformSetup {
    double writable_mark{1}, readable_mark{0};
    V writable_size, readable_size;
};

/// InitializeTransformStream and the controller, which it answers. The two
/// sides start when `start_promise` fulfils.
V set_up_transform(V stream, V start_promise, TransformSetup setup, std::shared_ptr<TransformAlgorithms> algorithms) {
    TransformState& t = st<TransformState>(stream);
    auto state = std::make_shared<TransformController>();
    state->stream = stream;
    state->algorithms = std::move(algorithms);
    t.controller = current_realm().make("TransformStreamDefaultController", state);
    t.writable = create_writable_stream(std::make_shared<TransformSink>(stream, start_promise), setup.writable_mark,
                                        setup.writable_size);
    t.readable = create_readable_stream(std::make_shared<TransformSource>(stream, start_promise), setup.readable_mark,
                                        setup.readable_size);
    ts_set_backpressure(stream, true);
    return t.controller;
}

// ===========================================================================
// What a script passes: an underlying source, a sink, a transformer
// ===========================================================================

struct ScriptSource final : SourceAlgorithms {
    V object, start_fn, pull_fn, cancel_fn;
    V start(const V& controller) override {
        return start_fn.is_undefined() ? V() : js_call(start_fn, object, {controller});
    }
    V pull(const V& controller) override {
        return pull_fn.is_undefined() ? resolved() : call_promise(pull_fn, object, {controller});
    }
    V cancel(const V& reason) override {
        return cancel_fn.is_undefined() ? resolved() : call_promise(cancel_fn, object, {reason});
    }
    void trace(Heap& heap) override {
        for (const V* value : {&object, &start_fn, &pull_fn, &cancel_fn}) heap.mark_value(*value);
    }
};

struct ScriptSink final : SinkAlgorithms {
    V object, start_fn, write_fn, close_fn, abort_fn;
    V start(const V& controller) override {
        return start_fn.is_undefined() ? V() : js_call(start_fn, object, {controller});
    }
    V write(const V& chunk, const V& controller) override {
        return write_fn.is_undefined() ? resolved() : call_promise(write_fn, object, {chunk, controller});
    }
    V close() override { return close_fn.is_undefined() ? resolved() : call_promise(close_fn, object, {}); }
    V abort(const V& reason) override {
        return abort_fn.is_undefined() ? resolved() : call_promise(abort_fn, object, {reason});
    }
    void trace(Heap& heap) override {
        for (const V* value : {&object, &start_fn, &write_fn, &close_fn, &abort_fn}) heap.mark_value(*value);
    }
};

struct ScriptTransformer final : TransformAlgorithms {
    V object, transform_fn, flush_fn, cancel_fn;
    V run(const V& chunk, const V& controller) override {
        if (!transform_fn.is_undefined()) return call_promise(transform_fn, object, {chunk, controller});
        V thrown;
        if (!js_capture_throw([&] { ts_enqueue(controller, chunk); }, thrown)) return rejected(thrown);
        return resolved();
    }
    V flush(const V& controller) override {
        return flush_fn.is_undefined() ? resolved() : call_promise(flush_fn, object, {controller});
    }
    V cancel(const V& reason) override {
        return cancel_fn.is_undefined() ? resolved() : call_promise(cancel_fn, object, {reason});
    }
    void trace(Heap& heap) override {
        for (const V* value : {&object, &transform_fn, &flush_fn, &cancel_fn}) heap.mark_value(*value);
    }
};

struct NativeTransformer final : TransformAlgorithms {
    std::shared_ptr<NativeTransform> native;
    explicit NativeTransformer(std::shared_ptr<NativeTransform> n) : native(std::move(n)) {}
    template <typename Fn> V guarded(const V& controller, Fn fn) {
        V thrown;
        const NativeTransform::Emit emit = [&controller](const V& chunk) { ts_enqueue(controller, chunk); };
        if (!js_capture_throw([&] { fn(emit); }, thrown)) return rejected(thrown);
        return resolved();
    }
    V run(const V& chunk, const V& controller) override {
        return guarded(controller, [&](const NativeTransform::Emit& emit) { native->transform(chunk, emit); });
    }
    V flush(const V& controller) override {
        return guarded(controller, [&](const NativeTransform::Emit& emit) { native->flush(emit); });
    }
    V cancel(const V&) override { return resolved(); }
};

// ===========================================================================
// The interfaces
// ===========================================================================

/// `optional object`: undefined is absent, null is not an object.
void require_optional_object(const V& value, const char* what) {
    if (!value.is_undefined() && !value.is_object_like()) js_throw_type_error(std::string(what) + " is not an object.");
}

/// A method or attribute answering a promise: everything it throws is a
/// rejection, a wrong receiver included. `fn(self, args)`.
template <typename Fn> auto promise_function(Fn fn) {
    return [fn](Args args) -> V {
        const V self = JsValue::current_this();
        V result;
        V thrown;
        if (!js_capture_throw([&] { result = fn(self, args); }, thrown)) return rejected(thrown);
        return result;
    };
}
template <typename Fn> void promise_method(Iface& I, const char* name, int length, Fn fn) {
    I.method(name, length, [run = promise_function(fn)](Realm&, Args args) -> V { return run(args); });
}
template <typename Fn> void promise_getter(Iface& I, const char* name, Fn fn) {
    I.getter(name, [run = promise_function([fn](const V& self, Args) { return fn(self); })](Realm&) -> V { return run({}); });
}

V size_or_null(const std::optional<double>& size) { return size ? num(*size) : null(); }

/// `this`, checked to have the state `T`.
template <typename T> V this_object(const char* iface) {
    V self = JsValue::current_this();
    brand<T>(self, iface);
    return self;
}

// --- ReadableStream --------------------------------------------------------

V construct_readable(Realm& realm, const InterfaceDef&, Args args, const V* derived) {
    const V object = js_arg(args, 0);
    require_optional_object(object, "The underlying source");
    const Strategy strategy = to_strategy(js_arg(args, 1));
    // A dictionary's members are read in the order of their names.
    auto source = std::make_shared<ScriptSource>();
    source->object = object;
    const V auto_allocate = member(object, "autoAllocateChunkSize");
    const double allocate = auto_allocate.is_undefined() ? -1 : enforce_range(auto_allocate, "autoAllocateChunkSize");
    source->cancel_fn = callback_member(object, "cancel");
    source->pull_fn = callback_member(object, "pull");
    source->start_fn = callback_member(object, "start");
    const V type = member(object, "type");
    const bool bytes = !type.is_undefined();
    if (bytes && to_str(type) != "bytes") js_throw_type_error("The underlying source's type must be 'bytes' or absent.");

    const V stream = realm.make("ReadableStream", std::make_shared<ReadableState>(), derived);
    if (!bytes) {
        const double mark = extract_high_water_mark(strategy, 1);
        set_up_default_controller(stream,
                                  realm.make("ReadableStreamDefaultController", std::make_shared<DefaultController>()),
                                  source, mark, strategy.size);
        return stream;
    }
    if (!strategy.size.is_undefined()) js_throw_range_error("The strategy for a byte stream cannot have a size function");
    const double mark = extract_high_water_mark(strategy, 0);
    if (allocate == 0) js_throw_type_error("autoAllocateChunkSize must be greater than 0");
    auto state = std::make_shared<ByteController>();
    state->auto_allocate = std::max(allocate, 0.0);
    start_controller(stream, realm.make("ReadableByteStreamController", state), source, mark);
    return stream;
}

/// The state of a stream's async iterator (Web IDL, "default asynchronous
/// iterator object"): one step at a time, and `ongoing` is the last asked for.
struct IteratorState final : JsExotic {
    V reader, ongoing;
    bool prevent_cancel{false};
    bool finished{false};
    void trace(Heap& heap) override {
        heap.mark_value(reader);
        heap.mark_value(ongoing);
    }
};

struct IteratorRequest final : ReadRequest {
    V iterator, promise;
    IteratorRequest(V i, V p) : iterator(std::move(i)), promise(std::move(p)) {}
    void chunk(V chunk) override { resolve(promise, iter_result(std::move(chunk), false)); }
    void close(V) override {
        end();
        resolve(promise, iter_result(V(), true));
    }
    void error(V reason) override {
        end();
        reject(promise, std::move(reason));
    }
    void end() {
        IteratorState& it = st<IteratorState>(iterator);
        it.finished = true;
        reader_release(it.reader);
    }
    void trace(Heap& heap) override {
        heap.mark_value(iterator);
        heap.mark_value(promise);
    }
};

V iterator_next_step(const V& iterator, const V&) {
    IteratorState& it = st<IteratorState>(iterator);
    if (it.finished) return resolved(iter_result(V(), true));
    const V promise = new_promise();
    default_reader_read(it.reader, std::make_shared<IteratorRequest>(iterator, promise));
    // Web IDL answers what a reaction to this promise gives, a step later:
    // the stream has pulled again by the time the caller goes on.
    return transform(promise, {}, [](Kept&, bool failed, const V& result) {
        if (failed) js_throw(result);
        return result;
    });
}

V iterator_return_step(const V& iterator, const V& value) {
    IteratorState& it = st<IteratorState>(iterator);
    if (it.finished) return resolved();
    it.finished = true;
    const V result = it.prevent_cancel ? resolved() : reader_cancel(it.reader, value);
    reader_release(it.reader);
    return result;
}

/// Runs `step` after the steps in progress, whatever their outcome.
V iterator_enqueue(const V& iterator, const V& value, V (*step)(const V&, const V&)) {
    IteratorState& it = st<IteratorState>(iterator);
    if (it.ongoing.is_undefined() || !is_pending(it.ongoing)) {
        it.ongoing = step(iterator, value);
    } else {
        it.ongoing = transform(it.ongoing, {iterator, value},
                               [step](Kept& kept, bool, const V&) { return step(kept[0], kept[1]); });
    }
    return it.ongoing;
}

/// ReadableStream's asynchronous iterator prototype object.
JsObject* iterator_prototype(Realm& realm) {
    const V holder = js_object_value(realm.proto("ReadableStream"));
    return cached(holder, "async-iterator-prototype", [&]() {
        JsObject* cell = Heap::default_heap().allocate_object();
        cell->prototype = realm.intrinsics->async_iterator_proto;
        const V value = V::make_object(cell);
        const auto define = [&](const char* name, int length, auto fn) {
            define_method_value(cell, name,
                make_function(realm, name, length, [run = promise_function(fn)](Realm&, Args args) -> V { return run(args); }));
        };
        define("next", 0, [](const V& self, Args) {
            brand<IteratorState>(self, "ReadableStream AsyncIterator");
            return iterator_enqueue(self, V(), iterator_next_step);
        });
        define("return", 1, [](const V& self, Args args) {
            brand<IteratorState>(self, "ReadableStream AsyncIterator");
            const V value = js_arg(args, 0);
            const V promise = iterator_enqueue(self, value, iterator_return_step);
            return transform(promise, {value}, [](Kept& kept, bool failed, const V& reason) {
                if (failed) js_throw(reason);
                return iter_result(kept[0], true);
            });
        });
        auto& tag = cell->properties.entry("@@\x01toStringTag");
        tag.second = str("ReadableStream AsyncIterator");
        tag.flags = PropertyMap::Configurable;
        return value;
    }).object_val;
}

V readable_values(Realm& realm, Args args) {
    const V self = this_object<ReadableState>("ReadableStream");
    require_dictionary(js_arg(args, 0), "The iterator options");
    auto state = std::make_shared<IteratorState>();
    state->prevent_cancel = to_bool(member(js_arg(args, 0), "preventCancel"));
    state->reader = acquire_default_reader(self);
    const V iterator = hidden_object(state);
    iterator.object_val->prototype = iterator_prototype(realm);
    return iterator;
}

void setup_readable(Iface& I) {
    static const char* iface = "ReadableStream";
    I.static_method("from", 1, [](Realm&, Args args) {
        require_args(args, 1, "ReadableStream.from");
        if (!args[0].is_object_like()) js_throw_type_error("ReadableStream.from: the argument is not an object.");
        return readable_from(args[0]);
    });
    I.getter("locked", [](Realm&) { return boolean(is_locked(this_object<ReadableState>(iface))); });
    promise_method(I, "cancel", 0, [](const V& self, Args args) {
        brand<ReadableState>(self, iface);
        if (is_locked(self)) js_throw_type_error("Cannot cancel a stream that already has a reader");
        return rs_cancel(self, js_arg(args, 0));
    });
    I.method("getReader", 0, [](Realm&, Args args) {
        const V self = this_object<ReadableState>(iface);
        RealmScope scope(*st<ReadableState>(self).realm);
        require_dictionary(js_arg(args, 0), "The reader options");
        const V mode = member(js_arg(args, 0), "mode");
        if (mode.is_undefined()) return acquire_default_reader(self);
        if (to_str(mode) != "byob") js_throw_type_error("The reader's mode must be 'byob' or absent.");
        return acquire_byob_reader(self);
    });
    I.method("pipeThrough", 1, [](Realm&, Args args) {
        const V self = this_object<ReadableState>(iface);
        require_args(args, 1, "ReadableStream.pipeThrough");
        require_dictionary(args[0], "The transform");
        const V readable = member(args[0], "readable");
        if (!is_readable_stream(readable)) js_throw_type_error("The transform's 'readable' member is not a ReadableStream.");
        const V writable = member(args[0], "writable");
        if (!state_of<WritableState>(writable)) js_throw_type_error("The transform's 'writable' member is not a WritableStream.");
        const PipeOptions options = to_pipe_options(js_arg(args, 1));
        if (is_locked(self)) js_throw_type_error("ReadableStream.prototype.pipeThrough cannot be used on a locked ReadableStream");
        if (!st<WritableState>(writable).writer.is_undefined())
            js_throw_type_error("ReadableStream.prototype.pipeThrough cannot be used on a locked WritableStream");
        set_handled(rs_pipe_to(self, writable, options));
        return readable;
    });
    promise_method(I, "pipeTo", 1, [](const V& self, Args args) {
        brand<ReadableState>(self, iface);
        require_args(args, 1, "ReadableStream.pipeTo");
        const V dest = args[0];
        if (!state_of<WritableState>(dest)) js_throw_type_error("The pipe's destination is not a WritableStream.");
        const PipeOptions options = to_pipe_options(js_arg(args, 1));
        if (is_locked(self)) js_throw_type_error("ReadableStream.prototype.pipeTo cannot be used on a locked ReadableStream");
        if (!st<WritableState>(dest).writer.is_undefined())
            js_throw_type_error("ReadableStream.prototype.pipeTo cannot be used on a locked WritableStream");
        return rs_pipe_to(self, dest, options);
    });
    I.method("tee", 0, [](Realm&, Args) {
        const V self = this_object<ReadableState>(iface);
        RealmScope scope(*st<ReadableState>(self).realm);
        const auto branches = rs_tee(self);
        return V::make_array({branches.first, branches.second});
    });
    // One function under both names, the second of them not enumerable.
    const V values = make_function(I.realm, "values", 0, [](Realm& r, Args args) { return readable_values(r, args); });
    define_method_value(I.proto, "values", values);
    js_define_hidden(I.proto, kAsyncIteratorKey, values);
}

// --- Readers ---------------------------------------------------------------

template <typename T> V construct_reader(Realm& realm, const InterfaceDef& def, Args args, const V* derived) {
    require_args(args, 1, def.name);
    if (!is_readable_stream(args[0])) js_throw_type_error("The argument is not a ReadableStream.");
    const V stream = args[0];
    const V reader = realm.make(def.name, std::make_shared<T>(), derived);
    reader_initialize(reader, stream);
    return reader;
}

template <typename T> void setup_reader_common(Iface& I) {
    static const char* iface = std::is_same_v<T, ByobReader> ? "ReadableStreamBYOBReader" : "ReadableStreamDefaultReader";
    promise_getter(I, "closed", [](const V& self) { return brand<T>(self, iface).closed; });
    promise_method(I, "cancel", 0, [](const V& self, Args args) {
        if (brand<T>(self, iface).stream.is_undefined()) js_throw_type_error("Cannot cancel a stream using a released reader");
        return reader_cancel(self, js_arg(args, 0));
    });
    I.method("releaseLock", 0, [](Realm&, Args) {
        const V self = this_object<T>(iface);
        if (!st<ReaderBase>(self).stream.is_undefined()) reader_release(self);
        return undefined();
    });
}

void setup_default_reader(Iface& I) {
    setup_reader_common<DefaultReader>(I);
    promise_method(I, "read", 0, [](const V& self, Args) {
        if (brand<DefaultReader>(self, "ReadableStreamDefaultReader").stream.is_undefined())
            js_throw_type_error("Cannot read from a stream using a released reader");
        const V promise = new_promise();
        default_reader_read(self, std::make_shared<PromiseRequest>(promise));
        return promise;
    });
}

void setup_byob_reader(Iface& I) {
    setup_reader_common<ByobReader>(I);
    promise_method(I, "read", 1, [](const V& self, Args args) {
        brand<ByobReader>(self, "ReadableStreamBYOBReader");
        require_args(args, 1, "ReadableStreamBYOBReader.read");
        const V value = args[0];
        require_view(value);
        require_dictionary(js_arg(args, 1), "The read options");
        const V min_value = member(js_arg(args, 1), "min");
        const double minimum = min_value.is_undefined() ? 1 : enforce_range(min_value, "min");
        const ViewInfo view = view_info(value);
        if (view.length == 0) js_throw_type_error("The view must have non-zero byteLength");
        if (view.buffer_length == 0) js_throw_type_error("The view's buffer must have non-zero byteLength");
        if (minimum == 0) js_throw_type_error("The min option must be greater than 0");
        if (minimum > static_cast<double>(view.length / element_size_of(view.type)))
            js_throw_range_error("The min option must not exceed the view's length");
        if (st<ReaderBase>(self).stream.is_undefined()) js_throw_type_error("Cannot read from a stream using a released reader");
        const V promise = new_promise();
        byob_reader_read(self, value, static_cast<std::size_t>(minimum), std::make_shared<PromiseRequest>(promise));
        return promise;
    });
}

// --- Readable controllers --------------------------------------------------

void setup_default_controller(Iface& I) {
    static const char* iface = "ReadableStreamDefaultController";
    I.getter("desiredSize", [](Realm&) { return size_or_null(desired_size(this_object<DefaultController>(iface))); });
    I.method("close", 0, [](Realm&, Args) {
        const V self = this_object<DefaultController>(iface);
        if (!can_close_or_enqueue(self)) js_throw_type_error("The stream is not in a state that permits close");
        default_close(self);
        return undefined();
    });
    I.method("enqueue", 0, [](Realm&, Args args) {
        const V self = this_object<DefaultController>(iface);
        if (!can_close_or_enqueue(self)) js_throw_type_error("The stream is not in a state that permits enqueue");
        default_enqueue(self, js_arg(args, 0));
        return undefined();
    });
    I.method("error", 0, [](Realm&, Args args) {
        default_error(this_object<DefaultController>(iface), js_arg(args, 0));
        return undefined();
    });
}

void setup_byte_controller(Iface& I) {
    static const char* iface = "ReadableByteStreamController";
    I.getter("byobRequest", [](Realm&) { return byte_get_request(this_object<ByteController>(iface)); });
    I.getter("desiredSize", [](Realm&) { return size_or_null(desired_size(this_object<ByteController>(iface))); });
    I.method("close", 0, [](Realm&, Args) {
        const V self = this_object<ByteController>(iface);
        if (!can_close_or_enqueue(self)) js_throw_type_error("The stream is not in a state that permits close");
        byte_close(self);
        return undefined();
    });
    I.method("enqueue", 1, [](Realm&, Args args) {
        const V self = this_object<ByteController>(iface);
        require_args(args, 1, "ReadableByteStreamController.enqueue");
        const ViewInfo view = view_info(args[0]);
        if (view.length == 0) js_throw_type_error("The chunk must have non-zero byteLength");
        if (view.buffer_length == 0) js_throw_type_error("The chunk's buffer must have non-zero byteLength");
        if (!can_close_or_enqueue(self)) js_throw_type_error("The stream is not in a state that permits enqueue");
        byte_enqueue(self, args[0]);
        return undefined();
    });
    I.method("error", 0, [](Realm&, Args args) {
        byte_error(this_object<ByteController>(iface), js_arg(args, 0));
        return undefined();
    });
}

void setup_byob_request(Iface& I) {
    static const char* iface = "ReadableStreamBYOBRequest";
    I.getter("view", [](Realm&) { return this_state<ByobRequest>(iface).view; });
    I.method("respond", 1, [](Realm&, Args args) {
        const V self = this_object<ByobRequest>(iface);
        require_args(args, 1, "ReadableStreamBYOBRequest.respond");
        const double written = enforce_range(args[0], "bytesWritten");
        const V controller = st<ByobRequest>(self).controller;
        if (controller.is_undefined()) js_throw_type_error("This BYOB request has been invalidated");
        view_info(st<ByobRequest>(self).view);          // a detached buffer throws
        byte_respond(controller, written);
        return undefined();
    });
    I.method("respondWithNewView", 1, [](Realm&, Args args) {
        const V self = this_object<ByobRequest>(iface);
        require_args(args, 1, "ReadableStreamBYOBRequest.respondWithNewView");
        require_view(args[0]);
        const V controller = st<ByobRequest>(self).controller;
        if (controller.is_undefined()) js_throw_type_error("This BYOB request has been invalidated");
        byte_respond_with_view(controller, args[0]);
        return undefined();
    });
}

// --- WritableStream --------------------------------------------------------

V construct_writable(Realm& realm, const InterfaceDef&, Args args, const V* derived) {
    const V object = js_arg(args, 0);
    require_optional_object(object, "The underlying sink");
    const Strategy strategy = to_strategy(js_arg(args, 1));
    auto sink = std::make_shared<ScriptSink>();
    sink->object = object;
    sink->abort_fn = callback_member(object, "abort");
    sink->close_fn = callback_member(object, "close");
    sink->start_fn = callback_member(object, "start");
    const V type = member(object, "type");
    sink->write_fn = callback_member(object, "write");
    if (!type.is_undefined()) js_throw_range_error("The underlying sink's type must be undefined.");
    const V stream = realm.make("WritableStream", std::make_shared<WritableState>(), derived);
    const double mark = extract_high_water_mark(strategy, 1);
    set_up_writable_controller(stream, realm.make("WritableStreamDefaultController", std::make_shared<WritableController>()),
                               sink, mark, strategy.size);
    return stream;
}

void setup_writable(Iface& I) {
    static const char* iface = "WritableStream";
    I.getter("locked", [](Realm&) { return boolean(!this_state<WritableState>(iface).writer.is_undefined()); });
    promise_method(I, "abort", 0, [](const V& self, Args args) {
        if (!brand<WritableState>(self, iface).writer.is_undefined())
            js_throw_type_error("Cannot abort a stream that already has a writer");
        return ws_abort(self, js_arg(args, 0));
    });
    promise_method(I, "close", 0, [](const V& self, Args) {
        const WritableState& s = brand<WritableState>(self, iface);
        if (!s.writer.is_undefined()) js_throw_type_error("Cannot close a stream that already has a writer");
        if (s.close_queued()) js_throw_type_error("Cannot close an already-closing stream");
        return ws_close(self);
    });
    I.method("getWriter", 0, [](Realm&, Args) {
        const V self = this_object<WritableState>(iface);
        RealmScope scope(*st<WritableState>(self).realm);
        return acquire_writer(self);
    });
}

V construct_writer(Realm& realm, const InterfaceDef& def, Args args, const V* derived) {
    require_args(args, 1, def.name);
    if (!state_of<WritableState>(args[0])) js_throw_type_error("The argument is not a WritableStream.");
    const V stream = args[0];
    const V writer = realm.make(def.name, std::make_shared<WriterState>(), derived);
    writer_initialize(writer, stream);
    return writer;
}

void setup_writer(Iface& I) {
    static const char* iface = "WritableStreamDefaultWriter";
    promise_getter(I, "closed", [](const V& self) { return brand<WriterState>(self, iface).closed; });
    I.getter("desiredSize", [](Realm&) {
        const V stream = this_state<WriterState>(iface).stream;
        if (stream.is_undefined()) js_throw_type_error("Cannot read desiredSize of a released writer");
        const WritableState& s = st<WritableState>(stream);
        if (s.state == WState::Errored || s.state == WState::Erroring) return null();
        if (s.state == WState::Closed) return num(0);
        return num(st<WritableController>(s.controller).desired_size());
    });
    promise_getter(I, "ready", [](const V& self) { return brand<WriterState>(self, iface).ready; });
    promise_method(I, "abort", 0, [](const V& self, Args args) {
        const V stream = brand<WriterState>(self, iface).stream;
        if (stream.is_undefined()) js_throw_type_error("Cannot abort a stream using a released writer");
        return ws_abort(stream, js_arg(args, 0));
    });
    promise_method(I, "close", 0, [](const V& self, Args) {
        const V stream = brand<WriterState>(self, iface).stream;
        if (stream.is_undefined()) js_throw_type_error("Cannot close a stream using a released writer");
        if (st<WritableState>(stream).close_queued()) js_throw_type_error("Cannot close an already-closing stream");
        return ws_close(stream);
    });
    I.method("releaseLock", 0, [](Realm&, Args) {
        const V self = this_object<WriterState>(iface);
        if (!st<WriterState>(self).stream.is_undefined()) writer_release(self);
        return undefined();
    });
    promise_method(I, "write", 0, [](const V& self, Args args) {
        if (brand<WriterState>(self, iface).stream.is_undefined())
            js_throw_type_error("Cannot write to a stream using a released writer");
        return writer_write(self, js_arg(args, 0));
    });
}

void setup_writable_controller(Iface& I) {
    static const char* iface = "WritableStreamDefaultController";
    I.getter("signal", [](Realm&) { return this_state<WritableController>(iface).signal; });
    I.method("error", 0, [](Realm&, Args args) {
        ws_controller_error(this_object<WritableController>(iface), js_arg(args, 0));
        return undefined();
    });
}

// --- TransformStream -------------------------------------------------------

V construct_transform(Realm& realm, const InterfaceDef&, Args args, const V* derived) {
    const V object = js_arg(args, 0);
    require_optional_object(object, "The transformer");
    const Strategy writable = to_strategy(js_arg(args, 1));
    const Strategy readable = to_strategy(js_arg(args, 2));
    auto algorithms = std::make_shared<ScriptTransformer>();
    algorithms->object = object;
    algorithms->cancel_fn = callback_member(object, "cancel");
    algorithms->flush_fn = callback_member(object, "flush");
    const V readable_type = member(object, "readableType");
    const V start = callback_member(object, "start");
    algorithms->transform_fn = callback_member(object, "transform");
    const V writable_type = member(object, "writableType");
    if (!readable_type.is_undefined()) js_throw_range_error("The transformer's readableType must be undefined.");
    if (!writable_type.is_undefined()) js_throw_range_error("The transformer's writableType must be undefined.");
    TransformSetup setup;
    setup.readable_mark = extract_high_water_mark(readable, 0);
    setup.readable_size = readable.size;
    setup.writable_mark = extract_high_water_mark(writable, 1);
    setup.writable_size = writable.size;
    const V stream = realm.make("TransformStream", std::make_shared<TransformState>(), derived);
    const V start_promise = new_promise();
    const V controller = set_up_transform(stream, start_promise, setup, algorithms);
    resolve(start_promise, start.is_undefined() ? V() : js_call(start, object, {controller}));
    return stream;
}

void setup_transform(Iface& I) {
    I.getter("readable", [](Realm&) { return this_state<TransformState>("TransformStream").readable; });
    I.getter("writable", [](Realm&) { return this_state<TransformState>("TransformStream").writable; });
}

void setup_transform_controller(Iface& I) {
    static const char* iface = "TransformStreamDefaultController";
    I.getter("desiredSize", [](Realm&) {
        const V stream = this_state<TransformController>(iface).stream;
        return size_or_null(desired_size(st<TransformState>(stream).readable_state().controller));
    });
    I.method("enqueue", 0, [](Realm&, Args args) {
        ts_enqueue(this_object<TransformController>(iface), js_arg(args, 0));
        return undefined();
    });
    I.method("error", 0, [](Realm&, Args args) {
        ts_error(this_state<TransformController>(iface).stream, js_arg(args, 0));
        return undefined();
    });
    I.method("terminate", 0, [](Realm&, Args) {
        const V stream = this_state<TransformController>(iface).stream;
        default_close(st<TransformState>(stream).readable_state().controller);
        ts_error_writable(stream, type_error("The transform stream has been terminated"));
        return undefined();
    });
}

// --- Queuing strategies ----------------------------------------------------

template <bool Bytes> struct StrategyState final : JsExotic {
    static constexpr const char* kName = Bytes ? "ByteLengthQueuingStrategy" : "CountQueuingStrategy";
    double high_water_mark{0};
};

template <bool Bytes> V construct_strategy(Realm& realm, const InterfaceDef& def, Args args, const V* derived) {
    require_args(args, 1, def.name);
    require_dictionary(args[0], "The strategy's init");
    const V mark = member(args[0], "highWaterMark");
    if (mark.is_undefined()) js_throw_type_error("The 'highWaterMark' member is required.");
    auto state = std::make_shared<StrategyState<Bytes>>();
    state->high_water_mark = js_to_number(mark);
    return realm.make(def.name, state, derived);
}

template <bool Bytes> void setup_strategy(Iface& I) {
    using State = StrategyState<Bytes>;
    I.getter("highWaterMark", [](Realm&) { return num(this_state<State>(State::kName).high_water_mark); });
    I.getter("size", [](Realm& r) {
        this_state<State>(State::kName);
        // One function per realm, that needs no `this`: `const { size } = strategy`.
        return cached(js_object_value(r.proto(State::kName)), "size-function", []() {
            return js_make_method("size", Bytes ? 1 : 0, [](Args args) -> V {
                if (!Bytes) return num(1);
                if (js_arg(args, 0).is_nullish()) js_throw_type_error("Cannot read the byteLength of undefined or null");
                return args[0].get_property("byteLength");
            });
        });
    });
}

// ===========================================================================
// Native users
// ===========================================================================

struct BytesSource final : SourceAlgorithms {
    static constexpr std::size_t kChunk = 64 * 1024;
    std::string bytes;
    std::size_t position{0};
    explicit BytesSource(std::string b) : bytes(std::move(b)) {}
    V start(const V& controller) override {
        if (bytes.empty()) byte_close(controller);
        return V();
    }
    V pull(const V& controller) override {
        if (position < bytes.size()) {
            const V chunk = typed_array_from_bytes(bytes.substr(position, kChunk));
            position += kChunk;
            byte_enqueue(controller, chunk);
        }
        if (position >= bytes.size() && can_close_or_enqueue(controller)) {
            byte_close(controller);
            // A BYOB read that asked for more than there is ends here.
            const ByteController& c = st<ByteController>(controller);
            if (st<ReadableState>(c.stream).state == RState::Closed && !c.pending.empty()) byte_respond(controller, 0);
        }
        return resolved();
    }
    V cancel(const V&) override { return resolved(); }
};

struct ReadAll final : ReadRequest, std::enable_shared_from_this<ReadAll> {
    V reader;
    JsRootSet keep;
    std::string bytes;
    std::function<void(bool, const std::string&, const V&)> done;
    bool looping{false};
    bool again{false};

    /// A chunk that is there already arrives before the read returns: a loop,
    /// not a recursion as deep as the queue is long.
    void read() {
        again = true;
        if (looping) return;
        looping = true;
        while (again) {
            again = false;
            default_reader_read(reader, shared_from_this());
        }
        looping = false;
    }
    void finish(bool failed, const V& reason) {
        const auto callback = std::move(done);
        done = nullptr;
        if (callback) callback(failed, bytes, reason);
    }
    void chunk(V chunk) override {
        std::string part;
        const char* name = js_typed_array_name(chunk);
        if (!name || std::string_view(name) != "Uint8Array" || !typed_array_bytes(chunk, part)) {
            const V reason = type_error("The body's stream produced a chunk that is not a Uint8Array.");
            set_handled(reader_cancel(reader, reason));
            return finish(true, reason);
        }
        bytes += part;
        read();
    }
    void close(V) override { finish(false, V()); }
    void error(V reason) override { finish(true, reason); }
    void trace(Heap& heap) override {
        heap.mark_value(reader);
        if (keep && heap.first_visit(keep.get())) {
            for (auto& value : *keep) heap.mark_value(value);
        }
    }
};

} // namespace

bool is_readable_stream(const JsValue& value) { return state_of<ReadableState>(value) != nullptr; }
bool readable_stream_locked(const JsValue& stream) { return is_locked(stream); }
bool readable_stream_disturbed(const JsValue& stream) { return st<ReadableState>(stream).disturbed; }

JsValue make_byte_stream(Realm& realm, std::string bytes) {
    RealmScope scope(realm);
    return create_byte_stream(std::make_shared<BytesSource>(std::move(bytes)));
}

void read_all_bytes(const JsValue& stream, JsRootSet keep,
                    std::function<void(bool, const std::string&, const JsValue&)> done) {
    auto request = std::make_shared<ReadAll>();
    request->reader = acquire_default_reader(stream);
    request->keep = std::move(keep);
    request->done = std::move(done);
    request->read();
}

std::pair<JsValue, JsValue> tee_readable_stream(const JsValue& stream) { return rs_tee(stream); }

JsValue proxy_readable_stream(const JsValue& stream) {
    struct Identity final : NativeTransform {
        void transform(const JsValue& chunk, const Emit& emit) override { emit(chunk); }
        void flush(const Emit&) override {}
    };
    const V proxy = make_native_transform(current_realm(), std::make_shared<Identity>());
    set_handled(rs_pipe_to(stream, transform_stream_writable(proxy), {}));
    return transform_stream_readable(proxy);
}

JsValue make_native_transform(Realm& realm, std::shared_ptr<NativeTransform> native) {
    RealmScope scope(realm);
    const V stream = realm.make("TransformStream", std::make_shared<TransformState>());
    set_up_transform(stream, resolved(), {}, std::make_shared<NativeTransformer>(std::move(native)));
    return stream;
}
JsValue transform_stream_readable(const JsValue& stream) { return st<TransformState>(stream).readable; }
JsValue transform_stream_writable(const JsValue& stream) { return st<TransformState>(stream).writable; }

void register_stream_interfaces() {
    register_interface({"ReadableStream", nullptr, setup_readable, construct_readable, 0, nullptr});
    register_interface({"ReadableStreamDefaultReader", nullptr, setup_default_reader, construct_reader<DefaultReader>, 1, nullptr});
    register_interface({"ReadableStreamBYOBReader", nullptr, setup_byob_reader, construct_reader<ByobReader>, 1, nullptr});
    register_interface({"ReadableStreamDefaultController", nullptr, setup_default_controller, nullptr, 0, nullptr});
    register_interface({"ReadableByteStreamController", nullptr, setup_byte_controller, nullptr, 0, nullptr});
    register_interface({"ReadableStreamBYOBRequest", nullptr, setup_byob_request, nullptr, 0, nullptr});
    register_interface({"WritableStream", nullptr, setup_writable, construct_writable, 0, nullptr});
    register_interface({"WritableStreamDefaultWriter", nullptr, setup_writer, construct_writer, 1, nullptr});
    register_interface({"WritableStreamDefaultController", nullptr, setup_writable_controller, nullptr, 0, nullptr});
    register_interface({"TransformStream", nullptr, setup_transform, construct_transform, 0, nullptr});
    register_interface({"TransformStreamDefaultController", nullptr, setup_transform_controller, nullptr, 0, nullptr});
    register_interface({"CountQueuingStrategy", nullptr, setup_strategy<false>, construct_strategy<false>, 1, nullptr});
    register_interface({"ByteLengthQueuingStrategy", nullptr, setup_strategy<true>, construct_strategy<true>, 1, nullptr});
    register_codec_stream_interfaces();
}

void install_stream_globals(JsEnvironment& global, Realm& realm) {
    for (const char* name : {"ReadableStream", "ReadableStreamDefaultReader", "ReadableStreamBYOBReader",
                             "ReadableStreamDefaultController", "ReadableByteStreamController", "ReadableStreamBYOBRequest",
                             "WritableStream", "WritableStreamDefaultWriter", "WritableStreamDefaultController",
                             "TransformStream", "TransformStreamDefaultController", "CountQueuingStrategy",
                             "ByteLengthQueuingStrategy", "TextDecoderStream", "TextEncoderStream"}) {
        global.define(name, realm.ctor(name));
    }
}

} // namespace dom
} // namespace litebird
