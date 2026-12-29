// Phase 1442, finding 1442: `Intl.Segmenter` with granularity `"grapheme"`.
//
// The oracle is Node v22.22.3 (ICU 78.2, Unicode 17.0). Every expected cluster
// and offset below was read from its segmenter: the fixed cases cover CRLF,
// combining marks, Devanagari and Bengali conjuncts (GB9c), Hangul jamo and
// LV/LVT syllables (GB6-GB8), ZWJ emoji, flags, a skin tone, a keycap, and lone
// surrogates, and 40 seeded strings add a random sample. `word` (Phase 1551) and
// `sentence` (Phase 1578) are built now, so the rows that said they threw a
// RangeError say what they answer instead.
TEST(intl_segmenter_segments_graphemes_as_node_does) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    const std::string script = R"JS((function () {
            const failures = [];
            const eq = (what, got, want) => {
                if (got !== want) failures.push(what + ': got ' + JSON.stringify(got) + ' want ' + JSON.stringify(want));
            };
            const threw = (Ctor, fn) => {
                try { fn(); return 'no throw'; } catch (e) { return e instanceof Ctor ? 'ok' : 'threw ' + e; }
            };

            // ---- every case: the clusters, then containing(k) at every offset ----
            const seg = new Intl.Segmenter('en-US', { granularity: 'grapheme' });
            const cases = [
        ["", []],
        ["abc", [[0,"a"],[1,"b"],[2,"c"]]],
        ["e\u0301x", [[0,"e\u0301"],[2,"x"]]],
        ["\r\nA", [[0,"\r\n"],[2,"A"]]],
        ["\u0001A", [[0,"\u0001"],[1,"A"]]],
        ["\u0915\u094d\u0937", [[0,"\u0915\u094d\u0937"]]],
        ["\u0915\u0937", [[0,"\u0915"],[1,"\u0937"]]],
        ["\u0995\u09cd\u09b7", [[0,"\u0995\u09cd\u09b7"]]],
        ["\u0915\u094d\u0937\u0915", [[0,"\u0915\u094d\u0937"],[3,"\u0915"]]],
        ["\u1100\u1161\u11a8", [[0,"\u1100\u1161\u11a8"]]],
        ["\u1100\uac00", [[0,"\u1100\uac00"]]],
        ["\uac00\u1161", [[0,"\uac00\u1161"]]],
        ["\uac00\u11a8", [[0,"\uac00\u11a8"]]],
        ["\uac01\u11a8", [[0,"\uac01\u11a8"]]],
        ["\u11a8\u1161", [[0,"\u11a8"],[1,"\u1161"]]],
        ["\uac00\uac01\u1100", [[0,"\uac00"],[1,"\uac01"],[2,"\u1100"]]],
        ["\ud55c\uad6d\uc5b4", [[0,"\ud55c"],[1,"\uad6d"],[2,"\uc5b4"]]],
        ["\u2764\ufe0f", [[0,"\u2764\ufe0f"]]],
        ["\ud83d\udc4d\ud83c\udffd", [[0,"\ud83d\udc4d\ud83c\udffd"]]],
        ["\ud83d\udc68\u200d\ud83d\udc69\u200d\ud83d\udc67", [[0,"\ud83d\udc68\u200d\ud83d\udc69\u200d\ud83d\udc67"]]],
        ["\ud83c\uddfa\ud83c\uddf8\ud83c\uddeb\ud83c\uddf7\ud83c\udde9\ud83c\uddea", [[0,"\ud83c\uddfa\ud83c\uddf8"],[4,"\ud83c\uddeb\ud83c\uddf7"],[8,"\ud83c\udde9\ud83c\uddea"]]],
        ["\ud800a", [[0,"\ud800"],[1,"a"]]],
        ["\ude00b", [[0,"\ude00"],[1,"b"]]],
        ["x\ud83d\ude00\u0301y", [[0,"x"],[1,"\ud83d\ude00\u0301"],[4,"y"]]],
        ["a\u0903", [[0,"a\u0903"]]],
        ["\u0e01\u0e33", [[0,"\u0e01\u0e33"]]],
        ["a\u200db", [[0,"a\u200d"],[2,"b"]]],
        ["\uac01\u09b7\n", [[0,"\uac01"],[1,"\u09b7"],[2,"\n"]]],
        ["\n", [[0,"\n"]]],
        ["\ud83d\udc4d\ud83c\udffd\n\u0903", [[0,"\ud83d\udc4d\ud83c\udffd"],[4,"\n"],[5,"\u0903"]]],
        ["\ud83d\udc4d\ud83c\udffd\u094d\u094d\ud83d\udc4d\ud83c\udffd", [[0,"\ud83d\udc4d\ud83c\udffd\u094d\u094d"],[6,"\ud83d\udc4d\ud83c\udffd"]]],
        ["\u094d", [[0,"\u094d"]]],
        ["\u0903", [[0,"\u0903"]]],
        ["\uac01\u0903\n\ud83d\udc4d\ud83c\udffd\uac01\u094d", [[0,"\uac01\u0903"],[2,"\n"],[3,"\ud83d\udc4d\ud83c\udffd"],[7,"\uac01\u094d"]]],
        ["\ud83d\udc4d\ud83c\udffd\ud83d\udc4d\ud83c\udffd\u1100\u09b7\u0903", [[0,"\ud83d\udc4d\ud83c\udffd"],[4,"\ud83d\udc4d\ud83c\udffd"],[8,"\u1100"],[9,"\u09b7\u0903"]]],
        ["\u0903\u0903\u094d\u0903\n", [[0,"\u0903\u0903\u094d\u0903"],[4,"\n"]]],
        ["\u09b7\u0903", [[0,"\u09b7\u0903"]]],
        ["\u094d\n\u1100\ud83d\udc4d\ud83c\udffd\uac01\u094d\u09b7", [[0,"\u094d"],[1,"\n"],[2,"\u1100"],[3,"\ud83d\udc4d\ud83c\udffd"],[7,"\uac01\u094d"],[9,"\u09b7"]]],
        ["\u094d\u1100", [[0,"\u094d"],[1,"\u1100"]]],
        ["\uac01\u1100\uac01\u0903", [[0,"\uac01"],[1,"\u1100\uac01\u0903"]]],
        ["\u09b7\uac01\n", [[0,"\u09b7"],[1,"\uac01"],[2,"\n"]]],
        ["\u09b7\u09b7\u09b7\u0903\ud83d\udc4d\ud83c\udffd", [[0,"\u09b7"],[1,"\u09b7"],[2,"\u09b7\u0903"],[4,"\ud83d\udc4d\ud83c\udffd"]]],
        ["\u0903\u1100\n\u0903\uac01\ud83d\udc4d\ud83c\udffd\n", [[0,"\u0903"],[1,"\u1100"],[2,"\n"],[3,"\u0903"],[4,"\uac01"],[5,"\ud83d\udc4d\ud83c\udffd"],[9,"\n"]]],
        ["\u09b7\u094d\uac01\n", [[0,"\u09b7\u094d"],[2,"\uac01"],[3,"\n"]]],
        ["\u0903\u09b7\ud83d\udc4d\ud83c\udffd", [[0,"\u0903"],[1,"\u09b7"],[2,"\ud83d\udc4d\ud83c\udffd"]]],
        ["\n\uac01\u1100\u0903\u09b7", [[0,"\n"],[1,"\uac01"],[2,"\u1100\u0903"],[4,"\u09b7"]]],
        ["\u094d\ud83d\udc4d\ud83c\udffd\n\u0903", [[0,"\u094d"],[1,"\ud83d\udc4d\ud83c\udffd"],[5,"\n"],[6,"\u0903"]]],
        ["\uac01\u094d\uac01\u09b7", [[0,"\uac01\u094d"],[2,"\uac01"],[3,"\u09b7"]]],
        ["\uac01", [[0,"\uac01"]]],
        ["\uac01\u0903", [[0,"\uac01\u0903"]]],
        ["\ud83d\udc4d\ud83c\udffd\u1100\ud83d\udc4d\ud83c\udffd\u1100\u09b7", [[0,"\ud83d\udc4d\ud83c\udffd"],[4,"\u1100"],[5,"\ud83d\udc4d\ud83c\udffd"],[9,"\u1100"],[10,"\u09b7"]]],
        ["\u09b7\n\u1100", [[0,"\u09b7"],[1,"\n"],[2,"\u1100"]]],
        ["\n\u1100\u09b7\u0903\u0903\u094d", [[0,"\n"],[1,"\u1100"],[2,"\u09b7\u0903\u0903\u094d"]]],
        ["\ud83d\udc4d\ud83c\udffd\u09b7", [[0,"\ud83d\udc4d\ud83c\udffd"],[4,"\u09b7"]]],
        ["\u094d\u1100\u094d", [[0,"\u094d"],[1,"\u1100\u094d"]]],
        ["\u0903\ud83d\udc4d\ud83c\udffd\uac01\u09b7\u0903", [[0,"\u0903"],[1,"\ud83d\udc4d\ud83c\udffd"],[5,"\uac01"],[6,"\u09b7\u0903"]]],
        ["\uac01\u09b7", [[0,"\uac01"],[1,"\u09b7"]]],
        ["\u094d\u0903\uac01", [[0,"\u094d\u0903"],[2,"\uac01"]]],
        ["\n\uac01\u0903\uac01", [[0,"\n"],[1,"\uac01\u0903"],[3,"\uac01"]]],
        ["\n\uac01\n\u094d", [[0,"\n"],[1,"\uac01"],[2,"\n"],[3,"\u094d"]]],
        ["\u09b7\u09b7\u0903\uac01\u09b7\u09b7", [[0,"\u09b7"],[1,"\u09b7\u0903"],[3,"\uac01"],[4,"\u09b7"],[5,"\u09b7"]]],
        ["\ud83d\udc4d\ud83c\udffd\u094d", [[0,"\ud83d\udc4d\ud83c\udffd\u094d"]]],
        ["\uac01\ud83d\udc4d\ud83c\udffd\u09b7", [[0,"\uac01"],[1,"\ud83d\udc4d\ud83c\udffd"],[5,"\u09b7"]]],
        ["\u1100\u094d\u0903\u094d\uac01\u094d", [[0,"\u1100\u094d\u0903\u094d"],[4,"\uac01\u094d"]]],
        ["\n", [[0,"\n"]]],
        ["\u09b7\u1100\u1100\u09b7\u0903\u1100\uac01", [[0,"\u09b7"],[1,"\u1100\u1100"],[3,"\u09b7\u0903"],[5,"\u1100\uac01"]]],
        ["\u0903\ud83d\udc4d\ud83c\udffd\n", [[0,"\u0903"],[1,"\ud83d\udc4d\ud83c\udffd"],[5,"\n"]]],
            ];
            cases.forEach(([input, want], n) => {
                const got = [];
                for (const part of seg.segment(input)) got.push([part.index, part.segment]);
                eq('case ' + n + ' clusters', JSON.stringify(got), JSON.stringify(want));
                const segments = seg.segment(input);
                for (let k = -1; k <= input.length; k++) {
                    const c = segments.containing(k);
                    let wanted = undefined;
                    if (k >= 0 && k < input.length) {
                        for (const [i, s] of want) if (i <= k) wanted = [i, s];
                    }
                    eq('case ' + n + ' containing(' + k + ')',
                       JSON.stringify(c === undefined ? undefined : [c.index, c.segment]), JSON.stringify(wanted));
                }
            });

            // ---- the cluster object and the iterator ----------------------
            const data = seg.segment('ab')[Symbol.iterator]().next().value;
            eq('segment data keys', Object.keys(data).join(','), 'segment,index,input');
            eq('segment data input', data.input, 'ab');
            const it = seg.segment('xy')[Symbol.iterator]();
            eq('iterator tag', Object.prototype.toString.call(it), '[object Segmenter String Iterator]');
            eq('iterator is iterable', it[Symbol.iterator]() === it, true);
            eq('iterator done', JSON.stringify([it.next().done, it.next().done, it.next().done]), '[false,false,true]');
            eq('empty input yields nothing', [...seg.segment('')].length, 0);
            eq('containing on empty input', seg.segment('').containing(0), undefined);

            // ---- containing(): its argument, and its out-of-range answers ---
            const two = seg.segment('ab');
            eq('containing() is index 0', two.containing().index, 0);
            eq('containing(NaN) is index 0', two.containing(NaN).segment, 'a');
            eq('containing("1")', two.containing('1').segment, 'b');
            eq('containing(1.9)', two.containing(1.9).segment, 'b');
            eq('containing(-1)', two.containing(-1), undefined);
            eq('containing(2)', two.containing(2), undefined);
            eq('segment(12) is "12" → 1', seg.segment(12).containing(0).segment, '1');
            eq('segment(undefined) is "undefined"', seg.segment(undefined).containing(0).segment, 'u');

            // ---- granularity: grapheme is the one that works ----------------
            eq('grapheme resolves', new Intl.Segmenter('en', { granularity: 'grapheme' }).resolvedOptions().granularity, 'grapheme');
            eq('default granularity', new Intl.Segmenter().resolvedOptions().granularity, 'grapheme');
            // Phase 1551 added `word`; before it this row said RangeError.
            eq('word resolves', new Intl.Segmenter('en', { granularity: 'word' }).resolvedOptions().granularity, 'word');
            // Phase 1578 added `sentence`; before it this row said RangeError.
            eq('sentence resolves', new Intl.Segmenter('en', { granularity: 'sentence' }).resolvedOptions().granularity, 'sentence');
            eq('unknown throws RangeError', threw(RangeError, () => new Intl.Segmenter('en', { granularity: 'bogus' })), 'ok');
            eq('non-object options throw TypeError', threw(TypeError, () => new Intl.Segmenter('en', 5)), 'ok');
            eq('a call without new throws TypeError', threw(TypeError, () => Intl.Segmenter('en')), 'ok');

            // ---- resolvedOptions, the constructor and the tags -------------
            eq('resolvedOptions keys', Object.keys(new Intl.Segmenter().resolvedOptions()).join(','), 'locale,granularity');
            eq('default locale', new Intl.Segmenter().resolvedOptions().locale, 'en-US');
            eq('locale en-GB', new Intl.Segmenter('en-GB').resolvedOptions().locale, 'en-GB');
            eq('constructor name', Intl.Segmenter.name, 'Segmenter');
            eq('constructor length', Intl.Segmenter.length, 0);
            eq('segmenter tag', Object.prototype.toString.call(new Intl.Segmenter()), '[object Intl.Segmenter]');
            eq('segments tag', Object.prototype.toString.call(seg.segment('a')), '[object Object]');
            eq('supportedLocalesOf', JSON.stringify(Intl.Segmenter.supportedLocalesOf(['en-US', 'xx-ZZ'])), '["en-US"]');
            eq('containing is a function', typeof Object.getPrototypeOf(seg.segment('a')).containing, 'function');

            // ---- repeated use: the realm's Segmenter prototypes stay live --
            let churn = 0;
            for (let r = 0; r < 4000; r++) {
                const s = seg.segment('ab\u0301c');
                churn += s.containing(1).index;
                const junk = [];
                for (let j = 0; j < 20; j++) junk.push({ j, r });
                churn += junk.length - 20;
            }
            eq('churn after many segments', churn, 4000 * 1);

            if (failures.length) return 'FAIL ' + failures.join(' | ');
            return 'ok';
        })()
    )JS";

    const std::string result = js.eval(script).to_string();
    if (result != "ok") {
        std::cerr << "Intl.Segmenter suite: " << result << "\n";
    }
    assert(result == "ok");
}
