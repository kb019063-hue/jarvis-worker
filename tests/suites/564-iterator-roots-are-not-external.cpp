// Phase 564, finding 564: js_make_iterator keeps every JavaScript root in one
// collector-visible store, so an unreachable iterator has no opaque twin that
// makes its source look externally rooted for an extra collection.
TEST(iterator_roots_are_not_external) {
    TestPage page;
    const std::string answer = page.js.eval(R"JS(
        (function () {
            var semantics = [
                Array.from([1, 2].values()).join(','),
                Array.from(new Map([[1, 2]]).entries())[0].join(':'),
                Array.from(new Set([3, 4]).values()).join(','),
                Array.from('A\uD83D\uDE00B').join(','),
                Array.from('aba'.matchAll(/a/g), function (m) { return m.index; }).join(','),
                Array.from(new FormData().entries()).length,
                Array.from(new URLSearchParams('a=1&b=2').entries(), function (p) { return p.join('='); }).join('&')
            ].join('|');
            if (semantics !== '1,2|1:2|3,4|A,\uD83D\uDE00,B|0,2|0|a=1&b=2') return 'semantics:' + semantics;

            // The source is reachable only through the iterator while gc() runs.
            var source = { 0: { marker: 'kept' }, length: 1 };
            var live = Array.prototype.values.call(source);
            source = null;
            gc();
            if (live.next().value.marker !== 'kept') return 'live-array-root';

            var key = { marker: 'map-key' };
            var map = new Map([[key, { marker: 'map-value' }]]);
            var mapIterator = map.entries();
            key = map = null;
            gc();
            var pair = mapIterator.next().value;
            if (pair[0].marker !== 'map-key' || pair[1].marker !== 'map-value') return 'live-map-root';

            function residue(make, count) {
                gc();
                gc();
                var base = gc().alive_cells;
                for (var i = 0; i < count; i++) make(i);
                return gc().alive_cells - base;
            }
            var families = [
                ['Array', function (i) { [i].values(); }],
                ['Map', function (i) { new Map([[i, { i: i }]]).entries(); }],
                ['Set', function (i) { new Set([{ i: i }]).values(); }],
                ['String', function (i) { ('x' + i)[Symbol.iterator](); }],
                ['RegExp', function () { 'aba'.matchAll(/a/g); }],
                ['FormData', function () { new FormData().entries(); }],
                ['URLSearchParams', function (i) { new URLSearchParams('x=' + i).entries(); }]
            ];
            var report = [];
            for (var f = 0; f < families.length; f++) {
                var small = residue(families[f][1], 20);
                var large = residue(families[f][1], 200);
                report.push(families[f][0] + ':' + small + '->' + large);
                if (large > small + 8) return 'retained|' + report.join('|');
            }
            return 'ok|' + report.join('|');
        })()
    )JS").to_string();
    if (answer.rfind("ok|", 0) != 0) std::cerr << "iterator root result: " << answer << "\n";
    assert(answer.rfind("ok|", 0) == 0);
}
