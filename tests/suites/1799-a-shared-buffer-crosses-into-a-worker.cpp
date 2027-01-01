// Phase 1799: a shared buffer that crosses into another agent. The message
// packet is read in the realm that receives it, so the buffer's brand has to
// survive the crossing — and the prototype it answers `instanceof` against
// has to be the receiving realm's own.
//
// This is the worker half of `1799-a-cloned-shared-buffer-keeps-its-brand`:
// there the two ends of a channel are one realm, here they are two.
TEST(a_shared_buffer_crosses_into_a_worker) {
    using namespace litebird;
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs = worker_page.js;
        wjs.eval(std::string(
            "var answer='';var worker=new Worker('data:text/javascript,'+encodeURIComponent("
            "\"self.onmessage=function(ev){var b=ev.data;postMessage(["
            "Object.prototype.toString.call(b),"
            "b instanceof SharedArrayBuffer,"
            "b.byteLength,"
            "Object.getPrototypeOf(b)===SharedArrayBuffer.prototype,"
            "Object.prototype.toString.call(new SharedArrayBuffer(1))"
            "].join('|'));};\")"
            ");worker.onmessage=function(e){answer=e.data;};"
            "worker.onerror=function(e){answer='error:'+e.message;};"
            "worker.postMessage(new SharedArrayBuffer(4));"));
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (std::chrono::steady_clock::now() < deadline &&
               wjs.eval("answer===''").is_truthy()) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        assert(wjs.eval("answer").to_string() ==
               "[object SharedArrayBuffer]|true|4|true|[object SharedArrayBuffer]");
        wjs.eval("worker.terminate();worker=null;");
        WorkerObject::shutdown_all_workers();
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    }
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
