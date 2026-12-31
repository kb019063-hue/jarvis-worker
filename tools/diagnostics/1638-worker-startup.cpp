// Bramble, PR 1638: bounded diagnostic, NOT an engine fix or unit-test substitute.
/* Build after `make -j2 build/litebird`:
   g++ -std=c++20 -O2 -Iinclude tools/diagnostics/1638-worker-startup.cpp \
     $(make -s --no-print-directory --eval='1638-objs:;@echo $(OBJS)' 1638-objs) \
     -o build/1638-worker-startup
*/
// Run each mode in its own process, default allocator and MALLOC_ARENA_MAX=2:
//   build/1638-worker-startup workers
//   build/1638-worker-startup realms
//   build/1638-worker-startup realms-trimmed
//   build/1638-worker-startup agents
//   build/1638-worker-startup agents-collected
// realms-trimmed additionally returns free allocator pages after a census;
// that is an isolated diagnostic intervention, not a test-runner change.
// Linux/glibc diagnostic. At most 64 constructions; 512 MiB RSS guard.
// concurrent is a controller-only mode: 32 joined warmup workers, then eight
// concurrent workers. Run it through 1638-worker-trace.py for safe isolation.
// The agents-collected arm collects ONLY its own isolated, ended realm before
// leaving its native agent. It never collects another live agent or mutates the
// worker implementation. This control is not a proposed teardown patch.
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Worker.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <atomic>
#include <mutex>
#include <cstdio>
#include <malloc.h>
#include <stdexcept>
#include <string>
#include <sys/resource.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace litebird;
using Clock = std::chrono::steady_clock;
// Used only by scratch-copy scopes made by 1638-worker-trace.py.
static std::atomic<bool> trace_enabled{false};
extern "C" bool bramble1638_tracing() { return trace_enabled.load(); }
extern "C" void bramble1638_record(const char* phase, long long wall_us,
    long long cpu_us, long minor, long major, long voluntary, long involuntary,
    long tid, long long at_us) {
    static std::mutex output;
    std::lock_guard<std::mutex> lock(output);
    std::fprintf(stderr,
        "TRACE at_us=%lld tid=%ld phase=%s wall_us=%lld cpu_us=%lld minor=%ld major=%ld voluntary=%ld involuntary=%ld\n",
        at_us, tid, phase, wall_us, cpu_us, minor, major, voluntary, involuntary);
}
namespace {
struct Timing {
    double total_ms{}, construct_ms{}, ready_ms{}, teardown_ms{}, collect_ms{};
};
double elapsed(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now()-start).count();
}
long rss_kib() {
    std::ifstream in("/proc/self/status");
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("VmRSS:", 0) == 0) return std::stol(line.substr(6));
    }
    throw std::runtime_error("cannot read Linux process RSS");
}
void check_room() {
    if (rss_kib() > 512 * 1024) throw std::runtime_error("512 MiB diagnostic RSS guard");
}
void collect_here() {
    Heap::default_heap().collect_garbage();
    Heap::default_heap().collect_garbage();
}
void census(const std::string& mode, int completed, const std::vector<Timing>& times) {
    EventLoop::default_loop().tick();
    collect_here();
    std::map<uint32_t, size_t> agents;
    size_t live_cells = 0;
    Heap::default_heap().for_each_cell([&](const JsObject& cell) {
        ++agents[cell.agent];
        ++live_cells;
    });
    const auto info = mallinfo2();
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) throw std::runtime_error("getrusage failed");
    std::cout << std::fixed << std::setprecision(3)
              << "mode=" << mode << " completed=" << completed
              << " main_cells=" << agents[0] << " foreign_agents=" << agents.size()-1
              << " foreign_cells=" << live_cells-agents[0]
              << " rss_kib=" << rss_kib() << " major_faults=" << usage.ru_majflt
              << " allocated_bytes=" << info.uordblks << " free_arena_bytes=" << info.fordblks
              << " arena_bytes=" << info.arena << " mmap_bytes=" << info.hblkhd;
    if (!times.empty()) {
        std::cout << " recent_n=" << times.size();
        const auto report = [&](const char* name, double Timing::*member) {
            std::vector<double> sorted;
            for (const auto& timing : times) sorted.push_back(timing.*member);
            std::sort(sorted.begin(), sorted.end());
            std::cout << ' ' << name << "_median_ms=" << sorted[sorted.size()/2]
                      << ' ' << name << "_max_ms=" << sorted.back();
        };
        report("total", &Timing::total_ms);
        report("construct", &Timing::construct_ms);
        report("ready", &Timing::ready_ms);
        report("teardown", &Timing::teardown_ms);
        report("collect", &Timing::collect_ms);
    }
    if (mode == "realms-trimmed") {
        const auto began = Clock::now();
        const int trimmed = malloc_trim(0);
        std::cout << " trim_result=" << trimmed << " rss_after_trim_kib=" << rss_kib()
                  << " trim_ms=" << elapsed(began);
    }
    std::cout << '\n' << std::flush;
    check_room();
}
Timing one_worker(JsInterpreter& owner) {
    Timing timing;
    const auto began = Clock::now();
    owner.eval("ready=false; w=new Worker('data:text/javascript,postMessage(1);self.close();');"
               "w.onmessage=function(e){ready=e.data===1;};");
    timing.construct_ms = elapsed(began);
    const auto until = Clock::now() + std::chrono::seconds(5);
    bool ready = false;
    while (Clock::now() < until) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
        if (owner.eval("ready").is_truthy()) { ready = true; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    timing.ready_ms = elapsed(began);
    const auto teardown = Clock::now();
    // Always join, even if the ready message was not observed.
    owner.eval("w.terminate();w=null;");
    if (!ready) throw std::runtime_error("worker ready not observed within five seconds");
    timing.teardown_ms = elapsed(teardown);
    return timing;
}
Timing one_realm(JsInterpreter& owner, const std::string& mode) {
    Timing timing;
    const uint32_t previous_agent = Heap::current_agent();
    const bool new_agent = mode == "agents" || mode == "agents-collected";
    if (new_agent) Heap::enter_new_agent();
    // This block has no escaping objects, jobs, workers, or callbacks.
    // The native agent/realm control intentionally avoids worker machinery.
    try {
        auto began = Clock::now();
        auto temporary = std::make_unique<JsInterpreter>(nullptr);
        timing.construct_ms = elapsed(began);
        began = Clock::now();
        temporary.reset();
        timing.teardown_ms = elapsed(began);
        if (mode == "agents-collected") {
            began = Clock::now();
            collect_here();
            timing.collect_ms = elapsed(began);
        }
    } catch (...) {
        Heap::join_agent(previous_agent);
        JsIntrinsics::set_current(&owner.intrinsics());
        throw;
    }
    Heap::join_agent(previous_agent);
    JsIntrinsics::set_current(&owner.intrinsics());
    return timing;
}
void concurrent_wave(JsInterpreter& owner) {
    for (int n=0; n<32; ++n) { check_room(); one_worker(owner); }
    census("concurrent-warmup", 32, {});
    bramble1638_record("trace-warmup",0,0,0,0,0,0,0,0);
    std::cout << "TRACE_GATE\n" << std::flush;
    char start{};
    if (::read(STDIN_FILENO,&start,1)!=1) throw std::runtime_error("concurrent mode needs a controller start byte");
    trace_enabled.store(true);
    const auto began = Clock::now();
    owner.eval("var done=0,sum=0;for(var i=1;i<=8;i++){(function(n){"
               "var x=new Worker('data:text/javascript,postMessage('+n+');self.close();');"
               "x.onmessage=function(e){sum+=e.data;done++;};})(i);}");
    std::cout << "TRACE_WAVE_CONSTRUCTED elapsed_ms=" << elapsed(began) << '\n' << std::flush;
    auto wait = [&](std::chrono::seconds budget) {
        const auto until = Clock::now()+budget;
        while (Clock::now()<until) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (owner.eval("done===8").is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return owner.eval("done===8").is_truthy();
    };
    const bool within = wait(std::chrono::seconds(5));
    std::cout << "TRACE_FIRST_WINDOW done=" << owner.eval("done").to_number()
              << " within_five_seconds=" << within << " elapsed_ms=" << elapsed(began) << '\n' << std::flush;
    // Diagnostic observation only: a late recovery is NOT a passing original
    // five-second assertion. The external controller must release pressure.
    const bool recovered = within || wait(std::chrono::seconds(10));
    const double sum = owner.eval("sum").to_number();
    std::cout << "TRACE_RECOVERY done=" << owner.eval("done").to_number()
              << " sum=" << sum << " elapsed_ms=" << elapsed(began) << '\n' << std::flush;
    WorkerObject::shutdown_all_workers();
    trace_enabled.store(false);
    if (!recovered || sum!=36) throw std::runtime_error("concurrent diagnostic did not recover all eight messages");
    check_room();
}
} // namespace
int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: 1638-worker-startup workers|realms|realms-trimmed|agents|agents-collected|concurrent\n";
        return 2;
    }
    const std::string mode = argv[1];
    if (mode != "workers" && mode != "realms" && mode != "realms-trimmed" && mode != "agents" && mode != "agents-collected" && mode != "concurrent") {
        std::cerr << "unknown mode\n";
        return 2;
    }
    try {
        JsInterpreter owner(nullptr);
        owner.eval("var ready=false,w=null;");
        if (mode=="concurrent") { concurrent_wave(owner); return 0; }
        std::vector<Timing> recent;
        census(mode, 0, recent);
        for (int n=1; n<=64; ++n) {
            check_room();
            const auto began = Clock::now();
            auto timing = mode == "workers" ? one_worker(owner) : one_realm(owner, mode);
            timing.total_ms = elapsed(began);
            recent.push_back(timing);
            if (n==8 || n==32 || n==64) {
                census(mode, n, recent);
                recent.clear();
            }
        }
        census(mode, 64, recent);
    } catch (const std::exception& error) {
        std::cerr << "bounded diagnostic stopped: " << error.what() << '\n';
        return 1;
    }
}
