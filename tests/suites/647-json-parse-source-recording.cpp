// The source-recording and non-recording parser paths return the same values;
// reviver records preserve parse occurrences after duplicate keys and mutation.
TEST(json_parse_source_records_are_only_made_for_revivers) {
    TestPage page;
    auto run = [&](const char* src) { return page.js.eval(src).to_string(); };
    assert(run(R"JS((function(){
      var text='{"x":1.00,"x":2e0,"a":[null,true,"\\u0061",-0,1e999],"o":{"z":3}}';
      var plain=JSON.parse(text), ignored=JSON.parse(text, 42);
      var identity=JSON.parse(text,function(k,v){return v});
      return JSON.stringify(plain)===JSON.stringify(identity) &&
        JSON.stringify(ignored)===JSON.stringify(identity) &&
        Object.is(plain.a[3],-0) && plain.a[4]===Infinity;
    })())JS") == "true");
    assert(run(R"JS((function(){
      var out=[];
      JSON.parse('{"x":1.00,"x":2e0,"x":3.000,"y":["\\u0061",null]}',
        function(k,v,c){if('source' in c) out.push(k+'='+c.source);return v});
      return out.join('|');
    })())JS") == "x=3.000|0=\"\\u0061\"|1=null");
    assert(run(R"JS((function(){
      var out=[];
      JSON.parse('{"a":0,"b":1.00,"c":2.00,"d":{"x":3.00}}',function(k,v,c){
        if(k==='a'){this.b=1; delete this.c; this.d={x:3}}
        if(k==='b'||k==='c'||k==='x') out.push(k+'='+('source' in c?c.source:'absent'));
        return v;
      });return out.join('|');
    })())JS") == "b=1.00|c=absent|x=absent");
    // SameValue distinguishes signed zeros. Node v22's forward -0 to +0
    // optimization retains the old source; the standard's SameValue does not.
    assert(run(R"JS((function(){var seen;
      JSON.parse('{"a":0,"b":-0}',function(k,v,c){if(k==='a')this.b=0;
      if(k==='b')seen=('source' in c);return v});return seen;
    })())JS") == "false");
    assert(run(R"JS((function(){var s=[];
      JSON.parse('  [1.00,{"a":2.00,"a":3.00}]  ',function(k,v,c){
        if(k==='a')s.push(c.source); if(k==='0')s.push(c.source);
        if(k==='a')s.push(JSON.parse('4.00',function(k,v,c){return c.source}));
        return v});return s.join('|');
    })())JS") == "1.00|3.00|4.00");
    // Syntax errors are identical with no reviver, non-callable and callable.
    assert(run(R"JS((function(){var out=[];[undefined,null,function(k,v){return v}].forEach(function(r){
      try { JSON.parse('{"x":[1,]}',r);out.push('no throw'); }
      catch(e){out.push(e.name)} }); return out.join('|')})())JS") == "SyntaxError|SyntaxError|SyntaxError");
}
