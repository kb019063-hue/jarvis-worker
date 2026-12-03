// ECMA-262's %RegExpStringIteratorPrototype% has no built-in return.
// Early termination still calls a user-provided return through IteratorClose.
TEST(regexp_string_iterator_closing_follows_the_iterator_protocol) {
    TestPage page;
    auto run = [&](const char* src) { return page.js.eval(src).to_string(); };
    assert(run(R"JS((function(){var i='aaa'.matchAll(/a/g),p=Object.getPrototypeOf(i);
      return [typeof i.return,Object.prototype.hasOwnProperty.call(i,'return'),
      Object.prototype.hasOwnProperty.call(p,'return'),Object.getPrototypeOf(p)===Iterator.prototype].join('|');})())JS") == "undefined|false|false|true");
    assert(run(R"JS((function(){var i='aaa'.matchAll(/a/g),a=[];
      for(var m of i){a.push(m.index);break}a.push(i.next().value.index);return a.join('|');})())JS") == "0|1");
    assert(run(R"JS((function(){var i='aaa'.matchAll(/a/g),a=[];
      i.return=function(){a.push(this===i?'called':'bad');return {done:true}};
      for(var m of i){a.push(m.index);break}a.push(i.next().value.index);return a.join('|');})())JS") == "0|called|1");
    assert(run(R"JS((function(){var i='aaa'.matchAll(/a/g),calls=0;
      i.return=function(){calls++;return {}};var x=Array.from(i);
      return [x.length,calls,i.next().done].join('|');})())JS") == "3|0|true");
    assert(run(R"JS((function(){var i='aaa'.matchAll(/a/g),calls=0;
      i.return=function(){calls++;return {}};var h=i.take(1);
      return [h.next().value.index,h.next().done,calls,i.next().value.index].join('|');})())JS") == "0|true|1|1");
    assert(run(R"JS((function(){var i='a'.matchAll(/a/g);i.return=1;
      try{for(var m of i)break;return 'none'}catch(e){return e.name}})())JS") == "TypeError");
    assert(run(R"JS((function(){var i='a'.matchAll(/a/g);i.return=function(){return 3};
      try{for(var m of i)break;return 'none'}catch(e){return e.name}})())JS") == "TypeError");
    assert(run(R"JS((function(){var i='a'.matchAll(/a/g);i.return=function(){throw new Error('return')};
      try{for(var m of i)throw new RangeError('body')}catch(e){return e.name+':'+e.message}})())JS") == "RangeError:body");
    assert(run(R"JS((function(){var i='aaa'.matchAll(/a/g),calls=0;
      Object.defineProperty(i,'return',{get:function(){calls++;return null}});
      for(var m of i)break;return [calls,i.next().value.index].join('|');})())JS") == "1|1");
    assert(run(R"JS((function(){var i='a'.matchAll(/a/g),p=Object.getPrototypeOf(i),calls=0;
      p.return=function(){calls++;return {}};try{for(var m of i)break}finally{delete p.return}
      return calls;})())JS") == "1");
}
