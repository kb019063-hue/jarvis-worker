// Phase 588, finding 588: computed references preserve base and raw key.
TEST(the_bytecode_vm_retains_computed_assignment_references) {
    using namespace litebird;
    auto agree = [](const char* source, const char* expected) {
        { TestPage page; assert(page.js.eval(source).to_string() == expected); }
        { TestPage page; assert(page.js.eval_bytecode(source).to_string() == expected); }
    };
    auto vm_only = [](const char* source, const char* expected) {
        TestPage page; assert(page.js.eval_bytecode(source).to_string() == expected);
    };
    agree("var s='',o={x:2};function base(){s+='b';return o}function key(){s+='k';return 'x'}function rhs(){s+='r';return 7}var v=(base()[key()]=rhs());String(s+'/'+o.x+'/'+v)", "bkr/7/7");
    agree("var s='';function base(){s+='b';throw 'base'}function key(){s+='k';return 'x'}function rhs(){s+='r';return 7}try{base()[key()]=rhs()}catch(e){s+=e}String(s)", "bbase");
    agree("var s='',o={};function base(){s+='b';return o}function key(){s+='k';throw 'key'}function rhs(){s+='r';return 7}try{base()[key()]=rhs()}catch(e){s+=e}String(s)", "bkkey");
    agree("var s='';function base(){s+='b';return null}function key(){s+='k';return 'x'}function rhs(){s+='r';return 7}try{base()[key()]=rhs()}catch(e){s+=e.name}String(s)", "bkrTypeError");
    agree("var s='';function base(){s+='b';return null}function key(){s+='k';return 'x'}function rhs(){s+='r';throw 'rhs'}try{base()[key()]=rhs()}catch(e){s+=e}String(s)", "bkrrhs");
    agree("var s='',k={toString:function(){s+='t';return 'x'}};function key(){s+='k';return k}function rhs(){s+='r';return 7}try{null[key()]=rhs()}catch(e){s+=e.name}String(s)", "krTypeError");
    agree("var s='',a={x:2},b={x:40},n=0;function base(){s+='b';n++;return n==1?a:b}function key(){s+='k';return 'x'}function rhs(){s+='r';return 3}var v=(base()[key()]+=rhs());String(s+'/'+a.x+'/'+b.x+'/'+v)", "bkr/5/40/5");
    agree("var s='',a={x:2,y:40},n=0;function key(){s+='k';n++;return n==1?'x':'y'}var v=(a[key()]+=3);String(s+'/'+a.x+'/'+a.y+'/'+v)", "k/5/40/5");
    agree("var s='',a={x:2},b={x:40},o=a,k='x';function rhs(){s+='r';o=b;k='y';gc();return 3}var v=(o[k]+=rhs());String(s+'/'+a.x+'/'+b.x+'/'+v)", "r/5/40/5");
    agree("var a={x:12};String((a['x']-=5)+'/'+(a['x']*=3)+'/'+(a['x']/=3)+'/'+(a['x']%=4)+'/'+a.x)", "7/21/7/3/3");
    agree("var s='',a={x:2},b={x:40},n=0;function base(){s+='b';n++;return n==1?a:b}function key(){s+='k';return 'x'}var v=base()[key()]++;String(s+'/'+a.x+'/'+b.x+'/'+v)", "bk/3/40/2");
    agree("var s='',a={x:'2'},b={x:40},n=0;function base(){s+='b';n++;return n==1?a:b}function key(){s+='k';return 'x'}var v=++base()[key()];String(s+'/'+a.x+'/'+b.x+'/'+v+'/'+typeof v)", "bk/3/40/3/number");
    agree("var a={x:2},n=0;function key(){n++;return 'x'}var p=a[key()]--;var q=--a[key()];String(n+'/'+a.x+'/'+p+'/'+q)", "2/0/2/0");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return 2},set:function(v){s+='s'+v}});function base(){s+='b';return o}function key(){s+='k';return 'x'}function rhs(){s+='r';return 3}var v=(base()[key()]+=rhs());String(s+'/'+v)", "bkgrs5/5");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return '2'},set:function(v){s+='s'+v}});function key(){s+='k';return 'x'}var v=o[key()]++;String(s+'/'+v+'/'+typeof v)", "kgs3/2/number");
    agree("var s='';function base(){s+='b';return null}function key(){s+='k';return 'x'}function rhs(){s+='r';return 3}try{base()[key()]+=rhs()}catch(e){s+=e.name}String(s)", "bkTypeError");
    agree("var s='';function base(){s+='b';return undefined}function key(){s+='k';return 'x'}try{base()[key()]++}catch(e){s+=e.name}String(s)", "bkTypeError");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';throw 'get'}});function key(){s+='k';return 'x'}function rhs(){s+='r';return 3}try{o[key()]+=rhs()}catch(e){s+=e}String(s)", "kgget");
    agree("var s='',o={x:2};function key(){s+='k';return 'x'}function rhs(){s+='r';throw 'rhs'}try{o[key()]+=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "krrhs/2");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return 2},set:function(v){s+='s';throw 'set'}});function key(){s+='k';return 'x'}try{o[key()]++}catch(e){s+=e}String(s)", "kgsset");
    agree("var k=Symbol('k'),o={};o[k]=3;var v=o[k]++;String(v+'/'+o[k])", "3/4");
    agree("var a={},b={};var v=(a['x']=b['y']=4);String(a.x+'/'+b.y+'/'+v)", "4/4/4");
    agree("var s='',o={x:3};function key(){s+='k';return 'x'}function f(){try{return o[key()]++}finally{s+='f'}}String(f()+'/'+o.x+'/'+s)", "3/4/kf");
    agree("var out=0;function base(){var o={};Object.defineProperty(o,'x',{get:function(){gc();return 5},set:function(v){out=v}});return o}function rhs(){gc();return 2}var v=(base()['x']+=rhs());String(out+'/'+v)", "7/7");
    agree("var out=0;function base(){var o={};Object.defineProperty(o,'x',{get:function(){gc();return '5'},set:function(v){gc();out=v}});return o}var v=base()['x']++;String(out+'/'+v)", "6/5");
    agree("var out=0;function base(){var o={};Object.defineProperty(o,'x',{set:function(v){gc();out=v}});return o}function key(){return {toString:function(){gc();return 'x'}}}function rhs(){gc();return 9}var v=(base()[key()]=rhs());String(out+'/'+v)", "9/9");
    agree("var s='',it={};it[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return {}}}};function key(){s+='k';return 'x'}function rhs(){s+='r';return 2}try{for(var x of it){null[key()]=rhs()}}catch(e){s+=e.name}String(s)", "krcTypeError");
    agree("var s='',o={x:2};function key(){s+='k';throw 'key'}try{o[key()]++}catch(e){s+=e}String(s+'/'+o.x)", "kkey/2");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){return {valueOf:function(){s+='v';return '4'}}},set:function(x){s+='s'+x}});function key(){s+='k';return 'x'}var v=o[key()]++;String(s+'/'+v+'/'+typeof v)", "kvs5/4/number");
    // Node witnesses; the tree-walker has a separate object-key ordering defect.
    vm_only("var s='',o={},k={toString:function(){s+='t';return 'x'}};function rhs(){s+='r';return 7}var v=(o[k]=rhs());String(s+'/'+o.x+'/'+v)", "rt/7/7");
    vm_only("var s='',k={toString:function(){s+='t';return 'x'}};function base(){s+='b';return {}}function key(){s+='k';return k}function rhs(){s+='r';throw 'rhs'}try{base()[key()]=rhs()}catch(e){s+=e}String(s)", "bkrrhs");
    vm_only("var s='',o={x:2},k={toString:function(){s+='t';return 'x'}};function base(){s+='b';return o}function key(){s+='k';return k}function rhs(){s+='r';return 3}var v=(base()[key()]+=rhs());String(s+'/'+o.x+'/'+v)", "bktrt/5/5");
    vm_only("var s='',o={x:2},k={toString:function(){s+='t';return 'x'}};function key(){s+='k';return k}var v=o[key()]++;String(s+'/'+o.x+'/'+v)", "ktt/3/2");
    vm_only("var n=0,o={x:2,y:40},k={toString:function(){n++;return n==1?'x':'y'}};var v=(o[k]+=3);String(n+'/'+o.x+'/'+o.y+'/'+v)", "2/2/5/5");
    vm_only("var n=0,o={x:2,y:40},k={toString:function(){n++;return n==1?'x':'y'}};var v=o[k]++;String(n+'/'+o.x+'/'+o.y+'/'+v)", "2/2/3/2");
    vm_only("var s='',o={x:2},k={toString:function(){s+='t';if(s=='t')return 'x';throw 'store'}};function rhs(){s+='r';return 3}try{o[k]+=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "trtstore/2");
    vm_only("var s='',k={toString:function(){s+='t';return 'x'}},o={x:1};function rhs(){s+='r';return 4}var v=(o[k]=rhs());String(s+'/'+o.x+'/'+v)", "rt/4/4");
    vm_only("var s='',k={toString:function(){s+='t';gc();return 'x'}},o={x:2};function rhs(){s+='r';gc();return 3}var v=(o[k]+=rhs());String(s+'/'+o.x+'/'+v)", "trt/5/5");
}
