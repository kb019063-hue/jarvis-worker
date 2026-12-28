// Phase 1214: array hole bitmaps and estimated deque bookkeeping count toward automatic GC.
TEST(array_hole_bitmaps_and_deque_overhead_arm_automatic_gc) {
    // A far sparse index records 65,536 holes in the side bitmap while leaving
    // the deque empty. Enough arrays must therefore request collection from
    // bitmap bytes alone, not from cell or element growth.
    {
        Heap heap;
        heap.set_auto_gc_min_threshold(1000000);
        const size_t bitmap_words = (1u << 16) / 64;
        const size_t bitmap_bytes = bitmap_words * sizeof(uint64_t) + sizeof(JsObject::Holes);
        const size_t count = (Heap::kDefaultAutoGcMinBytes + bitmap_bytes - 1) / bitmap_bytes;
        for (size_t i = 0; i + 1 < count; ++i) {
            JsValue array = JsValue::make_object(heap.allocate_object());
            array.object_val->is_array = true;
            array.object_val->klass = ObjectClass::Array;
            assert(array.set_property("65537", JsValue::make_number(1)));
            assert(array.array_elements().empty());
            assert(!heap.take_gc_stress_request());
        }
        JsValue last = JsValue::make_object(heap.allocate_object());
        last.object_val->is_array = true;
        last.object_val->klass = ObjectClass::Array;
        assert(last.set_property("65537", JsValue::make_number(1)));
        assert(last.array_elements().empty());
        assert(heap.take_gc_stress_request());
        assert(!heap.take_gc_stress_request());
    }

    // At 64 places each array's estimated deque map includes one pointer per
    // estimated 512-byte block. The threshold must match that addition, even
    // though the element bytes alone would cross it later.
    {
        Heap heap;
        heap.set_auto_gc_min_threshold(1000000);
        constexpr size_t places = 64;
        const size_t block_places = std::max<size_t>(1, 512 / sizeof(JsValue));
        const size_t blocks = places / block_places + (places % block_places != 0);
        const size_t per_array = std::bit_floor(places) * sizeof(JsValue) + blocks * sizeof(void*);
        const size_t count = (Heap::kDefaultAutoGcMinBytes + per_array - 1) / per_array;
        for (size_t i = 0; i + 1 < count; ++i) {
            JsValue array = JsValue::make_object(heap.allocate_object());
            array.object_val->array_elements.assign(places, JsValue::make_undefined());
            assert(!heap.take_gc_stress_request());
        }
        JsValue last = JsValue::make_object(heap.allocate_object());
        last.object_val->array_elements.assign(places, JsValue::make_undefined());
        assert(heap.take_gc_stress_request());
        assert(!heap.take_gc_stress_request());
    }
}
