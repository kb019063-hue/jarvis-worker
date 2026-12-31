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
// Linux/glibc diagnostic. At most 64 sequential constructions; 512 MiB RSS guard.
// The agents-collected arm collects ONLY its own isolated, ended realm before
// leaving its native agent. It never collects another live agent or mutates the
// worker implementation. This control is not a proposed teardown patch.
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/JsOps.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <malloc.h>
#include <stdexcept>
#include <string>
#include <sys/resource.h>
#include <thread>
#include <vector>

using namespace litebird;
using Clock = std::chrono::steady_clock;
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
} // namespace
int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: 1638-worker-startup workers|realms|realms-trimmed|agents|agents-collected\n";
        return 2;
    }
    const std::string mode = argv[1];
    if (mode != "workers" && mode != "realms" && mode != "realms-trimmed" && mode != "agents" && mode != "agents-collected") {
        std::cerr << "unknown mode\n";
        return 2;
    }
    try {
        JsInterpreter owner(nullptr);
        owner.eval("var ready=false,w=null;");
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
