// Phase 1091: large element stores request collection only at a safe point.
TEST(array_storage_arms_the_owning_agents_auto_collector) {
    Heap heap;
    const size_t count = Heap::kDefaultAutoGcMinBytes / sizeof(JsValue) + 512;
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
    for (size_t i = 0; i < count + 256; ++i)
        another.object_val->array_elements.push_back(JsValue::make_number(3));
    assert(heap.take_gc_stress_request());
    assert(!heap.take_gc_stress_request());
    assert(kept.object_val->array_elements[0].to_number() == 17);
    assert(another.object_val->array_elements[count - 1].to_number() == 3);
}
