// Phase 630, finding 630: Web IDL iterable interfaces have their own iterator prototypes.
TEST(web_idl_iterators_have_distinct_prototypes_and_brands) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        var failures=[];
        function same(n,a,b) { if (a !== b) failures.push(n+': '+String(a)+' != '+String(b)); }
        function rejects(n,fn,receiver) {
            try { fn.call(receiver); failures.push(n+': no error'); }
            catch(e) { if (!e || e.name !== 'TypeError') failures.push(n+': wrong error'); }
        }
        try {
            var p=new URLSearchParams('a=1&b=2'), f=new FormData(); f.append('c','3'); f.append('d','4');
            var pi=p.entries(), fi=f.entries(), pp=Object.getPrototypeOf(pi), fp=Object.getPrototypeOf(fi);
            same('different prototypes', pp===fp, false);
            same('params tag', Object.prototype.toString.call(pi), '[object URLSearchParams Iterator]');
            same('form tag', Object.prototype.toString.call(fi), '[object FormData Iterator]');
            same('params tag value', Object.getOwnPropertyDescriptor(pp,Symbol.toStringTag).value,'URLSearchParams Iterator');
            same('form tag value', Object.getOwnPropertyDescriptor(fp,Symbol.toStringTag).value,'FormData Iterator');
            same('tag enumerable', Object.getOwnPropertyDescriptor(pp,Symbol.toStringTag).enumerable,false);
            same('next enumerable', Object.getOwnPropertyDescriptor(pp,'next').enumerable,true);
            same('next writable', Object.getOwnPropertyDescriptor(fp,'next').writable,true);
            same('next configurable', Object.getOwnPropertyDescriptor(fp,'next').configurable,true);
            same('params no own next', Object.prototype.hasOwnProperty.call(pi,'next'),false);
            same('form no own next', Object.prototype.hasOwnProperty.call(fi,'next'),false);
            same('params iterator self', pi[Symbol.iterator](), pi);
            same('form iterator self', fi[Symbol.iterator](), fi);
            rejects('params next on form',pp.next,fi); rejects('form next on params',fp.next,pi);
            rejects('params forged',pp.next,Object.create(pp)); rejects('form forged',fp.next,Object.create(fp));
            same('params not consumed', pi.next().value.join('='), 'a=1');
            same('form not consumed', fi.next().value.join('='), 'c=3');
            same('params keys',p.keys().next().value,'a'); same('params values',p.values().next().value,'1');
            same('form keys',f.keys().next().value,'c'); same('form values',f.values().next().value,'3');
            p.append('e','5'); f.append('g','6');
            same('params live second', pi.next().value.join('='), 'b=2');
            same('params live appended', pi.next().value.join('='), 'e=5');
            same('form live second', fi.next().value.join('='), 'd=4');
            same('form live appended', fi.next().value.join('='), 'g=6');
            same('params exhausted',pi.next().done,true); same('form exhausted',fi.next().done,true);
            var old=pp.next, calls=0; pp.next=function(){calls++;return {done:true};};
            var count=0; for(var v of p) count++; pp.next=old;
            same('overridden next',calls,1); same('no steps',count,0);
            var saved=(function(){return new URLSearchParams('z=9').entries();})(); gc();
            same('iterator keeps params',saved.next().value.join('='),'z=9');
            var fsaved=(function(){var q=new FormData();q.append('x','y');return q.entries();})();gc();
            same('iterator keeps form',fsaved.next().value.join('='),'x=y');
            var moved=p.entries(); Object.setPrototypeOf(moved,Object.prototype);
            same('brand survives prototype change',pp.next.call(moved).value.join('='),'a=1');
        } catch(e) { failures.push('unexpected: '+String(e)); }
        failures.join('|');
    )JS");
    if (result.to_string() != "") std::cerr << result.to_string() << std::endl;
    assert(result.to_string() == "");
    JsValue local = page.js.eval("new URLSearchParams('a=1').entries()");
    TestPage other_page;
    JsValue foreign = other_page.js.eval("new URLSearchParams('b=2').entries()");
    assert(local.prototype_object() != foreign.prototype_object());
    JsValue local_next = local.get_property("next"), foreign_next = foreign.get_property("next");
    assert(js_call(local_next, foreign, {}).get_property("value").get_property("0").to_string() == "b");
    assert(js_call(foreign_next, local, {}).get_property("value").get_property("0").to_string() == "a");
    JsValue local_form = page.js.eval("var x=new FormData(); x.append('c','3'); x.entries()");
    JsValue foreign_form = other_page.js.eval("var x=new FormData(); x.append('d','4'); x.entries()");
    assert(local_form.prototype_object() != foreign_form.prototype_object());
    assert(js_call(local_form.get_property("next"), foreign_form, {}).get_property("value").get_property("0").to_string() == "d");
    assert(js_call(foreign_form.get_property("next"), local_form, {}).get_property("value").get_property("0").to_string() == "c");
}
