// Phase 642, finding 642: reserve transfer identities before serialization,
// capture bytes/detach afterward. First 64 checks agree with Node v22.22.3.
// Four further checks followed pinned HTML 30f7046075a1 where Node differs;
// Phase 670 moved the three late-validation ones to Node v22.22.3's early
// preflight (finding 670), and the fixed-view-slots one stays pinned.
TEST(structured_clone_transfers_only_after_successful_serialization) {
    {
        TestPage page;
        JsValue result = page.js.eval(R"JS(
(function () {
    var checks = 0, failures = [];
    function check(name, fn) {
        checks++;
        try { if (fn() !== true) failures.push(name + ': wrong result'); }
        catch (e) { failures.push(name + ': unexpected ' + (e && e.name || e)); }
    }
    function error(fn) { try { fn(); return ''; } catch (e) { return e.name; } }
    function moved(b) { return b.byteLength === 0 && error(function () { new Uint8Array(b); }) === 'TypeError'; }
    [function(){}, Symbol('x'), new Promise(function(){}), new WeakMap()].forEach(function(bad, i) {
        check('uncloneable value leaves transfer attached ' + i, function () {
            var a = new ArrayBuffer(4), b = new ArrayBuffer(6);
            new Uint8Array(a)[0] = 7;
            return error(function(){ structuredClone([a, bad], {transfer:[a,b]}); }) === 'DataCloneError' &&
                a.byteLength === 4 && b.byteLength === 6 && new Uint8Array(a)[0] === 7;
        });
    });
    check('getter throw leaves all sources attached and preserves thrown identity', function () {
        var a = new ArrayBuffer(4), b = new ArrayBuffer(6), marker = {}, caught;
        try { structuredClone([a, {get x(){new Uint8Array(a)[0]=9; throw marker;}}],{transfer:[a,b]}); }
        catch(e) {caught=e;}
        return caught===marker && a.byteLength===4 && b.byteLength===6 && new Uint8Array(a)[0]===9;
    });
    [undefined, null, {}, 7, new Uint8Array(2), new DataView(new ArrayBuffer(2))].forEach(function(bad,i){
        check('bad transfer entry leaves earlier buffers attached '+i,function(){
            var a=new ArrayBuffer(4),reads=0;
            var name=error(function(){structuredClone({get x(){reads++;return 1;}},{transfer:[a,bad]});});
            return name===(bad===null || (typeof bad!=='object' && typeof bad!=='function')?'TypeError':'DataCloneError') && a.byteLength===4 && reads===0;
        });
    });
    check('duplicate entries rejected before graph without detachment',function(){
        var a=new ArrayBuffer(4),reads=0;
        var name=error(function(){structuredClone({get x(){reads++;return 1;}},{transfer:[a,a]});});
        return name==='DataCloneError' && a.byteLength===4 && reads===0;
    });
    check('detached entry rejects without moving earlier buffers when graph throws',function(){
        var a=new ArrayBuffer(4),b=new ArrayBuffer(4);structuredClone(b,{transfer:[b]});
        return error(function(){structuredClone(Symbol(),{transfer:[a,b]});})==='DataCloneError' && a.byteLength===4;
    });
    check('bare transferred buffer',function(){var b=new ArrayBuffer(4);new Uint8Array(b)[0]=7;var c=structuredClone(b,{transfer:[b]});return moved(b)&&c.byteLength===4&&new Uint8Array(c)[0]===7;});
    check('unreachable transfer entries still detach',function(){var b=new ArrayBuffer(4);return structuredClone(9,{transfer:[b]})===9&&moved(b);});
    check('empty fixed buffer really detaches',function(){var b=new ArrayBuffer(0),c=structuredClone(b,{transfer:[b]});return moved(b)&&c.byteLength===0&&!c.resizable;});
    check('clone failure does not poison a subsequent transfer',function(){var b=new ArrayBuffer(4);error(function(){structuredClone(function(){},{transfer:[b]});});var c=structuredClone(b,{transfer:[b]});return moved(b)&&c.byteLength===4;});
    check('buffer alias cycles in arrays and objects',function(){var b=new ArrayBuffer(4),a=[b,b];a.self=a;a.extra={b:b,a:a};var c=structuredClone(a,{transfer:[b]});return moved(b)&&c[0]===c[1]&&c.self===c&&c.extra.b===c[0]&&c.extra.a===c;});
    check('buffer identity through map keys and set values',function(){var b=new ArrayBuffer(4),m=new Map(),s=new Set([b]);m.set(b,s);var c=structuredClone([b,m,s],{transfer:[b]});return moved(b)&&c[1].get(c[0])===c[2]&&c[2].has(c[0]);});
    [Int8Array,Uint8Array,Uint8ClampedArray,Int16Array,Uint16Array,Int32Array,Uint32Array,Float32Array,Float64Array].forEach(function(C){
        check('transferred '+C.name+' view geometry and alias',function(){
            var b=new ArrayBuffer(32),v=new C(b,8,2);v[0]=7;v[1]=9;
            var c=structuredClone([v,b,v],{transfer:[b]});
            return moved(b)&&c[0] instanceof C&&c[0]===c[2]&&c[0].buffer===c[1]&&c[0].byteOffset===8&&c[0].length===2&&c[0][0]===7&&c[0][1]===9;
        });
    });
    check('DataView transfer with offset and typed array sharing',function(){var b=new ArrayBuffer(12),v=new DataView(b,2,6),u=new Uint8Array(b);v.setUint8(1,42);var c=structuredClone([b,v,u,v],{transfer:[b]});return moved(b)&&c[1]===c[3]&&c[1].buffer===c[0]&&c[2].buffer===c[0]&&c[1].byteOffset===2&&c[1].byteLength===6&&c[1].getUint8(1)===42&&c[2][3]===42;});
    check('several transferred buffers stay distinct',function(){var a=new ArrayBuffer(4),b=new ArrayBuffer(4);new Uint8Array(a)[0]=7;new Uint8Array(b)[0]=9;var c=structuredClone([a,b,new Uint8Array(a),new Uint8Array(b)],{transfer:[b,a]});return moved(a)&&moved(b)&&c[0]!==c[1]&&c[2].buffer===c[0]&&c[3].buffer===c[1]&&c[2][0]===7&&c[3][0]===9;});
    check('graph getters see attached source and transferred bytes capture last write',function(){var b=new ArrayBuffer(4);new Uint8Array(b)[0]=7;var seen=0;var c=structuredClone([b,{get x(){seen=b.byteLength;new Uint8Array(b)[0]=9;return 1;}}],{transfer:[b]});return moved(b)&&seen===4&&new Uint8Array(c[0])[0]===9;});
    check('transferred and copied buffers snapshot at different times',function(){var a=new ArrayBuffer(4),b=new ArrayBuffer(4);new Uint8Array(a)[0]=1;new Uint8Array(b)[0]=2;var c=structuredClone([a,b,{get x(){new Uint8Array(a)[0]=7;new Uint8Array(b)[0]=9;return 1;}}],{transfer:[a]});return moved(a)&&b.byteLength===4&&new Uint8Array(c[0])[0]===7&&new Uint8Array(c[1])[0]===2;});
    check('options transfer getter precedes graph getter',function(){var b=new ArrayBuffer(4),log=[];var c=structuredClone({get x(){log.push('value');return b;}},{get transfer(){log.push('options');return[b];}});return log.join(',')==='options,value'&&moved(b)&&c.x.byteLength===4;});
    check('options getter failure leaves buffer intact',function(){var b=new ArrayBuffer(4),marker={},caught;try{structuredClone(b,{get transfer(){throw marker;}});}catch(e){caught=e;}return caught===marker&&b.byteLength===4;});
    check('custom iterable list is consumed before value getters',function(){var b=new ArrayBuffer(4),log=[],list={};list[Symbol.iterator]=function(){log.push('iterator');var n=0;return {next:function(){log.push('next');return n++?{done:true}:{value:b,done:false};}};};var c=structuredClone({get x(){log.push('value');return b;}},{transfer:list});return log.join(',')==='iterator,next,next,value'&&moved(b)&&c.x.byteLength===4;});
    check('iterable is fully consumed before kind validation',function(){var b=new ArrayBuffer(4),marker={},caught,list={};list[Symbol.iterator]=function(){var n=0;return{next:function(){if(n++===0)return{done:false,value:{}};throw marker;}};};try{structuredClone(b,{transfer:list});}catch(e){caught=e;}return caught===marker&&b.byteLength===4;});
    check('iterator failure after yielding buffer does not detach',function(){var b=new ArrayBuffer(4),marker={},caught,list={};list[Symbol.iterator]=function(){var n=0;return{next:function(){if(n++===0)return{done:false,value:b};throw marker;}};};try{structuredClone(b,{transfer:list});}catch(e){caught=e;}return caught===marker&&b.byteLength===4;});
    check('Set transfer sequence',function(){var b=new ArrayBuffer(4),c=structuredClone(b,{transfer:new Set([b])});return moved(b)&&c.byteLength===4;});
    [null,7,'abc',{length:0}].forEach(function(list,i){check('non sequence transfer '+i,function(){var reads=0;return error(function(){structuredClone({get x(){reads++;return 1;}},{transfer:list});})==='TypeError'&&reads===0;});});
    check('undefined transfer is empty',function(){var b=new ArrayBuffer(4),c=structuredClone(b,{transfer:undefined});return b.byteLength===4&&c.byteLength===4;});
    check('buffer own getters are not serialized',function(){var b=new ArrayBuffer(4),reads=0;Object.defineProperty(b,'x',{enumerable:true,get:function(){reads++;throw 7;}});var c=structuredClone(b,{transfer:[b]});return moved(b)&&c.byteLength===4&&reads===0&&!Object.prototype.hasOwnProperty.call(c,'x');});
    [false,true].forEach(function(dv){check('view ignores shadow buffer property '+dv,function(){var b=new ArrayBuffer(8),v=dv?new DataView(b,2,4):new Uint8Array(b,2,4),reads=0;Object.defineProperty(v,'buffer',{get:function(){reads++;throw 7;}});var c=structuredClone([v,b],{transfer:[b]});return moved(b)&&reads===0&&c[0].buffer===c[1]&&c[0].byteLength===4;});});
    check('reentrant transfer of another buffer keeps independent state',function(){var a=new ArrayBuffer(4),b=new ArrayBuffer(6),inner;var c=structuredClone([a,{get x(){inner=structuredClone(b,{transfer:[b]});return inner;}}],{transfer:[a]});return moved(a)&&moved(b)&&inner.byteLength===6&&c[0].byteLength===4&&c[1].x.byteLength===6;});
    check('GC in graph getter keeps reserved buffers and already cloned views',function(){var b=new ArrayBuffer(8),v=new Uint8Array(b,2,3);v[0]=7;var c=structuredClone([v,{get x(){if(typeof gc==='function')gc();new Uint8Array(b)[2]=9;return 1;}}],{transfer:[b]});return moved(b)&&c[0][0]===9&&c[0].byteOffset===2;});
    check('resizable buffer preserves maxByteLength and resizable',function(){var b=new ArrayBuffer(4,{maxByteLength:12});new Uint8Array(b)[0]=7;var c=structuredClone(b,{transfer:[b]});c.resize(8);return moved(b)&&c.resizable&&c.maxByteLength===12&&c.byteLength===8&&new Uint8Array(c)[0]===7&&new Uint8Array(c)[7]===0;});
    check('zero resizable buffer remains resizable',function(){var b=new ArrayBuffer(0,{maxByteLength:8}),c=structuredClone(b,{transfer:[b]});c.resize(4);return moved(b)&&c.resizable&&c.maxByteLength===8&&c.byteLength===4;});
    [false,true].forEach(function(tracking){check('resizable typed array '+tracking,function(){var b=new ArrayBuffer(8,{maxByteLength:16}),v=tracking?new Uint8Array(b,2):new Uint8Array(b,2,3);var c=structuredClone([v,b],{transfer:[b]});c[1].resize(12);return moved(b)&&c[0].buffer===c[1]&&c[0].byteOffset===2&&c[0].length===(tracking?10:3);});});
    [false,true].forEach(function(tracking){check('resizable DataView '+tracking,function(){var b=new ArrayBuffer(8,{maxByteLength:16}),v=tracking?new DataView(b,2):new DataView(b,2,3);var c=structuredClone([v,b],{transfer:[b]});c[1].resize(12);return moved(b)&&c[0].buffer===c[1]&&c[0].byteOffset===2&&c[0].byteLength===(tracking?10:3);});});
    check('resize in later getter captured at transfer, tracking view follows it',function(){var b=new ArrayBuffer(8,{maxByteLength:16}),v=new Uint8Array(b,2);var c=structuredClone([v,{get x(){b.resize(12);new Uint8Array(b)[11]=9;return 1;}}],{transfer:[b]});return moved(b)&&c[0].buffer.byteLength===12&&c[0].length===10&&c[0][9]===9;});
    check('resize before serializing fixed view reads new valid geometry',function(){var b=new ArrayBuffer(8,{maxByteLength:16}),v=new Uint8Array(b,2,3);var c=structuredClone([{get x(){b.resize(12);return 1;}},v],{transfer:[b]});return moved(b)&&c[1].buffer.byteLength===12&&c[1].length===3;});
    check('out of bounds source view fails without transfer',function(){var b=new ArrayBuffer(8,{maxByteLength:16}),v=new Uint8Array(b,4,4);b.resize(2);return error(function(){structuredClone(v,{transfer:[b]});})==='DataCloneError'&&b.byteLength===2;});
    check('hidden invalid values do not prevent transfer',function(){var b=new ArrayBuffer(4),a=[b];Object.defineProperty(a,'hidden',{value:function(){}});var c=structuredClone(a,{transfer:[b]});return moved(b)&&c[0].byteLength===4;});
    [3,'x',true,Symbol()].forEach(function(options,i){check('primitive options reject '+i,function(){return error(function(){structuredClone(1,options);})==='TypeError';});});
    check('null options is empty',function(){return structuredClone(1,null)===1;});
    check('object conversion failure does not close transfer iterator',function(){var log=[],list={};list[Symbol.iterator]=function(){return{next:function(){log.push('next');return{done:false,value:7};},return:function(){log.push('return');return{};}};};return error(function(){structuredClone(1,{transfer:list});})==='TypeError'&&log.join(',')==='next';});
    return failures.length ? failures.length+'/'+checks+': '+failures.join('; ') : 'ok '+checks;
})();
)JS");
        if (result.to_string() != "ok 64") std::cerr << result.to_string() << '\n';
        assert(result.to_string() == "ok 64");
        result = page.js.eval(R"JS(
(function () {
    var failures = [], checks = 0;
    function check(name, fn) {checks++;try{if(fn()!==true)failures.push(name+': wrong result');}catch(e){failures.push(name+': unexpected '+e.name);}}
    function error(fn) {try{fn();return '';}catch(e){return e.name;}}
    // Node v22.22.3's early preflight (finding 670): the list is validated
    // before the graph is read, and a getter that detaches its own source
    // leaves the outer clone whole. The person's word moved these three from
    // 642's pinned-HTML shape; the fixed-view check below stays pinned.
    check('detached unused transfer fails before the graph is read',function(){var b=new ArrayBuffer(4),log=[];structuredClone(b,{transfer:[b]});var name=error(function(){structuredClone({get x(){log.push('get');return 1;}},{transfer:[b]});});return name==='DataCloneError'&&log.length===0;});
    check('a later detached entry is refused before the graph, leaving the earlier attached',function(){var a=new ArrayBuffer(4),b=new ArrayBuffer(4),log=[];structuredClone(b,{transfer:[b]});var name=error(function(){structuredClone({get x(){log.push('get');return 1;}},{transfer:[a,b]});});return name==='DataCloneError'&&log.length===0&&a.byteLength===4&&b.byteLength===0;});
    check('a getter that detaches its own transfer source is a no-op and the rest still move',function(){var a=new ArrayBuffer(4),b=new ArrayBuffer(4);var c=structuredClone({get x(){structuredClone(b,{transfer:[b]});return 1;}},{transfer:[a,b]});return c.x===1&&a.byteLength===0&&b.byteLength===0;});
    // Deserialize restores internal slots, rather than calling constructors
    // that reject a view made out of bounds by a later serialization getter.
    check('late shrink preserves fixed view slots until buffer grows again',function(){var b=new ArrayBuffer(8,{maxByteLength:16}),v=new Uint8Array(b,4,4);var c=structuredClone([v,{get x(){b.resize(2);return 1;}}],{transfer:[b]});if(c[0].length!==0||c[0].buffer.byteLength!==2)return false;c[0].buffer.resize(8);return b.byteLength===0&&c[0].byteOffset===4&&c[0].length===4;});
    return failures.length?failures.length+'/'+checks+': '+failures.join('; '):'ok '+checks;
})();
)JS");
        if (result.to_string() != "ok 4") std::cerr << result.to_string() << '\n';
        assert(result.to_string() == "ok 4");
    }
    // Releasing the page can leave native-payload/realm garbage for the next
    // collection. Drain this suite's two teardown layers so a later suite's
    // live-cell baseline does not count our garbage and then see it disappear.
    // Measured after page destruction: 55 -> 0 -> 0 cells. No retention bound
    // or other suite's expectation is relaxed by doing our own cleanup here.
    Heap::default_heap().collect_garbage();
    Heap::default_heap().collect_garbage();
}
