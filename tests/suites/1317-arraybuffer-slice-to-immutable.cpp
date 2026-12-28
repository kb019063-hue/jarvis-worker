// ArrayBuffer.prototype.sliceToImmutable: the immutable half of the
// Stage 2.7 Immutable ArrayBuffers proposal, beside Phase 482's
// transferToImmutable. Bounds resolve against the length the receiver had
// before its arguments were coerced; the copy is taken after; no species
// constructor is asked; the answer is immutable and shares no bytes.

TEST(arraybuffer_slice_to_immutable) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // §25.1.5.x's shape: a method, length 2, its own name, not a constructor.
    assert(run("(function(){var f=ArrayBuffer.prototype.sliceToImmutable;"
               "var d=Object.getOwnPropertyDescriptor(ArrayBuffer.prototype,'sliceToImmutable');"
               "return [typeof f,f.length,f.name,d.writable,d.enumerable,d.configurable].join('|');})()")
           == "function|2|sliceToImmutable|true|false|true");
    assert(run("(function(){try{new (new ArrayBuffer(1)).sliceToImmutable()}catch(e){return e.name}})()")
           == "TypeError");

    // The slice: a window of the receiver's bytes, immutable, sharing nothing,
    // with the receiver left whole and writable.
    assert(run("(function(){var b=new ArrayBuffer(8);var u=new Uint8Array(b);"
               "for(var i=0;i<8;i++)u[i]=i+1;var s=b.sliceToImmutable(2,5);"
               "var su=new Uint8Array(s);su[0];u[2]=99;"
               "return [s.byteLength,s.immutable,b.immutable,b.byteLength,"
               "new Uint8Array(s).join(','),s.resizable,s.maxByteLength].join('|');})()")
           == "3|true|false|8|3,4,5|false|3");
    // Omitted and undefined bounds are the whole buffer; a reversed pair is
    // empty; the ends are clamped rather than refused.
    assert(run("(function(){var b=new ArrayBuffer(4);new Uint8Array(b).set([1,2,3,4]);"
               "return [b.sliceToImmutable().byteLength,"
               "b.sliceToImmutable(undefined,undefined).byteLength,"
               "new Uint8Array(b.sliceToImmutable(-2)).join(','),"
               "b.sliceToImmutable(-100,100).byteLength,"
               "b.sliceToImmutable(3,1).byteLength,"
               "b.sliceToImmutable(0,0).byteLength].join('|');})()")
           == "4|4|3,4|4|0|0");
    // ToIntegerOrInfinity, not ToIndex: a string is read as a number.
    assert(run("(function(){var b=new ArrayBuffer(16);var u=new Uint8Array(b);"
               "for(var i=0;i<16;i++)u[i]=i;"
               "return new Uint8Array(b.sliceToImmutable('10e0','0xF')).join(',');})()")
           == "10,11,12,13,14");

    // No species: `slice` reads ArrayBuffer[Symbol.species] and this does not,
    // which the test262 directory pins with a getter that counts its calls.
    assert(run("(function(){var b=new ArrayBuffer(4);"
               "var d=Object.getOwnPropertyDescriptor(ArrayBuffer,Symbol.species);"
               "var reads=0;"
               "Object.defineProperty(ArrayBuffer,Symbol.species,{configurable:true,get:function(){reads++;return ArrayBuffer;}});"
               "var out;"
               "try{b.slice(1);var afterSlice=reads;b.sliceToImmutable(1);out=[afterSlice,reads].join('|')}"
               "finally{Object.defineProperty(ArrayBuffer,Symbol.species,d)}"
               "return out;})()")
           == "1|1");

    // The bytes are fixed: a sloppy write is a silent no-op, a strict one a
    // TypeError, and every mutating operation on a view over the result names
    // the same error.
    assert(run("(function(){var b=new ArrayBuffer(3);new Uint8Array(b).set([7,8,9]);"
               "var s=b.sliceToImmutable();var u=new Uint8Array(s);"
               "u[0]=99;var sloppy=u[0];var strict;"
               "try{(function(){'use strict';u[0]=99})()}catch(e){strict=e.name}"
               "var out=[];for(var m of ['set','fill','copyWithin','reverse','sort']){"
               "try{if(m==='set')u.set([1]);else if(m==='copyWithin')u.copyWithin(0,1);else u[m]();out.push('ok')}"
               "catch(e){out.push(e.name)}}"
               "var dv=new DataView(s);try{dv.setUint8(0,1);out.push('ok')}catch(e){out.push(e.name)}"
               "return [sloppy,strict,out.join(','),u.join(','),Object.getOwnPropertyDescriptor(u,'0').writable].join('|');})()")
           == "7|TypeError|TypeError,TypeError,TypeError,TypeError,TypeError,TypeError|7,8,9|false");

    // A resizable receiver: the bounds are the ones the length before the
    // coercions gave, and the copy is taken from the length after them.
    assert(run("(function(){var b=new ArrayBuffer(10,{maxByteLength:12});"
               "var u=new Uint8Array(b);for(var i=0;i<10;i++)u[i]=i+1;"
               "var start={valueOf:function(){b.resize(11);return -7}};"
               "var end={valueOf:function(){b.resize(12);return -4}};"
               "var s=b.sliceToImmutable(start,end);"
               "return new Uint8Array(s).join(',')+'|'+b.byteLength+'|'+b.resizable;})()")
           == "4,5,6|12|true");
    // Shrunk below the resolved end, the copy is refused — a RangeError, not a
    // shorter answer — and a buffer detached inside a coercion is a TypeError
    // before that check is even reached.
    assert(run("(function(){var b=new ArrayBuffer(10,{maxByteLength:10});"
               "var u=new Uint8Array(b);for(var i=0;i<10;i++)u[i]=i+1;"
               "var to=8;var start={valueOf:function(){b.resize(9);return -7}};"
               "var end={valueOf:function(){b.resize(to);return -4}};"
               "var shrank;try{var s=b.sliceToImmutable(start,end);shrank=new Uint8Array(s).join(',')}"
               "catch(e){shrank=e.name}"
               "b.resize(10);to=5;var below;try{b.sliceToImmutable(start,end);below='ok'}catch(e){below=e.name}"
               "return shrank+'|'+below;})()")
           == "4,5,6|RangeError");
    assert(run("(function(){var b=new ArrayBuffer(8);"
               "var calls=[];"
               "var start={valueOf:function(){calls.push('start');return 0}};"
               "var end={valueOf:function(){calls.push('end');var t=b.transfer();calls.push('detached');return 1}};"
               "var out;try{b.sliceToImmutable(start,end);out='ok'}catch(e){out=e.name}"
               "return out+'|'+calls.join(',');})()")
           == "TypeError|start,end,detached");

    // The receiver's internal slot is checked before either argument is read,
    // and a plain object is not an ArrayBuffer however much it looks like one.
    assert(run("(function(){var f=ArrayBuffer.prototype.sliceToImmutable;"
               "var calls=[];var a={valueOf:function(){calls.push('a');return 0}};"
               "var b={valueOf:function(){calls.push('b');return 1}};"
               "var names=[];"
               "var receivers=[undefined,null,42,'1',true,{},[],function(){},ArrayBuffer.prototype,"
               "new Int8Array(8),new DataView(new ArrayBuffer(8))];"
               "for(var r of receivers){try{f.call(r,a,b);names.push('ok')}catch(e){names.push(e.name)}}"
               "return names.join(',')+'|'+calls.length;})()")
           == "TypeError,TypeError,TypeError,TypeError,TypeError,TypeError,TypeError,TypeError,TypeError,"
              "TypeError,TypeError|0");

    // An immutable buffer is not a second-class one: a view reads it, and it
    // refuses the same operations the buffer made by transferToImmutable does.
    assert(run("(function(){var s=new ArrayBuffer(2).sliceToImmutable();"
               "return [s.immutable,new Uint8Array(s).length,s.detached,typeof s.transfer].join('|');})()")
           == "true|2|false|function");
}
