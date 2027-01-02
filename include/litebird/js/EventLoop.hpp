#pragma once

#include <chrono>
#include <deque>
#include <functional>
#include <initializer_list>
#include <vector>
#include <unordered_map>
#include <optional>
#include <cstdint>
#include <algorithm>
#include <atomic>
#include <mutex>
#include <memory>
#include <utility>
#include "litebird/js/JsValue.hpp"

namespace litebird {

class Document;

/// Safety ceiling for one-shot page settlement. The wall-time limit remains
/// the second bound for a page that continuously queues work.
inline constexpr size_t kPageSettleCallbackLimit = 1'000'000;

using TimerCallback = std::function<void()>;

/// Values a queued callback keeps alive. The collector cannot look inside a
/// std::function, so whoever queues a callback that captured JsValues hands the
/// same values over here; they are treated as roots until the callback is gone.
using JsRootSet = std::shared_ptr<std::vector<JsValue>>;

inline JsRootSet js_roots(std::initializer_list<JsValue> values) {
    return std::make_shared<std::vector<JsValue>>(values);
}

struct TimerTask {
    uint32_t id{0};
    std::chrono::steady_clock::time_point trigger_time;
    std::chrono::milliseconds interval{0};
    bool is_interval{false};
    bool is_frame{false};           // requested by requestAnimationFrame
    bool zero_delay{false};         // a timeout whose delay is 0 (the browser's immediate queue)
    // HTML's nesting level for the timer: the level of the timer whose callback
    // created this one, plus one. A timer created more than five deep waits at
    // least 4 ms (the timer initialisation steps), which is what stops a chain
    // of zero timeouts from costing microseconds a turn (finding 1186).
    uint32_t nesting_level{0};
    // True when the wait above is the 4 ms floor rather than a delay the page
    // asked for. The floor is the cost of a turn, not a wait a page chose, so
    // the settle budget is not charged for it: finding 1049's rule -- a chain
    // of zero timeouts finishes inside a 16 ms settle however many turns it
    // takes, and real time a callback spends is not settle time -- holds with
    // the floor in place (finding 1186).
    bool nesting_floor{false};
    TimerCallback callback;
    bool cancelled{false};          // clearTimeout/clearInterval was called
    bool consumed{false};           // a one-shot timer that has been picked up to run
    uint64_t sequence{0};           // creation order, the tie-break for equal due times
    // The document a frame callback belongs to, if it is a frame: a frame's
    // callbacks across documents run in document tree order, as a browser
    // interleaves them by document, not in the order they were asked for
    // (finding 1711). Null for every timer that is not a frame.
    const Document* frame_doc{nullptr};
    std::vector<JsRootSet> roots;
};

/// One agent's event loop: its task queue, microtask queue and timers.
///
/// A page and each of its workers are separate agents. A thread is bound to at
/// most one loop; default_loop() returns that loop, or the process-wide loop
/// for threads that were never bound (the main thread, unit tests).
class EventLoop {
public:
    EventLoop();
    ~EventLoop();
    EventLoop(const EventLoop&) = delete;
    EventLoop& operator=(const EventLoop&) = delete;

    /// The loop of the agent running on this thread.
    static EventLoop& default_loop();
    /// Binds this thread to `loop`; nullptr unbinds it. Threads an agent starts
    /// to run its own script (suspended function frames) bind to its loop.
    static void set_current(EventLoop* loop);

    /// Script-entry bookkeeping for JsScriptScope: the number of host-to-script
    /// calls in progress in this agent. Zero means its JavaScript stack is empty.
    int enter_script();
    int leave_script();
    int script_depth() const { return m_script_depth.load(); }

    /// The task a binding is running inside. A task of the task queue and a
    /// timer's callback are each a task of their own; a microtask belongs to
    /// the task that queued it; and a script the host runs with no callback on
    /// the stack is a task too, or a transaction made from a test's `eval`
    /// would look like it was made in whatever task ran last. Two callbacks of
    /// one task read the same number, which is all a binding needs to ask
    /// "am I still inside the task that made this?" — IndexedDB's transactions
    /// are the first to ask (docs/tasks/1368-indexeddb-does-not-exist.md).
    uint64_t current_task() const { return m_current_task.load(); }
    /// Begins a task: a new number, remembered so `end_task` restores the one
    /// an enclosing task had.
    uint64_t begin_task();
    void end_task();

    uint32_t set_timeout(TimerCallback cb, int delay_ms, std::vector<JsRootSet> roots = {});
    uint32_t set_interval(TimerCallback cb, int interval_ms, std::vector<JsRootSet> roots = {});
    /// A timer an animation frame is drawn on. It behaves as a one-shot timer
    /// of `delay_ms`, and is counted apart from every other timer so that a
    /// host can paint the page after a number of frames without knowing what
    /// else the page's callbacks are doing (findings 1030 and 1049).
    /// `doc` is the document the callback belongs to: a frame's callbacks
    /// across documents run in document tree order, as a browser interleaves
    /// them by document, not in the order they were asked for (finding 1711).
    uint32_t set_animation_frame(TimerCallback cb, int delay_ms, std::vector<JsRootSet> roots = {},
                                 const Document* doc = nullptr);
    /// How many animation frames have run on this loop.
    size_t animation_frames_run() const;
    /// Begins the animation frame whose first callback is due at `now`:
    /// takes every waiting frame callback registered before this moment as
    /// that one frame, however far apart they were asked for, counts the
    /// frame once and marks those callbacks consumed. The frame's callbacks
    /// are handed back in document tree order -- a parent document's
    /// callbacks before its iframes', and the iframes in the order their
    /// frame elements stand in the tree -- as a browser interleaves a frame
    /// by document, not in the order the callbacks were asked for
    /// (finding 1711); callbacks of one document keep their asking order.
    /// Returns false -- taking nothing, so the callbacks keep waiting --
    /// when no frame callback is due or the settle's frame budget is spent.
    /// A callback asked for while the frame runs belongs to the next frame.
    bool begin_animation_frame(std::chrono::steady_clock::time_point now,
                               std::vector<TimerTask>& taken);
    /// The time of the frame whose callbacks are running now, if any: every
    /// callback in one frame is handed this one time.
    std::optional<std::chrono::steady_clock::time_point> animation_frame_time() const;
    void clear_timer(uint32_t id);

    void post_task(std::function<void()> task, std::vector<JsRootSet> roots = {});
    void post_microtask(std::function<void()> microtask, std::vector<JsRootSet> roots = {});

    // Queued callbacks keep copies of JsValues (promise handlers, captured
    // closures, queueMicrotask arguments) inside std::function storage, which the
    // collector cannot inspect. An owner registers a provider that pushes the
    // addresses of those live values; the provider stays valid until the owner
    // withdraws it. Keyed by owner so multiple independent owners can contribute.
    using GcRootProvider = std::function<void(std::vector<JsValue*>&)>;
    void add_gc_root_provider(const void* owner, GcRootProvider provider);
    void remove_gc_root_provider(const void* owner);
    void collect_gc_roots(std::vector<JsValue*>& roots) const;
    /// AddToKeptObjects (§9.11): keeps `value` alive until the running job and
    /// its microtasks are over, so that two reads of one WeakRef in a job agree.
    void keep_during_job(const JsValue& value);
    /// Drains the microtask queue. A call made while a drain is already in
    /// progress returns 0 unless `nested` is set: microtasks run in FIFO order,
    /// and a nested drain would let newer jobs overtake older ones. Only the
    /// blocking `await` fallback asks for a nested drain.
    size_t run_microtasks(bool nested = false);

    // Processes all tasks and timers ready at 'now'.
    // Returns the total number of callbacks and tasks executed.
    size_t tick(std::chrono::steady_clock::time_point now);
    size_t tick() { return tick(now()); }

    /// One loop turn for code that blocks waiting on a promise: like tick(), but
    /// the microtask drain is allowed to nest.
    size_t spin_once();

    /// The clock a script sees: steady time plus however far run_until_idle()
    /// has skipped ahead. performance.now(), Date and requestAnimationFrame's
    /// argument read this, so a callback that measures its own work measures
    /// real time.
    std::chrono::steady_clock::time_point now() const;
    /// How far the loop's clock runs ahead of real time.
    std::chrono::milliseconds clock_skew() const;

    /// Runs until nothing is pending, or until `budget` of loop time or
    /// `max_callbacks` callbacks have been spent. The loop does not sleep while
    /// waiting for a timer: the clock jumps to the next due time, so a one-shot
    /// host (rendering a page once, running a script file) settles quickly and
    /// produces the same result every run. Returns the callbacks executed.
    /// `wall_limit` bounds the real time spent, for callbacks that are slow.
    ///
    /// `max_frames` bounds a page that animates: once the page has had that
    /// many, a requestAnimationFrame callback is no longer work, so an endless
    /// animation is painted at the frame it reached instead of running to the
    /// wall limit. It is a count, so it is the same on every machine.
    ///
    /// Nothing else is cut here: work that is always due at once -- a chain of
    /// zero-delay timeouts, a MessageChannel slice -- runs to `max_callbacks`,
    /// which is the limit `main` already has. A limit below it cannot tell a
    /// page that never yields from a page that ends slowly: a poll of the
    /// clock for 300 ms, a `setImmediate` made of a message channel 60,000
    /// deep, a queue of 25,000 small pieces of work are all pages that end
    /// (finding 1049).
    ///
    /// The budget is time the loop **skipped** waiting, never time a callback
    /// spent running, so a slow callback cannot eat a page's settle.
    size_t run_until_idle(std::chrono::milliseconds budget, size_t max_callbacks = 100000,
                          std::chrono::milliseconds wall_limit = std::chrono::seconds(10),
                          std::optional<size_t> max_frames = std::nullopt);

    /// Waits for the next timer: by skipping the clock when `allow_skip` is set
    /// (see run_until_idle), otherwise by sleeping briefly.
    void wait_for_work(bool allow_skip);
    /// One-shot hosts turn this on so that blocking waits skip time too.
    void set_time_skipping(bool enabled) { m_time_skipping = enabled; }
    bool time_skipping() const { return m_time_skipping; }

    /// Pending work: queued tasks, microtasks and live timers. With
    /// `ignore_frames`, animation frames are not work — what the settle does
    /// once the page has had the frames it was given.
    bool has_pending_tasks(bool ignore_frames = false) const;
    size_t active_timer_count() const;
    /// How long until the next timer is due, measured on the loop's clock;
    /// zero when something is ready now, empty when nothing is scheduled.
    std::optional<std::chrono::milliseconds> time_until_next(std::chrono::steady_clock::time_point now,
                                                             bool ignore_frames = false) const;
    bool next_wait_is_uncharged(std::chrono::steady_clock::time_point now,
                                bool ignore_frames = false) const;
    std::optional<std::chrono::milliseconds> time_until_next() const { return time_until_next(now()); }

    /// Whether the wait `time_until_next` would take is the 4 ms nesting floor
    /// rather than a delay the page asked for: the settle budget does not pay
    /// for it (finding 1186).
    bool next_wait_is_uncharged(bool ignore_frames = false) const { return next_wait_is_uncharged(now(), ignore_frames); }

    void clear();

private:
    uint32_t m_next_id{1};
    mutable std::mutex m_mutex;
    struct QueuedCallback {
        std::function<void()> run;
        std::vector<JsRootSet> roots;
    };

    size_t turn(std::chrono::steady_clock::time_point now, bool nested);
    void run_callback(QueuedCallback& callback);
    void skip_time(std::chrono::milliseconds amount);

    std::vector<TimerTask> m_timers;
    std::deque<QueuedCallback> m_task_queue;
    std::deque<QueuedCallback> m_microtask_queue;
    std::vector<std::pair<const void*, GcRootProvider>> m_gc_root_providers;

    // Callbacks that have been taken off a queue and are running or about to
    // run still own captured values; their root sets stay listed here.
    std::vector<JsRootSet> m_in_flight_roots;
    /// [[KeptAlive]], by identity: a loop that reads one WeakRef a million
    /// times keeps one value.
    std::unordered_map<const void*, JsValue> m_kept_alive;
    uint64_t m_next_sequence{0};
    int m_drain_depth{0};
    int m_turn_depth{0};
    std::atomic<int> m_script_depth{0};
    /// The task counter of `current_task`, its value, and how deep the callbacks
    /// on the stack go: a script entered inside a callback is not a new task.
    std::atomic<uint64_t> m_task_counter{0};
    std::atomic<uint64_t> m_current_task{0};
    std::atomic<int> m_callback_depth{0};
    bool m_time_skipping{false};
    std::chrono::steady_clock::time_point m_virtual_epoch{std::chrono::steady_clock::now()};
    std::chrono::milliseconds m_clock_skew{0};
    size_t m_animation_frames_run{0};
    /// The frame a page may not run past, while a settle has a frame budget:
    /// a turn runs every timer that is due, and a page can have several frame
    /// callbacks due at once, so the budget has to be held inside the batch
    /// as well as between turns (finding 1049).
    std::optional<size_t> m_frame_limit;
    /// The frame whose callbacks are running, and the sequence bound at its
    /// start: a frame callback with a later sequence was asked for during
    /// the frame and belongs to the next one.
    std::optional<std::chrono::steady_clock::time_point> m_animation_frame_time;
    uint64_t m_animation_frame_cutoff{0};
    /// The nesting level of the timer callback running now, or 0 when no
    /// timer callback is running: a timeout created meanwhile is one level
    /// deeper, and past five deep it is given the 4 ms floor (finding 1186).
    uint32_t m_timer_nesting{0};
};

} // namespace litebird
