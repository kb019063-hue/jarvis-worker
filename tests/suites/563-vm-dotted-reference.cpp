// Phase 563, finding 563: retain dotted compound/update references.
TEST(the_bytecode_vm_evaluates_dotted_reference_bases_once) {
    using namespace litebird;
    auto agree = [](const char* source, const char* expected) {
        { TestPage page; assert(page.js.eval(source).to_string() == expected); }
        { TestPage page; assert(page.js.eval_bytecode(source).to_string() == expected); }
    };
    agree("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=(base().x+=3);String(n+'/'+a.x+'/'+b.x+'/'+v)", "1/5/40/5");
    agree("var a={x:12},b={x:50},n=0;function base(){n++;return n==1?a:b}var v=(base().x-=5);String(n+'/'+a.x+'/'+b.x+'/'+v)", "1/7/50/7");
    agree("var a={x:6},n=0;function base(){n++;return a}var v=(base().x*=3);String(n+'/'+a.x+'/'+v)", "1/18/18");
    agree("var a={x:12},n=0;function base(){n++;return a}var v=(base().x/=3);String(n+'/'+a.x+'/'+v)", "1/4/4");
    agree("var a={x:13},n=0;function base(){n++;return a}var v=(base().x%=5);String(n+'/'+a.x+'/'+v)", "1/3/3");
    agree("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=base().x++;String(n+'/'+a.x+'/'+b.x+'/'+v)", "1/3/40/2");
    agree("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=++base().x;String(n+'/'+a.x+'/'+b.x+'/'+v)", "1/3/40/3");
    agree("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=base().x--;String(n+'/'+a.x+'/'+b.x+'/'+v)", "1/1/40/2");
    agree("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=--base().x;String(n+'/'+a.x+'/'+b.x+'/'+v)", "1/1/40/1");
    agree("var s='',v=2,o={};Object.defineProperty(o,'x',{get:function(){s+='g';return v},set:function(x){s+='s';v=x}});function base(){s+='b';return o}function rhs(){s+='r';return 3}var result=(base().x+=rhs());String(s+'/'+v+'/'+result)", "bgrs/5/5");
    agree("var s='',v=2,o={};Object.defineProperty(o,'x',{get:function(){s+='g';return v},set:function(x){s+='s';v=x}});function base(){s+='b';return o}var result=base().x++;String(s+'/'+v+'/'+result)", "bgs/3/2");
    agree("var a={x:1},b={x:4},o=a;function rhs(){o=b;return 2}var v=(o.x+=rhs());String(a.x+'/'+b.x+'/'+v)", "3/4/3");
    agree("var a={x:2},b={x:4},n=0;function base(){n++;return a}var v=(base().x+=(b.x*=2));String(n+'/'+a.x+'/'+b.x+'/'+v)", "1/10/8/10");
    agree("var s='';function base(){s+='b';throw 'base'}function rhs(){s+='r';return 2}try{base().x+=rhs()}catch(e){s+=e}String(s)", "bbase");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';throw 'get'}});function base(){s+='b';return o}function rhs(){s+='r';return 2}try{base().x+=rhs()}catch(e){s+=e}String(s)", "bgget");
    agree("var s='',o={x:1};function base(){s+='b';return o}function rhs(){s+='r';throw 'rhs'}try{base().x+=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "brrhs/1");
    agree("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return 1},set:function(x){s+='s';throw 'set'}});function base(){s+='b';return o}try{base().x++}catch(e){s+=e}String(s)", "bgsset");
    agree("var s='';function base(){s+='b';return null}function rhs(){s+='r';return 2}try{base().x+=rhs()}catch(e){s+=e.name}String(s)", "bTypeError");
    agree("var s='';function base(){s+='b';return undefined}try{base().x++}catch(e){s+=e.name}String(s)", "bTypeError");
    agree("var out=0;function base(){var o={};Object.defineProperty(o,'x',{get:function(){gc();return 5},set:function(v){out=v}});return o}function rhs(){gc();return 2}var v=(base().x+=rhs());String(out+'/'+v)", "7/7");
    agree("var out=0;function base(){var o={};Object.defineProperty(o,'x',{get:function(){gc();return 5},set:function(v){gc();out=v}});return o}var v=base().x++;String(out+'/'+v)", "6/5");
    agree("var s='',o={x:2};function base(){s+='b';return o}function f(){try{return base().x++}finally{s+='f'}}String(f()+'/'+s)", "2/bf");
}
