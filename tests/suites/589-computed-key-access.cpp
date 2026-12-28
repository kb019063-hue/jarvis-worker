// Phase 589, finding 589: computed references convert keys at each access.
TEST(computed_reference_keys_are_converted_at_each_access) {
    using namespace litebird;
    auto tree = [](const char* source, const char* expected) { TestPage page; assert(page.js.eval(source).to_string() == expected); };
    auto both = [](const char* source, const char* expected) {
        { TestPage page; assert(page.js.eval(source).to_string() == expected); }
        { TestPage page; assert(page.js.eval_bytecode(source).to_string() == expected); }
    };
    both("var s='',o={x:2},k={toString:function(){s+='t';return 'x'}};function base(){s+='b';return o}function key(){s+='k';return k}function rhs(){s+='r';return 3}var v=(base()[key()]+=rhs());String(s+'/'+o.x+'/'+v)", "bktrt/5/5");
    both("var s='',o={x:2},k={toString:function(){s+='t';return 'x'}};function key(){s+='k';return k}var v=o[key()]++;String(s+'/'+o.x+'/'+v)", "ktt/3/2");
    both("var n=0,o={x:2,y:40},k={toString:function(){n++;return n==1?'x':'y'}};var v=(o[k]+=3);String(n+'/'+o.x+'/'+o.y+'/'+v)", "2/2/5/5");
    both("var n=0,o={x:2,y:40},k={toString:function(){n++;return n==1?'x':'y'}};var v=o[k]++;String(n+'/'+o.x+'/'+o.y+'/'+v)", "2/2/3/2");
    both("var s='',o={x:2},k={toString:function(){s+='t';if(s=='t')return 'x';throw 'store'}};function rhs(){s+='r';return 3}try{o[k]+=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "trtstore/2");
    both("var s='',k={toString:function(){s+='t';gc();return 'x'}},o={x:2};function rhs(){s+='r';gc();return 3}var v=(o[k]+=rhs());String(s+'/'+o.x+'/'+v)", "trt/5/5");
    tree("var s='',o={x:0},k={toString:function(){s+='t';return 'x'}};function rhs(){s+='r';return 9}var v=(o[k]&&=rhs());String(s+'/'+o.x+'/'+v)", "t/0/0");
    tree("var s='',o={x:1},k={toString:function(){s+='t';return 'x'}};function rhs(){s+='r';return 9}var v=(o[k]||=rhs());String(s+'/'+o.x+'/'+v)", "t/1/1");
    tree("var s='',o={x:1},k={toString:function(){s+='t';return 'x'}};function rhs(){s+='r';return 9}var v=(o[k]??=rhs());String(s+'/'+o.x+'/'+v)", "t/1/1");
    tree("var s='',n=0,o={x:0,y:8},k={toString:function(){s+='t';return ++n==1?'x':'y'}};function rhs(){s+='r';return 9}var v=(o[k]||=rhs());String(s+'/'+o.x+'/'+o.y+'/'+v)", "trt/0/9/9");
    tree("var s='',o={x:1},k={toString:function(){s+='t';return 'x'}};function rhs(){s+='r';return 9}var v=(o[k]&&=rhs());String(s+'/'+o.x+'/'+v)", "trt/9/9");
    tree("var s='',o={x:null},k={toString:function(){s+='t';return 'x'}};function rhs(){s+='r';return 9}var v=(o[k]??=rhs());String(s+'/'+o.x+'/'+v)", "trt/9/9");
    tree("var s='',o={x:2},k={toString:function(){s+='t';throw 'key'}};function rhs(){s+='r';return 3}try{o[k]+=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "tkey/2");
    tree("var s='',o={x:2},k={toString:function(){s+='t';return 'x'}};function rhs(){s+='r';throw 'rhs'}try{o[k]+=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "trrhs/2");
    tree("var s='',o={x:2},k={toString:function(){s+='t';return 'x'}};try{null[k]++}catch(e){s+=e.name}String(s)", "TypeError");
    tree("var s='',n=0,k={toString:function(){s+='t';return ++n==1?'x':'y'}};class A{} A.prototype.x=2;class B extends A{f(){return super[k]+=3}}var b=new B;var v=b.f();String(s+'/'+b.x+'/'+b.y+'/'+v)", "tt/2/5/5");
    tree("var s='',k={toString:function(){s+='t';return 'x'}};class A{} A.prototype.x=2;class B extends A{f(){return super[k]++}}var b=new B;var v=b.f();String(s+'/'+b.x+'/'+v)", "tt/3/2");
    tree("var s='',k={toString:function(){s+='t';return 'x'}};class A{} A.prototype.x=0;class B extends A{f(){return super[k]&&=3}}var b=new B;var v=b.f();String(s+'/'+b.x+'/'+v)", "t/0/0");
    tree("var s='',n=0,k={toString:function(){s+='t';return ++n==1?'x':'y'}};class A{} A.prototype.x=0;class B extends A{f(){return super[k]||=3}}var b=new B;var v=b.f();String(s+'/'+b.x+'/'+b.y+'/'+v)", "tt/0/3/3");
    tree("var s='',out=0;function key(){return {toString:function(){s+='t';gc();return 'x'}}}function base(){var o={};Object.defineProperty(o,'x',{get:function(){s+='g';gc();return 2},set:function(v){s+='s';gc();out=v}});return o}function rhs(){s+='r';gc();return 3}var v=(base()[key()]+=rhs());String(s+'/'+out+'/'+v)", "tgrts/5/5");
    tree("var s='',a=Symbol('a'),b=Symbol('b'),n=0,o={};o[a]=2;o[b]=7;var k={};k[Symbol.toPrimitive]=function(h){s+=h;n++;return n==1?a:b};var v=o[k]++;String(s+'/'+o[a]+'/'+o[b]+'/'+v)", "stringstring/2/3/2");
    tree("var s='',o={x:2},k={toString:function(){s+='t';return 'x'}};var v=o[k]--;var w=--o[k];String(s+'/'+o.x+'/'+v+'/'+w)", "tttt/0/2/0");
    tree("var s='',o={x:2,y:30},k={toString:function(){s+='t';return 'x'}};function rhs(){s+='r';k.toString=function(){s+='u';return 'y'};return 3}var v=(o[k]+=rhs());String(s+'/'+o.x+'/'+o.y+'/'+v)", "tru/2/5/5");
    tree("var s='',o={},k={toString:function(){s+='t';return 'x'}};Object.defineProperty(o,'x',{get:function(){s+='g';k.toString=function(){s+='u';return 'y'};return 2}});var v=o[k]++;String(s+'/'+o.y+'/'+v)", "tgu/3/2");
    tree("var s='',o={},k={toString:function(){s+='t';return 'x'}};o.x={valueOf:function(){s+='v';k.toString=function(){s+='u';return 'y'};return 4}};var v=o[k]++;String(s+'/'+o.y+'/'+v)", "tvu/5/4");
    tree("var s='',n=0,o={x:0},k={toString:function(){s+='t';if(++n==2)throw 'write';return 'x'}};function rhs(){s+='r';return 9}try{o[k]||=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "trtwrite/0");
    tree("var s='',k={toString:function(){s+='t';return 'x'}},out=0;class A{get x(){s+='g';return 2}set x(v){s+='s';out=this.marker+v}}class B extends A{f(){return super[k]+=3}}var b=new B;b.marker=10;var v=b.f();String(s+'/'+out+'/'+v)", "tgts/15/5");
}
