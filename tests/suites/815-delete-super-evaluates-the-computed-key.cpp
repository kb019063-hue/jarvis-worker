// Phase 815: delete super evaluates a computed expression, but never converts
// its result to a property key. Expected results were checked with Node 22.
TEST(delete_super_evaluates_the_computed_key_without_converting_it) {
    using namespace litebird;
    TestPage page;
    auto run = [&](const char* source) { return page.js.eval(source).to_string(); };
    assert(run("(function(){var n=0;class A{m(){delete super[(n++,'x')]}}"
               "try{new A().m()}catch(e){return e.name+':'+n}})()") == "ReferenceError:1");
    assert(run("(function(){class A{m(){delete super[null.boom]}}"
               "try{new A().m()}catch(e){return e.name}})()") == "TypeError");
    assert(run("(function(){var n=0,k={toString:function(){n+=100;throw 42}};"
               "class A{m(){delete super[(n++,k)]}}"
               "try{new A().m()}catch(e){return e.name+':'+n}})()") == "ReferenceError:1");
    assert(run("(function(){var n=0,k={valueOf:function(){n+=10;return 1},"
               "toString:function(){n+=100;return 'x'}};class A{static m(){delete super[(n++,k)]}}"
               "try{A.m()}catch(e){return e.name+':'+n}})()") == "ReferenceError:1");
    assert(run("(function(){var n=0;class A extends null{m(){delete super[(n++,'x')]}}"
               "try{Object.create(A.prototype).m()}catch(e){return e.name+':'+n}})()") == "ReferenceError:1");
    assert(run("(function(){var n=0,o={m(){delete super[(n++,'x')]}};"
               "try{o.m()}catch(e){return e.name+':'+n}})()") == "ReferenceError:1");
    assert(run("(function(){var n=0;function fail(){n++;throw 'key error'}"
               "class A{m(){delete super[fail()]}}try{new A().m()}catch(e){return e+':'+n}})()") == "key error:1");
    assert(run("(function(){class A{m(){delete super.x}}try{new A().m()}catch(e){return e.name}})()") == "ReferenceError");
}
