#include "litebird/js/EventLoop.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/dom/Element.hpp"
#include <thread>

namespace litebird {

namespace {

/// Keeps a counter raised for the lifetime of a scope, under the loop's mutex.
struct DepthScope {
    std::mutex& mutex;
    int& depth;
    DepthScope(std::mutex& m, int& d) : mutex(m), depth(d) {}       // caller has already incremented
    ~DepthScope() {
        std::lock_guard<std::mutex> lock(mutex);
        --depth;
    }
};

/// The place of a document in the document tree, as the path of frame-element
/// indices from the root down to it: the root document's path is empty, its
/// first iframe's is {0}, that iframe's first iframe's is {0, 0}. Documents
/// compare lexicographically by path, so a parent document's callbacks run
/// before its iframes' and the iframes run in the order their frame elements
/// stand in the tree, as a browser interleaves a frame's rendering steps by
/// document (finding 1711). A document with no parent -- a document a script
/// made, or one whose frame element is gone -- has the path its walk found,
/// which keeps it after the documents above it.
std::vector<std::size_t> frame_document_path(const Document* doc) {
    std::vector<std::size_t> up;
    if (!doc) return up;
    const Document* cur = doc;
    while (cur) {
        auto parent = cur->parent_document();
        if (!parent) break;
        std::size_t index = 0;
        bool found = false;
        for (const auto& el : parent->live_frame_elements()) {
            if (el && el->content_document().get() == cur) {
                found = true;
                break;
            }
            ++index;
        }
        if (!found) break;
        up.push_back(index);
        cur = parent.get();
    }
    std::reverse(up.begin(), up.end());
    return up;
}

} // namespace

namespace {
thread_local EventLoop* t_current_loop = nullptr;
}

EventLoop::EventLoop() {
    // Callbacks waiting in this loop hold script values the collector cannot
    // otherwise see.
    Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) { collect_gc_roots(roots); });
}

EventLoop::~EventLoop() {
    Heap::default_heap().remove_root_provider(this);
    if (t_current_loop == this) t_current_loop = nullptr;
}

EventLoop& EventLoop::default_loop() {
    if (t_current_loop) return *t_current_loop;
    // Leaked on purpose: callbacks queued here may own values whose
    // destructors must not run during static destruction.
    static EventLoop* s_loop = new EventLoop();
    return *s_loop;
}

void EventLoop::set_current(EventLoop* loop) {
    t_current_loop = loop;
}

std::chrono::steady_clock::time_point EventLoop::now() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return std::chrono::steady_clock::now() + m_clock_skew;
}

std::chrono::milliseconds EventLoop::clock_skew() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_clock_skew;
}

void EventLoop::skip_time(std::chrono::milliseconds amount) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_clock_skew += amount;
}

uint32_t EventLoop::set_timeout(TimerCallback cb, int delay_ms, std::vector<JsRootSet> roots) {
    std::lock_guard<std::mutex> lock(m_mutex);
    uint32_t id = m_next_id++;
    // HTML's timer initialisation steps: a timer created more than five timers
    // deep waits at least 4 ms. Without the floor a chain of zero timeouts
    // costs microseconds a turn, so a page polling the clock burns a hundred
    // thousand of them in a tenth of a second and is cut before the deadline
    // it asked for; with it the turn cost is the browser's (finding 1186).
    const uint32_t nesting = m_timer_nesting;
    int delay = std::max(0, delay_ms);
    const bool floored = nesting > 5 && delay < 4;
    if (floored) delay = 4;
    TimerTask task;
    task.id = id;
    task.trigger_time = std::chrono::steady_clock::now() + m_clock_skew + std::chrono::milliseconds(delay);
    task.zero_delay = delay <= 0;
    task.nesting_floor = floored;
    task.nesting_level = nesting + 1;
    task.is_interval = false;
    task.callback = std::move(cb);
    task.sequence = m_next_sequence++;
    task.roots = std::move(roots);
    m_timers.push_back(std::move(task));
    return id;
}

uint32_t EventLoop::set_animation_frame(TimerCallback cb, int delay_ms, std::vector<JsRootSet> roots,
                                        const Document* doc) {
    std::lock_guard<std::mutex> lock(m_mutex);
    uint32_t id = m_next_id++;
    TimerTask task;
    task.id = id;
    // Asked for during a frame, this callback belongs to the next one: its
    // wait runs from the running frame's time, not from a clock that has
    // moved on while the frame's callbacks were running.
    const auto base = m_animation_frame_time
        ? *m_animation_frame_time
        : std::chrono::steady_clock::now() + m_clock_skew;
    task.trigger_time = base + std::chrono::milliseconds(std::max(0, delay_ms));
    task.is_interval = false;
    task.is_frame = true;
    task.callback = std::move(cb);
    task.sequence = m_next_sequence++;
    task.frame_doc = doc;
    task.roots = std::move(roots);
    m_timers.push_back(std::move(task));
    return id;
}

size_t EventLoop::animation_frames_run() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_animation_frames_run;
}

bool EventLoop::begin_animation_frame(std::chrono::steady_clock::time_point now,
                                      std::vector<TimerTask>& taken) {
    taken.clear();
    std::lock_guard<std::mutex> lock(m_mutex);
    bool due = false;
    for (const auto& task : m_timers) {
        if (task.cancelled || task.consumed || !task.is_frame) continue;
        if (task.trigger_time <= now) { due = true; break; }
    }
    if (!due) return false;
    // No frame left in this settle's budget: take nothing. The callbacks
    // keep waiting -- consumed here, they would be dropped for good.
    if (m_frame_limit && m_animation_frames_run >= *m_frame_limit) return false;
    // Every waiting frame callback registered before this moment is this
    // frame, however far apart they were asked for: a callback asked for
    // five milliseconds after another was asked for was still asked for
    // before the frame, and in a browser it runs in it. Asked for during
    // the running frame (a nested turn), it belongs to the next one.
    const uint64_t cutoff = m_animation_frame_time ? m_animation_frame_cutoff : m_next_sequence;
    for (auto& task : m_timers) {
        if (task.cancelled || task.consumed || !task.is_frame) continue;
        if (task.sequence >= cutoff) continue;
        task.consumed = true;      // a frame callback fires once
        taken.push_back(task);
    }
    if (taken.empty()) return false;
    // A frame runs across the documents of the page: the callbacks of a
    // parent and of its iframes interleave by document, not in the order
    // they were asked for. Order this frame's callbacks by the place of
    // each one's document in the document tree (finding 1711); callbacks of
    // one document keep the order they were asked for. The documents are
    // alive while the frame runs -- the callbacks' roots hold them -- so
    // the walk's purge of dead frame elements is safe.
    std::stable_sort(taken.begin(), taken.end(), [](const TimerTask& a, const TimerTask& b) {
        const auto pa = frame_document_path(const_cast<Document*>(a.frame_doc));
        const auto pb = frame_document_path(const_cast<Document*>(b.frame_doc));
        return pa < pb;
    });
    ++m_animation_frames_run;      // the frame, not each callback, is counted
    m_animation_frame_time = now;
    m_animation_frame_cutoff = m_next_sequence;
    return true;
}

std::optional<std::chrono::steady_clock::time_point> EventLoop::animation_frame_time() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_animation_frame_time;
}

uint32_t EventLoop::set_interval(TimerCallback cb, int interval_ms, std::vector<JsRootSet> roots) {
    std::lock_guard<std::mutex> lock(m_mutex);
    uint32_t id = m_next_id++;
    int delay = std::max(1, interval_ms);
    // An interval created inside a timer more than five deep takes the same
    // 4 ms floor as a timeout: its first wait is the one the creating timer
    // gives it, and the repetition below raises the level again (finding 1186).
    const uint32_t nesting = m_timer_nesting;
    const bool floored = nesting > 5 && delay < 4;
    if (floored) delay = 4;
    TimerTask task;
    task.id = id;
    task.trigger_time = std::chrono::steady_clock::now() + m_clock_skew + std::chrono::milliseconds(delay);
    task.interval = std::chrono::milliseconds(delay);
    task.nesting_floor = floored;
    task.nesting_level = nesting + 1;
    task.is_interval = true;
    task.callback = std::move(cb);
    task.sequence = m_next_sequence++;
    task.roots = std::move(roots);
    m_timers.push_back(std::move(task));
    return id;
}

void EventLoop::clear_timer(uint32_t id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& t : m_timers) {
        if (t.id == id) {
            t.cancelled = true;
            break;
        }
    }
}

void EventLoop::post_task(std::function<void()> task, std::vector<JsRootSet> roots) {
    if (task) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_task_queue.push_back({std::move(task), std::move(roots)});
    }
}

void EventLoop::post_microtask(std::function<void()> microtask, std::vector<JsRootSet> roots) {
    if (microtask) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_microtask_queue.push_back({std::move(microtask), std::move(roots)});
    }
}

void EventLoop::add_gc_root_provider(const void* owner, GcRootProvider provider) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& entry : m_gc_root_providers) {
        if (entry.first == owner) {
            entry.second = std::move(provider);
            return;
        }
    }
    m_gc_root_providers.emplace_back(owner, std::move(provider));
}

void EventLoop::remove_gc_root_provider(const void* owner) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_gc_root_providers.erase(
        std::remove_if(m_gc_root_providers.begin(), m_gc_root_providers.end(),
                       [owner](const auto& e) { return e.first == owner; }),
        m_gc_root_providers.end());
}

// Called from within Heap::collect_garbage, which already holds the heap mutex;
// this only takes the event-loop mutex.
void EventLoop::collect_gc_roots(std::vector<JsValue*>& roots) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& entry : m_gc_root_providers) {
        if (entry.second) entry.second(roots);
    }
    auto add = [&roots](const std::vector<JsRootSet>& sets) {
        for (const auto& set : sets) {
            if (!set) continue;
            for (auto& value : *set) roots.push_back(&value);
        }
    };
    // Everything a queued or currently running callback captured is live.
    for (const auto& task : m_task_queue) add(task.roots);
    for (const auto& task : m_microtask_queue) add(task.roots);
    for (const auto& timer : m_timers) add(timer.roots);
    for (const auto& [identity, value] : m_kept_alive) roots.push_back(const_cast<JsValue*>(&value));
    add(m_in_flight_roots);
}

// Runs one callback with its captured values registered as in-flight roots.
// The loop is one per process unless a thread says otherwise (`set_current`),
// and a worker's script runs on its own thread against this same object: the
// enclosing task is therefore kept per thread, not in the loop. What a thread
// is in the middle of is not something another thread can be told about.
namespace {
thread_local std::vector<uint64_t> t_task_stack;
thread_local bool t_script_owned_task = false;
}  // namespace

uint64_t EventLoop::begin_task() {
    const uint64_t id = ++m_task_counter;
    t_task_stack.push_back(m_current_task.load());
    m_current_task = id;
    return id;
}

void EventLoop::end_task() {
    if (t_task_stack.empty()) return;
    m_current_task = t_task_stack.back();
    t_task_stack.pop_back();
}

int EventLoop::enter_script() {
    const int depth = ++m_script_depth;
    // A script the host starts with nothing of this loop's on the stack is a
    // task of its own; one entered from inside a callback is not.
    if (depth == 1 && m_callback_depth.load() == 0) {
        begin_task();
        t_script_owned_task = true;
    }
    return depth;
}

int EventLoop::leave_script() {
    const int depth = --m_script_depth;
    if (depth == 0 && t_script_owned_task) {
        t_script_owned_task = false;
        end_task();
    }
    return depth;
}

void EventLoop::run_callback(QueuedCallback& callback) {
    struct InFlight {
        EventLoop& loop;
        const std::vector<JsRootSet>& sets;
        InFlight(EventLoop& l, const std::vector<JsRootSet>& s) : loop(l), sets(s) {
            if (sets.empty()) return;
            std::lock_guard<std::mutex> lock(loop.m_mutex);
            for (const auto& set : sets) loop.m_in_flight_roots.push_back(set);
        }
        ~InFlight() {
            if (sets.empty()) return;
            std::lock_guard<std::mutex> lock(loop.m_mutex);
            for (const auto& set : sets) {
                // Search from the back: nested callbacks finish in LIFO order.
                for (auto it = loop.m_in_flight_roots.rbegin(); it != loop.m_in_flight_roots.rend(); ++it) {
                    if (*it == set) {
                        loop.m_in_flight_roots.erase(std::next(it).base());
                        break;
                    }
                }
            }
        }
    } in_flight(*this, callback.roots);
    struct CallbackDepth {
        std::atomic<int>& depth;
        explicit CallbackDepth(std::atomic<int>& d) : depth(d) { ++depth; }
        ~CallbackDepth() { --depth; }
    } callback_depth(m_callback_depth);

    // A callback that throws must not take the loop down with it.
    js_run_guarded(callback.run);
}

void EventLoop::keep_during_job(const JsValue& value) {
    const void* identity = value.identity();
    if (!identity) return;              // a symbol: nothing collects it
    std::lock_guard<std::mutex> lock(m_mutex);
    m_kept_alive.try_emplace(identity, value);
}

size_t EventLoop::run_microtasks(bool nested) {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_drain_depth > 0 && !nested) return 0;
        ++m_drain_depth;
    }
    DepthScope depth(m_mutex, m_drain_depth);

    size_t count = 0;
    // ClearKeptObjects, the last step of a microtask checkpoint: only once no
    // script is left on the stack, which a nested drain or a blocking `await`
    // cannot say. Declared here so that the values go with the lock off.
    std::unordered_map<const void*, JsValue> released;
    while (true) {
        QueuedCallback job;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_microtask_queue.empty()) {
                if (!nested && m_script_depth.load() == 0 && !m_kept_alive.empty()) released.swap(m_kept_alive);
                break;
            }
            job = std::move(m_microtask_queue.front());
            m_microtask_queue.pop_front();
        }
        run_callback(job);
        count++;
    }
    return count;
}

size_t EventLoop::tick(std::chrono::steady_clock::time_point now) {
    return turn(now, false);
}

size_t EventLoop::spin_once() {
    return turn(now(), true);
}

size_t EventLoop::turn(std::chrono::steady_clock::time_point now, bool nested) {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        ++m_turn_depth;
    }
    DepthScope depth(m_mutex, m_turn_depth);

    size_t executed_count = 0;

    // 1. Drain microtask queue first
    executed_count += run_microtasks(nested);

    // 2. Run the tasks that were queued before this turn started. A task queued
    //    by one of them waits for the next turn, so a task that keeps re-posting
    //    itself cannot starve the timers.
    size_t pending_tasks = 0;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        pending_tasks = m_task_queue.size();
    }
    for (size_t i = 0; i < pending_tasks; ++i) {
        QueuedCallback task;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_task_queue.empty()) break;
            task = std::move(m_task_queue.front());
            m_task_queue.pop_front();
        }
        begin_task();
        run_callback(task);
        end_task();
        executed_count++;
        // Microtask checkpoint after every task, as HTML specifies.
        executed_count += run_microtasks(nested);
    }

    // 3. Identify due timers
    std::vector<TimerTask> due_timers;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& t : m_timers) {
            if (t.cancelled || t.consumed || t.trigger_time > now) continue;
            if (t.is_frame) continue;   // taken as one frame, below
            if (t.is_interval) {
                // A repetition raises the interval's nesting level, and past
                // five deep a short interval takes the same 4 ms floor a
                // timeout does (HTML's timer initialisation steps, finding
                // 1186). The copy queued below carries the level this run
                // uses; the stored timer carries it into its next wait.
                ++t.nesting_level;
                auto step = t.interval;
                t.nesting_floor = t.nesting_level > 5 && step < std::chrono::milliseconds(4);
                if (t.nesting_floor) {
                    step = std::chrono::milliseconds(4);
                }
                t.trigger_time = now + step;
                due_timers.push_back(t);
            } else {
                due_timers.push_back(t);
                t.consumed = true;      // a one-shot fires once
            }
        }
    }

    // The frame whose callbacks are running, as it was before this turn: a
    // nested turn begins no frame of its own here, and the outer frame's
    // time is restored when the batch is done.
    std::optional<std::chrono::steady_clock::time_point> frame_time_was;
    uint64_t frame_cutoff_was = 0;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        frame_time_was = m_animation_frame_time;
        frame_cutoff_was = m_animation_frame_cutoff;
    }
    // One animation frame is every callback a page asked for before it, not
    // one callback with a due time of its own (finding 1049, and the fix
    // that follows it): begin_animation_frame takes them all as the frame
    // that is due, counts it once, and leaves the rest waiting when the
    // settle's frame budget is spent.
    {
        std::vector<TimerTask> frame_callbacks;
        if (begin_animation_frame(now, frame_callbacks)) {
            due_timers.insert(due_timers.end(),
                              std::make_move_iterator(frame_callbacks.begin()),
                              std::make_move_iterator(frame_callbacks.end()));
        }
    }

    // Timers fire in the order they come due, not the order they were set:
    // setTimeout(a, 20); setTimeout(b, 5) runs b first even when both are late.
    //
    // A zero-delay timeout is ahead of a delayed one that has come due while
    // the script ran, which is the order a browser gives: setTimeout(a10, 10);
    // burn(30); setTimeout(b0, 0) is `b0 a10`, not `a10 b0`, because a zero
    // timeout is a task the browser may run at once and a delayed one is not.
    // Without a clock of its own the loop got that for free, so it is spelled
    // out here now that a timer's due time is real (finding 1049).
    std::stable_sort(due_timers.begin(), due_timers.end(), [](const TimerTask& a, const TimerTask& b) {
        // The frame's callbacks are one frame's, and a frame runs across
        // the documents of the page: among themselves they are ordered by
        // the place of each one's document in the document tree, as a
        // browser interleaves them by document (finding 1711), not by the
        // time they were asked for. Their place among the other timers is
        // the frame's own, as before.
        if (a.is_frame && b.is_frame) {
            const auto pa = frame_document_path(const_cast<Document*>(a.frame_doc));
            const auto pb = frame_document_path(const_cast<Document*>(b.frame_doc));
            if (pa != pb) return pa < pb;
        }
        if (a.zero_delay != b.zero_delay) return a.zero_delay;
        if (a.trigger_time != b.trigger_time) return a.trigger_time < b.trigger_time;
        return a.sequence < b.sequence;
    });

    for (auto& dt : due_timers) {
        // An earlier callback in this batch may have cleared this timer.
        bool still_active = true;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (const auto& t : m_timers) {
                if (t.id == dt.id) {
                    still_active = !t.cancelled;
                    break;
                }
            }
        }
        if (!still_active || !dt.callback) continue;
        QueuedCallback callback{dt.callback, dt.roots};
        // A timer's callback runs at the timer's nesting level, so a timeout
        // it creates is one level deeper and a chain of them is slowed by the
        // 4 ms floor past five levels (finding 1186). A task that is not a
        // timer -- a MessageChannel message, a postMessage -- runs at level 0,
        // as it does in a browser: it is a task, not a timer.
        uint32_t nesting_was = 0;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            nesting_was = m_timer_nesting;
            m_timer_nesting = dt.nesting_level;
        }
        begin_task();
        run_callback(callback);
        end_task();
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_timer_nesting = nesting_was;
        }
        executed_count++;
        executed_count += run_microtasks(nested);
    }

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_animation_frame_time = frame_time_was;
        m_animation_frame_cutoff = frame_cutoff_was;
    }

    // 4. Drop finished timers. A nested turn leaves this to the outermost one,
    //    which may still need to look its due timers up.
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_turn_depth == 1) {
            m_timers.erase(
                std::remove_if(m_timers.begin(), m_timers.end(), [](const TimerTask& t) {
                    return t.cancelled || t.consumed;
                }),
                m_timers.end()
            );
        }
    }

    return executed_count;
}

bool EventLoop::has_pending_tasks(bool ignore_frames) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_task_queue.empty() || !m_microtask_queue.empty()) return true;
    for (const auto& t : m_timers) {
        if (t.cancelled || t.consumed) continue;
        if (ignore_frames && t.is_frame) continue;
        return true;
    }
    return false;
}

size_t EventLoop::active_timer_count() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    size_t count = 0;
    for (const auto& t : m_timers) {
        if (!t.cancelled && !t.consumed) count++;
    }
    return count;
}

std::optional<std::chrono::milliseconds> EventLoop::time_until_next(std::chrono::steady_clock::time_point now,
                                                                  bool ignore_frames) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_task_queue.empty() || !m_microtask_queue.empty()) {
        return std::chrono::milliseconds(0);
    }

    std::optional<std::chrono::milliseconds> min_delay;
    for (const auto& t : m_timers) {
        if (t.cancelled || t.consumed) continue;
        if (ignore_frames && t.is_frame) continue;
        // A zero-delay timeout is due at once whatever the clock says, so the
        // loop never skips past it (and a zero timeout queued ahead of a
        // delayed one keeps its place).
        if (t.zero_delay || t.trigger_time <= now) {
            return std::chrono::milliseconds(0);
        }
        // Round up: a timer 0.4 ms away is not due yet.
        auto diff = std::chrono::ceil<std::chrono::milliseconds>(t.trigger_time - now);
        if (!min_delay.has_value() || diff < *min_delay) {
            min_delay = diff;
        }
    }
    return min_delay;
}

bool EventLoop::next_wait_is_uncharged(std::chrono::steady_clock::time_point now, bool ignore_frames) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_task_queue.empty() || !m_microtask_queue.empty()) return false;
    const TimerTask* best = nullptr;
    bool charged = false;
    for (const auto& t : m_timers) {
        if (t.cancelled || t.consumed) continue;
        if (ignore_frames && t.is_frame) continue;
        // Something is ready at once, so no wait is taken and nothing is
        // charged for: it is the turn that runs next.
        if (t.zero_delay || t.trigger_time <= now) return false;
        if (!best || t.trigger_time < best->trigger_time) {
            best = &t;
            charged = !t.nesting_floor;
        } else if (t.trigger_time == best->trigger_time && !t.nesting_floor) {
            // A tie with a wait the page asked for is charged.
            charged = true;
        }
    }
    return best && !charged;
}

void EventLoop::wait_for_work(bool allow_skip) {
    auto wait = time_until_next(now());
    if (wait && wait->count() > 0 && (allow_skip || m_time_skipping)) {
        skip_time(*wait);
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

size_t EventLoop::run_until_idle(std::chrono::milliseconds budget, size_t max_callbacks,
                                 std::chrono::milliseconds wall_limit,
                                 std::optional<size_t> max_frames) {
    // What the budget is charged for: the loop time this call has skipped,
    // and nothing else. Real time a callback spends is not settle time -- a
    // 38 ms frame must not eat the 16 ms a page gets to settle -- which is
    // also what makes a page settle to the same place on a slow machine and a
    // fast one (finding 1049).
    const auto skew_at_start = clock_skew();
    const auto wall_deadline = std::chrono::steady_clock::now() + wall_limit;
    // Skipped time the nesting floor accounts for: it moves the clock a page
    // reads, but it is the cost of a turn and not a wait the page asked for,
    // so the budget is not charged for it (findings 1049 and 1186).
    std::chrono::milliseconds uncharged_skipped{0};
    size_t executed = 0;
    const size_t frames_before = animation_frames_run();
    // The frames this settle is allowed, held inside a turn as well as
    // between turns: one turn runs every timer that is due, and an animation
    // can have more than one frame callback due at the same moment.
    const auto frame_limit_was = m_frame_limit;
    if (max_frames) m_frame_limit = frames_before + *max_frames;
    struct FrameLimitGuard {
        EventLoop* loop;
        std::optional<size_t> was;
        ~FrameLimitGuard() { loop->m_frame_limit = was; }
    } frame_limit_guard{this, frame_limit_was};
    while (executed < max_callbacks && std::chrono::steady_clock::now() < wall_deadline) {
        executed += tick(now());
        // The page has had the frames it was given: a requestAnimationFrame
        // callback is no longer work, so an animation that never ends is
        // painted where it reached instead of keeping the loop alive. What is
        // still pending at once -- a zero-delay timeout, a MessageChannel
        // slice -- still runs, as it would in a browser.
        const bool frames_spent = max_frames && animation_frames_run() - frames_before >= *max_frames;
        if (!has_pending_tasks(frames_spent)) break;
        const auto current = now();
        auto wait = time_until_next(current, frames_spent);
        if (!wait) break;
        // Work that is due at once runs, in the order it came due; a page
        // that only ever re-arms itself that way is stopped by max_callbacks,
        // the same count main gives it, and nothing below it (finding 1049).
        if (wait->count() <= 0) continue;
        const auto spent = clock_skew() - skew_at_start - uncharged_skipped;
        const bool uncharged = next_wait_is_uncharged(current, frames_spent);
        // The next wait lies beyond the budget: stop, unless it is the floor,
        // which a page can neither ask for nor avoid (finding 1186).
        if (!uncharged && spent + *wait > budget) break;
        skip_time(*wait);
        if (uncharged) uncharged_skipped += *wait;
    }
    return executed;
}

void EventLoop::clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_timers.clear();
    m_task_queue.clear();
    m_microtask_queue.clear();
    m_kept_alive.clear();
}

} // namespace litebird
