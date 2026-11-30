// Phase 578, finding 578: updates convert before computing and returning.
TEST(the_bytecode_vm_converts_update_operands_to_numbers) {
    using namespace litebird;
    auto agree = [](const char* source, const char* expected) {
        { TestPage page; assert(page.js.eval(source).to_string() == expected); }
        { TestPage page; assert(page.js.eval_bytecode(source).to_string() == expected); }
    };
    agree("var x='2';var r=x++;String(r+'/'+x+'/'+typeof r+'/'+typeof x)", "2/3/number/number");
    agree("var x='2';var r=++x;String(r+'/'+x+'/'+typeof r)", "3/3/number");
    agree("var x='2';var r=x--;String(r+'/'+x+'/'+typeof r)", "2/1/number");
    agree("var x='2';var r=--x;String(r+'/'+x+'/'+typeof r)", "1/1/number");
    agree("function f(){var x='0x10';var r=x++;return String(r+'/'+x+'/'+typeof r)}f()", "16/17/number");
    agree("var o={x:' 3 '};var r=o.x++;String(r+'/'+o.x+'/'+typeof r+'/'+typeof o.x)", "3/4/number/number");
    agree("var o={x:'3'};var r=++o.x;String(r+'/'+o.x+'/'+typeof r)", "4/4/number");
    agree("var o={x:'3'};var r=o['x']--;String(r+'/'+o.x+'/'+typeof r)", "3/2/number");
    agree("var x=true;var r=x++;String(r+'/'+x+'/'+typeof r)", "1/2/number");
    agree("var x=null;var r=x--;String(r+'/'+x+'/'+typeof r)", "0/-1/number");
    agree("var x=undefined;var r=x++;String(r+'/'+x+'/'+typeof r)", "NaN/NaN/number");
    agree("var x='no';var r=++x;String(r+'/'+x+'/'+typeof r)", "NaN/NaN/number");
    agree("var x=-0;var r=x++;String(1/r+'/'+x)", "-Infinity/1");
    agree("var x=Infinity;var r=x--;String(r+'/'+x)", "Infinity/Infinity");
    agree("var s='',x={valueOf:function(){s+='v';return '4'}};var r=x++;String(s+'/'+r+'/'+x+'/'+typeof r)", "v/4/5/number");
    agree("var s='',x={valueOf:function(){s+='v';return {}},toString:function(){s+='t';return '6'}};var r=--x;String(s+'/'+r+'/'+x)", "vt/5/5");
    agree("var s='',x={};x[Symbol.toPrimitive]=function(h){s+=h;return '7'};var r=x++;String(s+'/'+r+'/'+x)", "number/7/8");
    agree("var s='',x={valueOf:function(){s+='v';throw 'coerce'}};try{x++}catch(e){s+=e}String(s+'/'+typeof x)", "vcoerce/object");
    agree("var x=Symbol('x');try{x++}catch(e){String(e.name+'/'+typeof x)}", "TypeError/symbol");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return {valueOf:function(){s+='v';return '4'}}},set:function(v){s+='s'+v}});var r=o.x++;String(s+'/'+r+'/'+typeof r)", "gvs5/4/number");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return {valueOf:function(){s+='v';throw 'bad'}}},set:function(v){s+='s'}});try{o.x++}catch(e){s+=e}String(s)", "gvbad");
    agree("var s='';function base(){s+='b';return {x:{valueOf:function(){s+='v';gc();return 3}}}}var r=base().x++;String(s+'/'+r)", "bv/3");
    agree("var s='',x={valueOf:function(){s+='v';gc();return '3'}};var r=x++;String(s+'/'+r+'/'+x)", "v/3/4");
    agree("var x={valueOf:function(){return {}}};x.toString=function(){return {}};try{x++}catch(e){String(e.name+'/'+typeof x)}", "TypeError/object");
    agree("var s='',x={valueOf:function(){s+='v';return 4}};function f(){try{return x++}finally{s+='f'}}String(f()+'/'+x+'/'+s)", "4/5/vf");
    // Keep an otherwise unreachable conversion operand alive across GC.
    agree("var x={tag:7,valueOf:function(){x=null;gc();return this.tag}};var r=x++;String(r+'/'+x)", "7/8");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){return {tag:4,valueOf:function(){gc();return this.tag}}},set:function(v){s+=v}});var r=o.x++;String(r+'/'+s)", "4/5");
    agree("var s='',x={};x[Symbol.toPrimitive]=function(h){s+=h;return Symbol('x')};try{x++}catch(e){s+=e.name}String(s+'/'+typeof x)", "numberTypeError/object");
}
