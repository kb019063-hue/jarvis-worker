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
// concurrent and concurrent-ready are controller-only modes: 32 joined warmup workers, then eight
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
#include <sys/syscall.h>
#include <sys/mman.h>
#include <sys/vfs.h>
#include <sys/stat.h>
#include <cerrno>
#include <cstring>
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
// Native driver stages complement the scratch engine scopes. Inclusive times;
// recording happens after the measured end, never inside the measured span.
struct NativeTraceScope {
    const char* phase;
    Clock::time_point start = Clock::now();
    rusage before{};
    bool active;
    explicit NativeTraceScope(const char* name): phase(name), active(getrusage(RUSAGE_THREAD,&before)==0) {}
    ~NativeTraceScope() {
        rusage after{};
        if (!active || getrusage(RUSAGE_THREAD,&after)!=0) return;
        const auto end = Clock::now();
        const auto cpu = [](const rusage& r) {
            return (r.ru_utime.tv_sec+r.ru_stime.tv_sec)*1000000LL+r.ru_utime.tv_usec+r.ru_stime.tv_usec;
        };
        bramble1638_record(phase,std::chrono::duration_cast<std::chrono::microseconds>(end-start).count(),
            cpu(after)-cpu(before),after.ru_minflt-before.ru_minflt,after.ru_majflt-before.ru_majflt,
            after.ru_nvcsw-before.ru_nvcsw,after.ru_nivcsw-before.ru_nivcsw,syscall(SYS_gettid),
            std::chrono::duration_cast<std::chrono::microseconds>(end.time_since_epoch()).count());
    }
};
long rss_kib();
// Reclaim experiment only: anonymous charge stays well below the controller's
// 512 MiB hard cap. A regular-file mapping supplies reclaimable cache instead
// of forcing anonymous OOM. Neither mapping escapes this driver process.
class ReclaimLoad {
    static constexpr size_t MiB = 1024*1024;
    static constexpr size_t bytes = 256*MiB;
    const size_t anonymous_bytes;
    void* anonymous = MAP_FAILED;
    void* file = MAP_FAILED;
    int fd = -1;
    std::jthread reader;
    std::atomic<size_t> scanned{0};
    std::atomic<unsigned long long> checksum{0};
    void release() {
        stop();
        if (file!=MAP_FAILED) { munmap(file,bytes); file=MAP_FAILED; }
        if (fd>=0) { close(fd); fd=-1; }
        if (anonymous!=MAP_FAILED) { munmap(anonymous,anonymous_bytes); anonymous=MAP_FAILED; }
    }
    static void require(bool ok, const char* what) {
        if (!ok) throw std::runtime_error(std::string(what)+": "+std::strerror(errno));
    }
public:
    explicit ReclaimLoad(size_t anonymous_mib):anonymous_bytes(anonymous_mib*MiB) {
        if (anonymous_mib!=256 && anonymous_mib!=352)
            throw std::runtime_error("unknown bounded reclaim profile");
        // Reserve at least 32 MiB beyond pre-load RSS and the ballast. The
        // cgroup ceiling and watchdog still bound any unexpected growth.
        if (static_cast<size_t>(rss_kib())*1024+anonymous_bytes+32*MiB>512*MiB)
            throw std::runtime_error("insufficient anonymous headroom for reclaim control");
        try {
            anonymous=mmap(nullptr,anonymous_bytes,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
            require(anonymous!=MAP_FAILED,"anonymous ballast mmap");
            for (size_t offset=0; offset<anonymous_bytes; offset+=4096)
                static_cast<volatile char*>(anonymous)[offset]=1;
            char name[]="build/bramble1638-trace/reclaim-XXXXXX";
            fd=mkstemp(name);
            require(fd>=0,"regular-file working set create");
            // Unlink immediately: no large fixture is left after kill or error.
            if (unlink(name)!=0) {
                const int saved=errno; close(fd); fd=-1; errno=saved;
                throw std::runtime_error("cannot unlink diagnostic working set");
            }
            struct stat status{};
            struct statfs fs{};
            require(fstat(fd,&status)==0 && S_ISREG(status.st_mode),"working set not regular");
            require(fstatfs(fd,&fs)==0,"working set filesystem");
            // tmpfs/ramfs would turn the intended reclaimable file cache into
            // unswappable memory under this swap-zero control.
            if (fs.f_type==0x01021994 || fs.f_type==0x858458f6)
                throw std::runtime_error("reclaim control requires disk-backed regular storage, not tmpfs/ramfs");
            require(ftruncate(fd,bytes)==0,"working set size");
            file=mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
            require(file!=MAP_FAILED,"file working set mmap");
            for (size_t offset=0; offset<bytes; offset+=4096)
                static_cast<volatile char*>(file)[offset]=1;
            require(msync(file,bytes,MS_SYNC)==0,"working set initial writeback");
            require(mprotect(file,bytes,PROT_READ)==0,"working set read protection");
            // Drop PTEs, not the file cache; the timed reader must refault its
            // working set while the hard cap reclaims cache as needed.
            require(madvise(file,bytes,MADV_DONTNEED)==0,"working set PTE reset");
        } catch (...) { release(); throw; }
    }
    void start() {
        std::cout << "TRACE_RECLAIM_ACTIVE anonymous_bytes=" << anonymous_bytes
                  << " file_bytes=" << bytes << " max_scan_bytes=" << 2*bytes
                  << " duration_limit_s=6\n" << std::flush;
        reader=std::jthread([this](std::stop_token stop) {
            const auto deadline=Clock::now()+std::chrono::seconds(6);
            // At most 512 MiB scanned, paced at <=100 MiB/s, not an I/O stress
            // benchmark. Warm preparation is outside the message timing window.
            for (size_t block=0; block<2*bytes && !stop.stop_requested() && Clock::now()<deadline; block+=MiB) {
                unsigned long long sum=0;
                for (size_t offset=0; offset<MiB; offset+=4096)
                    sum+=static_cast<volatile const unsigned char*>(file)[(block%bytes)+offset];
                checksum.fetch_add(sum);
                scanned.fetch_add(MiB);
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        });
    }
    void stop() {
        if (reader.joinable()) { reader.request_stop(); reader.join(); }
    }
    void report() {
        stop();
        std::cout << "TRACE_RECLAIM_STOP scanned_bytes=" << scanned.load()
                  << " checksum=" << checksum.load() << '\n' << std::flush;
    }
    ~ReclaimLoad() { release(); }
};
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
void concurrent_wave(JsInterpreter& owner, bool prestarted, size_t reclaim_mib) {
    for (int n=0; n<32; ++n) { check_room(); one_worker(owner); }
    census("concurrent-warmup", 32, {});
    bramble1638_record("trace-warmup",0,0,0,0,0,0,0,0);
    std::cout << "TRACE_GATE\n" << std::flush;
    char start{};
    if (::read(STDIN_FILENO,&start,1)!=1) throw std::runtime_error("concurrent mode needs a controller start byte");
    trace_enabled.store(true);
    auto wait_for = [&](const char* condition, std::chrono::seconds budget) {
        const auto until = Clock::now()+budget;
        while (Clock::now()<until) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (owner.eval(condition).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return owner.eval(condition).is_truthy();
    };
    std::unique_ptr<ReclaimLoad> load;
    if (reclaim_mib && !prestarted) {
        load=std::make_unique<ReclaimLoad>(reclaim_mib);
        load->start();
    }
    const auto began = Clock::now();
    if (prestarted) {
        owner.eval("var done=0,sum=0,readyCount=0,xs=[];for(var i=1;i<=8;i++){"
                   "var x=new Worker('data:text/javascript,onmessage=function(e){postMessage(e.data);self.close();};postMessage(0);');"
                   "x.onmessage=function(e){if(e.data===0){readyCount++;}else{sum+=e.data;done++;}};xs.push(x);}");
        if (!wait_for("readyCount===8",std::chrono::seconds(5)))
            throw std::runtime_error("prestarted control did not become ready before pressure");
        std::cout << "TRACE_READY count=" << owner.eval("readyCount").to_number()
                  << " elapsed_ms=" << elapsed(began) << '\n' << std::flush;
    } else {
        owner.eval("var done=0,sum=0;for(var i=1;i<=8;i++){(function(n){"
                   "var x=new Worker('data:text/javascript,postMessage('+n+');self.close();');"
                   "x.onmessage=function(e){sum+=e.data;done++;};})(i);}");
    }
    if (reclaim_mib && prestarted) {
        load=std::make_unique<ReclaimLoad>(reclaim_mib);
        load->start();
    }
    std::cout << "TRACE_WAVE_CONSTRUCTED elapsed_ms=" << elapsed(began) << '\n' << std::flush;
    const auto observed = prestarted ? Clock::now() : began;
    if (prestarted) {
        // Only this new arm waits for an explicit pressure-activation ACK.
        // Preserve the earlier startup-wave timing boundary for comparison.
        char dispatch{};
        if (::read(STDIN_FILENO,&dispatch,1)!=1 || dispatch!='D')
            throw std::runtime_error("prestarted mode needs a controller dispatch byte");
    }
    if (prestarted) {
        NativeTraceScope send("owner-send-wave");
        owner.eval("for(var i=0;i<8;i++){xs[i].postMessage(i+1);}");
    }
    const auto wait = [&](std::chrono::seconds budget) { return wait_for("done===8",budget); };
    const double submitted_ms = elapsed(observed);
    const bool within = wait(std::chrono::seconds(5));
    const double first_done = owner.eval("done").to_number();
    const double first_ms = elapsed(observed);
    std::cout << "TRACE_FIRST_WINDOW done=" << first_done
              << " helper_satisfied=" << within << " elapsed_ms=" << first_ms
              << " end_to_end_within_five_seconds=" << (within && first_ms<=5000)
              << " submit_ms=" << submitted_ms << '\n' << std::flush;
    // Diagnostic observation only: a late recovery is NOT a passing original
    // nominal five-second helper. Its tick/eval calls may themselves overshoot.
    // The external controller must release pressure.
    const bool recovered = within || wait(std::chrono::seconds(10));
    const double sum = owner.eval("sum").to_number();
    std::cout << "TRACE_RECOVERY done=" << owner.eval("done").to_number()
              << " sum=" << sum << " elapsed_ms=" << elapsed(observed) << '\n' << std::flush;
    if (load) {
        load->report();
        NativeTraceScope release("reclaim-release");
        load.reset();
    }
    { NativeTraceScope shutdown("shutdown-all-workers"); WorkerObject::shutdown_all_workers(); }
    trace_enabled.store(false);
    if (!recovered || sum!=36) throw std::runtime_error("concurrent diagnostic did not recover all eight messages");
    check_room();
}
} // namespace
int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) {
        std::cerr << "usage: 1638-worker-startup workers|realms|realms-trimmed|agents|agents-collected|concurrent|concurrent-ready [--reclaim|--reclaim-tight]\n";
        return 2;
    }
    const std::string mode = argv[1];
    if (mode != "workers" && mode != "realms" && mode != "realms-trimmed" && mode != "agents" && mode != "agents-collected" && mode != "concurrent" && mode != "concurrent-ready") {
        std::cerr << "unknown mode\n";
        return 2;
    }
    const bool reclaim = argc==3;
    if (reclaim && ((std::string(argv[2])!="--reclaim" && std::string(argv[2])!="--reclaim-tight") || (mode!="concurrent" && mode!="concurrent-ready"))) {
        std::cerr << "--reclaim is only valid for controller-only concurrent modes\n";
        return 2;
    }
    try {
        if (mode=="concurrent" || mode=="concurrent-ready") {
            auto owner = std::make_unique<JsInterpreter>(nullptr);
            owner->eval("var ready=false,w=null;");
            concurrent_wave(*owner, mode=="concurrent-ready",reclaim ? (std::string(argv[2])=="--reclaim-tight" ? 352 : 256) : 0);
            { NativeTraceScope destroy("owner-destruction"); owner.reset(); }
            return 0;
        }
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
