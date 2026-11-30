// Phase 607, finding 607: source records belong to a parse occurrence.
TEST(json_reviver_moved_containers_do_not_recover_descendant_sources) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var failures = [], checks = 0;
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            var fixtures = [
                ['{"leaf":1.00}', ['1.00']],
                ['[1.00]', ['1.00']],
                ['{"branch":{"leaf":-0e1}}', ['-0e1']],
                ['[[["\\u0061"]]]', ['"\\u0061"']],
                ['{"branch":[{"leaf":true},null,"text"]}', ['true', 'null', '"text"']],
                ['[{"leaf":1e9999},false,{"branch":[2.50]}]', ['1e9999', 'false', '2.50']]
            ];
            [false, true].forEach(function (array) {
                [0, 1, 2].forEach(function (wrap) {
                    fixtures.forEach(function (fixture, index) {
                        check((array ? 'array' : 'object') + ' move wrapper ' + wrap + ' fixture ' + index, function () {
                            var text = array ? '[1234567890,' + fixture[0] + ',{}]' :
                                '{"start":1234567890,"from":' + fixture[0] + ',"to":{}}';
                            var holder, original, phase = 0, before = [], after = [], contexts = [], bad = false, collected = false;
                            var start = array ? '0' : 'start', from = array ? '1' : 'from', to = array ? '2' : 'to';
                            var result = JSON.parse(text, function (key, value, context) {
                                if (!holder && key === start && value === 1234567890) {
                                    holder = this; original = this[from];
                                    this[to] = wrap === 0 ? original : wrap === 1 ? { copy: original } : [{ copy: original }];
                                    return value;
                                }
                                if (holder) {
                                    if (Object.getPrototypeOf(context) !== Object.prototype) bad = true;
                                    if (contexts.indexOf(context) !== -1) bad = true;
                                    contexts.push(context);
                                    if (value === null || typeof value !== 'object') {
                                        if (phase === 0) before.push(context.source);
                                        else {
                                            after.push(context.source);
                                            if ('source' in context || Object.keys(context).length !== 0) bad = true;
                                        }
                                    } else if ('source' in context) bad = true;
                                    if (this === holder && key === from) phase = 1;
                                    if (phase && !collected && typeof gc === 'function') { collected = true; gc(); }
                                }
                                return value;
                            });
                            var moved = wrap === 0 ? result[to] : wrap === 1 ? result[to].copy : result[to][0].copy;
                            return !bad && holder === result && result[from] === original && moved === original &&
                                before.join('|') === fixture[1].join('|') && after.length === fixture[1].length &&
                                after.every(function (source) { return source === undefined; });
                        });
                    });
                });
            });
            check('moving a later parsed object earlier does not consume its original record', function () {
                var seen = [], holder;
                JSON.parse('{"start":0,"to":{},"from":{"leaf":1.00}}', function (key, value, context) {
                    if (key === 'start') { holder = this; this.to = this.from; }
                    if (key === 'leaf') seen.push(Object.prototype.hasOwnProperty.call(context, 'source') ? context.source : 'absent');
                    return value;
                });
                return holder.to === holder.from && seen.join(',') === 'absent,1.00';
            });
            check('restoring the original ancestor preserves its descendant sources', function () {
                var source;
                JSON.parse('{"start":0,"to":{"leaf":2.00}}', function (key, value, context) {
                    if (key === 'start') { var original = this.to; this.to = {}; this.to = original; }
                    if (key === 'leaf') source = context.source;
                    return value;
                });
                return source === '2.00';
            });
            check('fresh replacement has no source even when primitive values match', function () {
                var context;
                JSON.parse('{"start":0,"to":{"leaf":2.00}}', function (key, value, c) {
                    if (key === 'start') this.to = { leaf: 2 };
                    if (key === 'leaf') context = c;
                    return value;
                });
                return !('source' in context);
            });
            check('unchanged sibling still receives its source after an invalidated branch', function () {
                var values = [], root;
                JSON.parse('{"from":{"leaf":3.00},"to":{},"last":4.00}', function (key, value, context) {
                    if (key === 'from') { root = this; this.to = value; }
                    if (key === 'leaf' || key === 'last') values.push(context.source === undefined ? 'absent' : context.source);
                    return value;
                });
                return root.from === root.to && values.join(',') === '3.00,absent,4.00';
            });
            check('nested JSON.parse has independent source eligibility', function () {
                var seen = [], inner;
                JSON.parse('{"from":{"leaf":3.00},"to":{}}', function (key, value, context) {
                    if (key === 'from') this.to = value;
                    if (key === 'leaf') {
                        inner = JSON.parse('5.00', function (k, v, c) { return c.source; });
                        seen.push(context.source === undefined ? 'absent' : context.source);
                    }
                    return value;
                });
                return inner === '5.00' && seen.join(',') === '3.00,absent';
            });
            check('throw in moved descendant preserves exception identity', function () {
                var visits = 0, marker = {}, error;
                try {
                    JSON.parse('{"from":{"leaf":3},"to":{}}', function (key, value, context) {
                        if (key === 'from') this.to = value;
                        if (key === 'leaf' && ++visits === 2) {
                            if ('source' in context) throw 'stale source';
                            throw marker;
                        }
                        return value;
                    });
                } catch (e) { error = e; }
                return visits === 2 && error === marker;
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 42") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 42");
}
