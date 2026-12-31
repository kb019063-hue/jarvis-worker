// Phase 1778, finding 1778: a spread and a rest ask a proxy for its keys.
//
// `{...source}` (an ObjectLiteral's AssignmentExpression) and `({...rest} =
// source)` (BindingRestProperty) are one algorithm, ECMA-262 §7.3.24
// `CopyDataProperties`, and its steps are the proxy's own: step 5 is
// `[[OwnPropertyKeys]]`, step 6.c.ii is `[[GetOwnProperty]]` of each key in
// list order, and only an own enumerable key is read, with `[[Get]]`. The
// engine walked the source's own property table instead — which a proxy has
// none of — so every spread and every rest of a proxy was empty and neither
// `getOwnPropertyDescriptor` nor `get` was ever called.
//
// Every expected line below is Node v22.22.3's answer, and every one is asked
// of the tree-walker and of the bytecode VM. The order of the trap calls is
// part of the answer: §7.3.24 asks `getOwnPropertyDescriptor` for a key and
// then `get` for that same key, before it moves to the next.
TEST(a_spread_and_a_rest_ask_a_proxy_for_its_keys) {
    auto agree = [](const std::string& source, const std::string& expected) {
        TestPage walked;
        TestPage compiled;
        const std::string from_walker = walked.js.eval(source).to_string();
        const std::string from_vm = compiled.js.eval_bytecode(source).to_string();
        if (from_walker != expected) {
            std::fprintf(stderr, "walker: %s -> %s, want %s\n", source.c_str(), from_walker.c_str(), expected.c_str());
        }
        if (from_vm != expected) {
            std::fprintf(stderr, "vm: %s -> %s, want %s\n", source.c_str(), from_vm.c_str(), expected.c_str());
        }
        assert(from_walker == expected);
        assert(from_vm == expected);
    };

    // The spread's keys and values are the trap's: `ownKeys` names them and
    // `get` answers each one.
    agree("var p=new Proxy({},{ownKeys:function(){return ['a','b']},"
          "getOwnPropertyDescriptor:function(t,k){return {value:k,enumerable:true,configurable:true}},"
          "get:function(t,k){return 'V'+k}});JSON.stringify({...p})",
          "{\"a\":\"Va\",\"b\":\"Vb\"}");

    // The order is §7.3.24's: the key list, then descriptor-then-value per key.
    agree("var s=[];var p=new Proxy({},{ownKeys:function(){s.push('ownKeys');return ['a','b']},"
          "getOwnPropertyDescriptor:function(t,k){s.push('gopd:'+k);return {value:k,enumerable:true,configurable:true}},"
          "get:function(t,k){s.push('get:'+k);return 1}});var o={...p};"
          "s.join('|')+'|'+Object.keys(o).join(',')",
          "ownKeys|gopd:a|get:a|gopd:b|get:b|a,b");

    // A key whose own descriptor is not enumerable is passed over, and its
    // value is never read — but its descriptor is asked, as the list is walked.
    agree("var s=[];var p=new Proxy({},{ownKeys:function(){return ['a','b']},"
          "getOwnPropertyDescriptor:function(t,k){s.push('gopd:'+k);return {value:k,enumerable:k==='a',configurable:true}},"
          "get:function(t,k){s.push('get:'+k);return 1}});var o={...p};Object.keys(o).join(',')+'|'+s.join('|')",
          "a|gopd:a|get:a|gopd:b");

    // A descriptor of undefined is a key the proxy does not have: copied not
    // at all, and `get` is not asked.
    agree("var p=new Proxy({},{ownKeys:function(){return ['x']},"
          "getOwnPropertyDescriptor:function(){return undefined},get:function(){return 1}});JSON.stringify({...p})",
          "{}");

    // Symbols are keys of the list, in the trap's order, which is not
    // §10.1.11.1's order — the spread copies them as the list gives them.
    agree("var y=Symbol('s');var p=new Proxy({},{ownKeys:function(){return [y,'foo','0']},"
          "getOwnPropertyDescriptor:function(t,k){return {value:String(k),enumerable:true,configurable:true}},"
          "get:function(t,k){return 'G'+String(k)}});var o={...p};"
          "Reflect.ownKeys(o).map(String).join(',')+'|'+o.foo+'|'+o[y]",
          "0,foo,Symbol(s)|Gfoo|GSymbol(s)");

    // What the traps throw is the spread's throw, unchanged.
    agree("var p=new Proxy({},{ownKeys:function(){throw new RangeError('no')}});"
          "try{({...p});'no'}catch(e){e.name+':'+e.message}",
          "RangeError:no");
    agree("var p=new Proxy({},{ownKeys:function(){return ['a']},"
          "getOwnPropertyDescriptor:function(){return {value:1,enumerable:true,configurable:true}},"
          "get:function(){throw new RangeError('boom')}});try{({...p});'no'}catch(e){e.name+':'+e.message}",
          "RangeError:boom");

    // A revoked proxy throws its TypeError out of `[[OwnPropertyKeys]]`.
    agree("var r=Proxy.revocable({},{});r.revoke();try{({...r.proxy});'no'}catch(e){e.name}","TypeError");

    // §13.3.10's invariants hold inside the spread: two of one string is a
    // TypeError, asked by the key list itself.
    agree("var p=new Proxy({},{ownKeys:function(){return ['a','a']},"
          "getOwnPropertyDescriptor:function(){return {value:1,enumerable:true,configurable:true}}});"
          "try{({...p});'no'}catch(e){e.name}","TypeError");

    // A proxy with no traps answers its target's own keys, and an array
    // target's through the list: the indices, not `length`.
    agree("JSON.stringify({...new Proxy({a:1,b:2},{})})","{\"a\":1,\"b\":2}");
    agree("JSON.stringify({...new Proxy([1,2],{})})","{\"0\":1,\"1\":2}");
    agree("var t=[1,2];t.z=3;JSON.stringify({...new Proxy(t,{})})","{\"0\":1,\"1\":2,\"z\":3}");

    // The rest of a destructuring pattern is the same algorithm with the
    // names already bound excluded: `a` is read with `[[Get]]` by the
    // pattern, and the rest is every other own enumerable key.
    agree("var p=new Proxy({},{ownKeys:function(){return ['a','b','c']},"
          "getOwnPropertyDescriptor:function(t,k){return {value:k,enumerable:true,configurable:true}},"
          "get:function(t,k){return k+k}});var out;"
          "(function(){var a,rest;({a,...rest}=p);out=a+'|'+JSON.stringify(rest)})();out",
          "aa|{\"b\":\"bb\",\"c\":\"cc\"}");

    // The excluded key's descriptor is never asked — the pattern's own `get`
    // came first, then the list, then descriptor-then-value for the rest.
    agree("var s=[];var p=new Proxy({},{ownKeys:function(){s.push('ownKeys');return ['x','y']},"
          "getOwnPropertyDescriptor:function(t,k){s.push('gopd:'+k);return {value:1,enumerable:true,configurable:true}},"
          "get:function(t,k){s.push('get:'+k);return 7}});var a;"
          "(function(){var first,rest;({x:first,...rest}=p);a=Object.keys(rest).join(',')})();"
          "a+'|'+s.join('|')",
          "y|get:x|ownKeys|gopd:y|get:y");

    // A non-enumerable key of a proxy is not in the rest, and a symbol key is.
    agree("var p=new Proxy({},{ownKeys:function(){return ['x','y']},"
          "getOwnPropertyDescriptor:function(t,k){return {value:7,enumerable:k!=='x',configurable:true}},"
          "get:function(){return 7}});var o;"
          "(function(){var rest;({...rest}=p);o=JSON.stringify(rest)})();o",
          "{\"y\":7}");
    agree("var y=Symbol('k');var p=new Proxy({},{ownKeys:function(){return [y]},"
          "getOwnPropertyDescriptor:function(){return {value:5,enumerable:true,configurable:true}},"
          "get:function(){return 5}});var v;"
          "(function(){var rest;({...rest}=p);v=rest[y]})();v",
          "5");

    // The primitives and the ordinary objects keep the answers they had.
    agree("JSON.stringify({...'ab'})","{\"0\":\"a\",\"1\":\"b\"}");
    agree("JSON.stringify({...5})","{}");
    agree("JSON.stringify({...[,1]})","{\"1\":1}");
}
