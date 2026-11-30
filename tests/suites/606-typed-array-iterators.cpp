// Phase 606, finding 606: typed arrays share the Array Iterator prototype.
TEST(typed_array_iterators_share_array_iterator_prototype) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
      var failures = [];
      function same(n, a, b) { if (a !== b) failures.push(n + ':' + String(a) + ' != ' + String(b)); }
      function typeError(n, fn) { try { fn(); failures.push(n + ':no throw'); } catch (e) { if (Object.getPrototypeOf(e) !== TypeError.prototype) failures.push(n + ':wrong error'); } }
      try {
        var a = new Uint8Array([3, 7]);
        var proto = Object.getPrototypeOf([][Symbol.iterator]());
        var v = a.values(), k = a.keys(), e = a.entries();
        same('prototype values', Object.getPrototypeOf(v), proto);
        same('prototype keys', Object.getPrototypeOf(k), proto);
        same('prototype entries', Object.getPrototypeOf(e), proto);
        same('no own next', Object.prototype.hasOwnProperty.call(v, 'next'), false);
        same('tag', Object.prototype.toString.call(v), '[object Array Iterator]');
        same('iterator self', v[Symbol.iterator](), v);
        var taProto = Object.getPrototypeOf(Uint8Array.prototype);
        same('values alias', taProto[Symbol.iterator], taProto.values);
        typeError('values not constructible', function(){ new taProto.values(); });
        same('key', k.next().value, 0);
        same('entry', e.next().value.join(','), '0,3');
        same('first', v.next().value, 3);
        a[1] = 9;
        same('mutation', v.next().value, 9);
        same('done', v.next().done, true);
        same('stays done', v.next().done, true);
        same('borrow typed', proto.next.call(a.values()).value, 3);
        same('borrow array', Object.getPrototypeOf(a.values()).next.call([8].values()).value, 8);
        typeError('plain receiver', function(){ proto.next.call({}); });
        typeError('other iterator', function(){ proto.next.call(new Map().keys()); });
        var old = proto.next, calls = 0;
        proto.next = function(){ calls++; return {done:true}; };
        var count = 0; for (var x of a) count++;
        proto.next = old;
        same('overridden next', calls, 1); same('loop empty', count, 0);
        var keep = (function(){ var t = new Uint8Array([42]); return t.values(); })();
        gc(); same('root view across gc', keep.next().value, 42);
        var b = new ArrayBuffer(4, {maxByteLength:8}); var t = new Uint8Array(b); t[0]=11; t[1]=12;
        var growing = t.values(); same('resize first', growing.next().value, 11);
        b.resize(1); same('resize shortened', growing.next().done, true);
        b.resize(4); same('completed remains done', growing.next().done, true);
        var detached = new Uint8Array([1]); var di = detached.values(); detached.buffer.transfer();
        typeError('detached next', function(){di.next();});
        var shadowed = new Uint8Array([21, 22]);
        Object.defineProperty(shadowed, 'length', {value: 0});
        same('borrowed method internal length', Array.prototype.values.call(shadowed).next().value, 21);
        var dv = new Uint8Array([8]); var ai = Array.prototype.values.call(dv); dv.buffer.transfer();
        typeError('borrowed method detached next', function(){ai.next();});
      } catch (err) { failures.push('unexpected: ' + String(err)); }
      failures.join('|');
    )JS");
    if (result.to_string() != "") std::cerr << result.to_string() << std::endl;
    assert(result.to_string() == "");
}
