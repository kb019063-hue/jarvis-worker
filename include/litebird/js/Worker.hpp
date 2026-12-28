#pragma once

#include "litebird/js/JsOps.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace litebird {

class JsInterpreter;
struct WorkerOwnerLoopState;
struct WorkerOwnerJsState;

enum class ModuleEvalStatus {
    Completed,
    Pending,
    FetchFailed,
    AbruptCompletion
};

struct ModuleEvalResult {
    ModuleEvalStatus status{ModuleEvalStatus::Completed};
    JsValue error{JsValue::make_undefined()};
    std::string fetch_error;
    JsValue module_namespace{JsValue::make_undefined()};
    /// When `status == Pending` (a module with top-level `await` in its graph),
    /// the Promise settled when ECMA-262 §16.2.1.5.3 evaluation completes.
    JsValue evaluation_promise{JsValue::make_undefined()};
};

namespace dom {
struct ImportMap;
}
/// Resolves an ES module specifier (`https://...`, `/...`, `./...`, `../...`)
/// against `base_url` per HTML §8.1.3.8.1. Returns false for bare specifiers.
/// With `import_map` — the document's `<script type=importmap>` table
/// (tools/importmap) — the map is asked first: an exact key, else the
/// longest prefix key, else the longest matching scope; only a miss falls
/// through to the URL rules. The map's addresses were resolved against
/// the base when the map was parsed. A worker has no document and passes
/// none.
bool resolve_module_specifier_url(std::string_view specifier,
                                  std::string_view base_url,
                                  std::string& resolved_out,
                                  const dom::ImportMap* import_map = nullptr);

/// A poster for the calling thread's own agent: runs `task` on that agent's
/// event loop and wakes the loop if it waits. The worker thread's poster
/// comes from its `WorkerOwnerLoopState`; any other thread posts to the
/// main-page loop, which polls on a bounded budget. Returns false when that
/// agent is gone — the caller drops the task. Cross-agent port delivery
/// uses it so a neutral task, never a JsValue root, crosses threads.
std::function<bool(std::function<void()>)> post_to_current_agent();

/// Persistent static & dynamic ES-module graph & module map for a Document or
/// Worker realm (HTML §8.1.3.8 / §8.1.6.4). External modules are keyed by URL
/// (including `?query` and `#fragment`) so shared dependencies fetch,
/// instantiate, and evaluate at most once with live namespace bindings
/// (`import.meta.url` reflects each module's resolved URL or the document base
/// URL for inline `<script type="module">`). Cached `[[ParseError]]` and
/// `[[EvaluationError]]` completions persist across static and dynamic imports.
class ScriptModuleGraph {
public:
    explicit ScriptModuleGraph(JsInterpreter& interpreter);
    ~ScriptModuleGraph();
    ScriptModuleGraph(const ScriptModuleGraph&) = delete;
    ScriptModuleGraph& operator=(const ScriptModuleGraph&) = delete;

    ModuleEvalResult evaluate_external(const std::string& raw_url,
                                       const ResourceRequestContext& context);
    ModuleEvalResult evaluate_inline(const std::string& source,
                                     const std::string& base_url,
                                     const ResourceRequestContext& context);
    ModuleEvalResult evaluate_prefetched_entry(const std::string& source,
                                               const std::string& resolved_url,
                                               const ResourceRequestContext& context);
    bool is_cached_record(const std::string& resolved_url) const;
    ModuleEvalResult import_resolved(const std::string& resolved_url,
                                     const ResourceRequestContext& context,
                                     const ImportAttributes& attributes = {});

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

enum class WorkerType {
    Classic,
    Module
};

struct WorkerOptions {
    WorkerType type{WorkerType::Classic};
    std::string name;
};

class WorkerObject : public std::enable_shared_from_this<WorkerObject> {
public:
    WorkerObject(std::string script_url,
                 ResourceRequestContext context,
                 WorkerOptions options = {});
    ~WorkerObject();

    void start();
    /// The packet contains no source-agent JsValues, so it is safe to enqueue
    /// across the page/worker thread boundary.
    void post_message(std::shared_ptr<JsStructuredClone> message);
    void terminate();

    bool is_running() const { return m_running.load(std::memory_order_acquire); }
    const WorkerOptions& options() const { return m_options; }

    using ContextProvider = std::function<ResourceRequestContext()>;
    static JsValue create_constructor(ContextProvider context_provider);
    static JsValue create_js_instance(std::string_view script_url,
                                      ResourceRequestContext context,
                                      WorkerOptions options = {});

    /// WHATWG MIME Sniffing §4.3: true iff the MIME type essence (ignoring
    /// parameters and surrounding ASCII HTTP whitespace, case-insensitively)
    /// is one of the 16 standard JavaScript MIME types.
    static bool is_javascript_mime_type(std::string_view content_type);

    /// Terminates and joins every currently active worker thread.
    static void shutdown_all_workers();

    void set_onmessage(JsValue handler);
    JsValue onmessage() const;

    void set_onerror(JsValue handler);
    JsValue onerror() const;

    void add_event_listener(const std::string& event, JsValue listener, bool once = false);
    void remove_event_listener(const std::string& event, const JsValue& listener);

private:
    static JsValue attach_js_instance(const std::shared_ptr<WorkerObject>& worker);
    void worker_thread_main(std::string script_source);
    void post_to_owner(std::function<void()> task);
    void post_error(const std::string& message,
                    const std::string& filename = {},
                    int lineno = 0,
                    int colno = 0,
                    bool release_after = false);
    void dispatch_page_error(const std::string& message,
                             const std::string& filename,
                             int lineno,
                             int colno);
    void dispatch_page_message(const std::shared_ptr<JsStructuredClone>& message);
    void dispatch_page_custom_event(const std::string& type, const JsValue& event);
    void release_owner_js();
    void register_child(const std::shared_ptr<WorkerObject>& child);
    void terminate_children();

    std::string m_script_url;
    std::string m_resolved_url;
    ResourceRequestContext m_context;
    WorkerOptions m_options;

    std::mutex m_thread_mutex;
    std::thread m_thread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_terminated{false};

    std::mutex m_queue_mutex;
    std::condition_variable m_cv;
    std::queue<std::shared_ptr<JsStructuredClone>> m_incoming_messages;
    bool m_owner_task_pending{false};

    std::mutex m_children_mutex;
    std::vector<std::weak_ptr<WorkerObject>> m_children;

    /// Lifetime-guarded reference to the EventLoop of the thread that created
    /// this worker (the main page loop or a parent worker's loop).
    std::shared_ptr<WorkerOwnerLoopState> m_owner_state;
    std::thread::id m_owner_thread_id;

    /// Owner-thread-only JS values (the Worker JS wrapper, onmessage/onerror
    /// handlers, and EventTarget listener lists). Accessed and destroyed only
    /// on the owner thread so non-atomic JsObject handle counts never race.
    std::shared_ptr<WorkerOwnerJsState> m_owner_js;
};

} // namespace litebird
