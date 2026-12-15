// Phase 1091: large element stores request collection only at a safe point.
TEST(array_storage_arms_the_owning_agents_auto_collector) {
    Heap heap;
    const size_t count = std::bit_ceil(Heap::kDefaultAutoGcMinBytes / sizeof(JsValue) + 1);
    JsValue kept = JsValue::make_object(heap.allocate_object());
    kept.object_val->array_elements.resize(count, JsValue::make_number(17));
    assert(heap.take_gc_stress_request());
    assert(!heap.take_gc_stress_request());
    assert(kept.object_val->array_elements[count - 1].to_number() == 17);
    heap.collect_garbage({&kept});
    assert(!heap.take_gc_stress_request());
    // A live large array raises the byte budget: an equally large new one can
    // request at most one collection, instead of collecting on every push.
    JsValue another = JsValue::make_object(heap.allocate_object());
    for (size_t i = 0; i < count; ++i) {
        another.object_val->array_elements.push_back(JsValue::make_number(3));
        if (i + 1 == count / 2) assert(!heap.take_gc_stress_request());
    }
    // One live cell adds a small safety margin to the byte threshold.
    assert(!heap.take_gc_stress_request());
    JsValue extra = JsValue::make_object(heap.allocate_object());
    extra.object_val->array_elements.resize(128, JsValue::make_number(4));
    assert(heap.take_gc_stress_request());
    assert(!heap.take_gc_stress_request());
    assert(kept.object_val->array_elements[0].to_number() == 17);
    assert(another.object_val->array_elements[count - 1].to_number() == 3);
    // Non-array cells also contribute to the next byte threshold: tracing a
    // large live realm is costly even when that realm owns few array places.
    {
        Heap live_cells;
        live_cells.set_auto_gc_min_threshold(1000000);
        std::vector<JsValue> roots;
        roots.reserve(8192);
        for (size_t i = 0; i < 8192; ++i)
            roots.push_back(JsValue::make_object(live_cells.allocate_object()));
        live_cells.collect_garbage();
        JsValue first = JsValue::make_object(live_cells.allocate_object());
        first.object_val->array_elements.resize(count, JsValue::make_number(1));
        assert(!live_cells.take_gc_stress_request());
        JsValue second = JsValue::make_object(live_cells.allocate_object());
        second.object_val->array_elements.resize(count, JsValue::make_number(1));
        assert(live_cells.take_gc_stress_request());
    }
    // Array cells contribute even when their own stores are empty.
    {
        Heap live_arrays;
        live_arrays.set_auto_gc_min_threshold(1000000);
        std::vector<JsValue> roots;
        roots.reserve(65536);
        for (size_t i = 0; i < 65536; ++i) {
            JsObject* object = live_arrays.allocate_object();
            object->is_array = true;
            roots.push_back(JsValue::make_object(object));
        }
        live_arrays.collect_garbage();
        JsValue first = JsValue::make_object(live_arrays.allocate_object());
        first.object_val->array_elements.resize(count, JsValue::make_number(1));
        assert(!live_arrays.take_gc_stress_request());
        JsValue second = JsValue::make_object(live_arrays.allocate_object());
        second.object_val->array_elements.resize(count, JsValue::make_number(1));
        assert(live_arrays.take_gc_stress_request());
    }
    // The byte policy respects the same disable switch as the cell policy.
    {
        Heap disabled;
        disabled.set_auto_gc_enabled(false);
        disabled.allocate_object()->array_elements.resize(count, JsValue::make_number(1));
        assert(!disabled.take_gc_stress_request());
        disabled.set_auto_gc_enabled(true);
        disabled.allocate_object()->array_elements.resize(count, JsValue::make_number(1));
        assert(disabled.take_gc_stress_request());
    }
    // Many sub-256-place arrays must count too: the cell threshold is raised
    // deliberately so that only their storage can arm this request.
    {
        Heap many;
        many.set_auto_gc_min_threshold(1000000);
        const size_t arrays = Heap::kDefaultAutoGcMinBytes / (128 * sizeof(JsValue)) + 1;
        for (size_t i = 0; i < arrays; ++i)
            many.allocate_object()->array_elements.assign(255, JsValue::make_number(2));
        assert(many.take_gc_stress_request());
        assert(!many.take_gc_stress_request());
    }
    // Through the public array-elements accessor, including worker ownership:
    // a request for a worker must not make the page's safe point collect.
    std::atomic<int> phase{0};
    bool worker_fired = false;
    std::thread worker([&]() {
        Heap::enter_new_agent();
        JsValue value = JsValue::make_object(heap.allocate_object());
        value.object_val->is_array = true;
        value.array_elements().assign(count, JsValue::make_number(8));
        phase.store(1, std::memory_order_release);
        while (phase.load(std::memory_order_acquire) != 2) std::this_thread::yield();
        worker_fired = heap.take_gc_stress_request();
        assert(!heap.take_gc_stress_request());
    });
    while (phase.load(std::memory_order_acquire) != 1) std::this_thread::yield();
    assert(!heap.take_gc_stress_request());
    phase.store(2, std::memory_order_release);
    worker.join();
    assert(worker_fired);
    // Copying the public deque creates detached C++ storage; it must not
    // retain a pointer to a heap that can die before that copy does.
    std::unique_ptr<ArrayElements> detached;
    {
        Heap temporary;
        JsValue value = JsValue::make_object(temporary.allocate_object());
        value.object_val->is_array = true;
        value.array_elements().push_back(JsValue::make_number(7));
        detached = std::make_unique<ArrayElements>(value.array_elements());
    }
    detached->resize(count, JsValue::make_number(9));
    assert((*detached)[0].to_number() == 7);
    assert((*detached)[count - 1].to_number() == 9);
}
