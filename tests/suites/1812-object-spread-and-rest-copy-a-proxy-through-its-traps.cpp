// Phase 1812, finding 1812: object spread and rest copy a Proxy through its
// traps.
//
// `{...source}` and `{...rest} = source` are §7.3.24 `CopyDataProperties`,
// which asks `[[OwnPropertyKeys]]`, then `[[GetOwnProperty]]` on each key
// (whose `[[Enumerable]]` decides), then `[[Get]]` for the value. A Proxy
// answers all three through its traps, and `copy_data_properties` — the one
// helper both the tree-walker's object literal and the bytecode VM's
// `OpObjectSpread` call — read the source's own property map instead, which
// for a Proxy is its *target's*: a proxy whose `ownKeys` names a key its
// target does not hold spread to nothing, and no `getOwnPropertyDescriptor`
// or `get` trap ever ran.
//
// Every expected line below is Node v22.22.3's answer, and every one is asked
// of the tree-walker and of the bytecode VM.
TEST(object_spread_and_rest_copy_a_proxy_through_its_traps) {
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

    agree("(function(){var log=[];var p=new Proxy({},{ownKeys:function(){log.push('ownKeys');return ['k'];},getOwnPropertyDescriptor:function(){log.push('gopd');return {value:2,enumerable:true,configurable:true,writable:true};},get:function(t,k){log.push('get:'+k);return 2;}});var s={...p};return log.join('|')+' '+s.k;})()", "ownKeys|gopd|get:k 2");
    agree("(function(){var log=[];var p=new Proxy({a:1},{ownKeys:function(){log.push('ownKeys');return ['a'];},getOwnPropertyDescriptor:function(t,k){log.push('gopd:'+k);return {value:9,enumerable:true,configurable:true,writable:true};},get:function(t,k){log.push('get:'+k);return 9;}});var r={...p};return log.join('|')+' '+r.a;})()", "ownKeys|gopd:a|get:a 9");
    agree("(function(){var p=new Proxy({},{ownKeys:function(){return ['b','a','c'];},getOwnPropertyDescriptor:function(){return {value:1,enumerable:true,configurable:true,writable:true};},get:function(){return 1;}});return Object.keys({...p}).join(',');})()", "b,a,c");
    agree("(function(){var log=[];var p=new Proxy({},{ownKeys:function(){return ['e','n'];},getOwnPropertyDescriptor:function(t,k){return {value:k,enumerable:k==='e',configurable:true,writable:true};},get:function(t,k){log.push('get:'+k);return k;}});var s={...p};return log.join('|')+' '+JSON.stringify(s);})()", "get:e {\"e\":\"e\"}");
    agree("(function(){var p=new Proxy({},{ownKeys:function(){return [];},getOwnPropertyDescriptor:function(){throw new Error('no');}});return JSON.stringify({...p});})()", "{}");
    agree("(function(){var s1=Symbol('s1');var p=new Proxy({},{ownKeys:function(){return [s1,'a'];},getOwnPropertyDescriptor:function(){return {value:1,enumerable:true,configurable:true,writable:true};},get:function(){return 1;}});var r={...p};return Object.getOwnPropertySymbols(r).length+' '+r.a+' '+r[s1];})()", "1 1 1");
    agree("(function(){var log=[];var p=new Proxy({a:1,b:2},{ownKeys:function(){return ['a','b'];},getOwnPropertyDescriptor:function(t,k){return {value:k,enumerable:true,configurable:true,writable:true};},get:function(t,k){log.push('get:'+k);return k;}});var {a,...rest}=p;return log.join('|')+' '+a+' '+JSON.stringify(rest);})()", "get:a|get:b a {\"b\":\"b\"}");
    agree("(function(){try{var p=JSON.stringify({...arguments[0]});return p;}catch(e){return 'THROW '+e.constructor.name;}})(new Proxy([1,2],{ownKeys:function(){return ['0','1','length'];},getOwnPropertyDescriptor:function(t,k){return {value:1,enumerable:k!=='length',configurable:true,writable:true};},get:function(t,k){return k;}}))", "THROW TypeError");
    agree("(function(){var p=Proxy.revocable({},{ownKeys:function(){return ['a'];}});p.revoke();try{var s={...p.proxy};return 'no-throw';}catch(e){return e.constructor.name;}})()", "TypeError");
    agree("(function(){var p=new Proxy({},{ownKeys:function(){return ['a'];},getOwnPropertyDescriptor:function(){return {value:1,enumerable:true,configurable:true,writable:true};},get:function(){return 1;}});return JSON.stringify({...p,a:9});})()", "{\"a\":9}");
    agree("(function(){var p=new Proxy({},{ownKeys:function(){return ['a'];},getOwnPropertyDescriptor:function(){return {value:1,enumerable:true,configurable:true,writable:true};},get:function(){throw new RangeError('boom');}});try{var s={...p};return 'no-throw';}catch(e){return e.constructor.name+':'+e.message;}})()", "RangeError:boom");
    agree("(function(){var log=[];var p=new Proxy({},{ownKeys:function(){return ['a','b'];},getOwnPropertyDescriptor:function(t,k){return k==='a'?undefined:{value:2,enumerable:true,configurable:true,writable:true};},get:function(t,k){log.push('get:'+k);return 2;}});var s={...p};return log.join('|')+' '+JSON.stringify(s);})()", "get:b {\"b\":2}");
    agree("(function(){var inner=new Proxy({},{ownKeys:function(){return ['x'];},getOwnPropertyDescriptor:function(){return {value:5,enumerable:true,configurable:true,writable:true};},get:function(){return 5;}});var outer=new Proxy(inner,{});return JSON.stringify({...outer});})()", "{\"x\":5}");
    agree("(function(){var p=new Proxy({a:1},{ownKeys:function(){return ['a'];},getOwnPropertyDescriptor:function(){return {value:2,enumerable:true,configurable:true,writable:true};}});var r={...p};return r.a;})()", "1");
    agree("(function(){var p=new Proxy({},{ownKeys:function(){return ['a']},getOwnPropertyDescriptor:function(){return {value:1,enumerable:true,configurable:true,writable:true};}});var {a,...rest}=p;return JSON.stringify(rest);})()", "{}");
}
