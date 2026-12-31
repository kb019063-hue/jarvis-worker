#!/usr/bin/env python3
"""Checks that the bytecode VM answers what the tree-walker answers.

Why this exists
---------------
ROADMAP row 7 asks for the bytecode VM to become the engine, with the
tree-walker kept as a **differential oracle**: two independent implementations
of the same standard, run on the same script, required to agree. That plan has
a prerequisite nobody had built -- a way to run both and compare -- and without
it the VM was free to rot. It did:

    $ ./build/litebird --run-js 'var x = 5; x * 2' --dump-bytecode
    Cannot compile to bytecode: Function-scoped var is not supported ...

The compiler refused `var`, so it could not compile any ordinary script, and
`grep -rn eval_bytecode tests/ tools/` found nothing at all: no test, no
checker, no caller. A subsystem nothing calls cannot fail, and so it did not.

So this harness is the first half of the work rather than a side effect of it.
It runs every case through `tools/conformance/bytecode_probe`, which evaluates
the same script twice -- once in `JsInterpreter::run` with an eval-style script
checkpoint and once in `JsInterpreter::eval_bytecode` -- and requires the two
completions to be equal. Values and uncaught thrown values are compared by
JavaScript type and string representation, with negative zero distinguished
from positive zero; the probe's ASCII-escaped payload
is reversibly decoded, and compiler errors have a distinct tag. A conversion
that itself throws is an inconclusive failure, never agreement.

The corpus is split in two, deliberately:

  * ``agrees`` -- cases both paths must answer alike. A failure here is a
    defect in one of them, and the case does not go in this list until the two
    agree for a reason that has been read.
  * ``refuses`` -- cases the **compiler** still refuses, each with the message
    it refuses with. These are not passes: they are the work remaining, kept
    visible and counted so the list shrinks and cannot quietly grow.

A case that starts agreeing while it is in ``refuses`` fails the run, the way
the pixel oracle's `FIXED` does: the corpus shrinks rather than accumulating
excuses.

    python3 tools/conformance/verify_bytecode_agreement.py build/bytecode_probe
    python3 tools/conformance/verify_bytecode_agreement.py --list
    python3 tools/conformance/verify_bytecode_agreement.py --self-test

`--self-test` does not touch the engine: it checks this script's own reading of
the probe's output on fixed texts, so a harness that has stopped noticing a
disagreement is visible before it is trusted. `--dump` writes every answer out,
which is how a case gets moved from one list to the other.
"""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from dataclasses import dataclass


@dataclass(frozen=True)
class Case:
    """One script, and what the two paths must do with it."""

    source: str
    note: str


# Both paths must answer these alike. Each was run on the engine and read
# before it was written here; none of them is a guess.
AGREES: list[Case] = [
    # Positive and negative zero must retain their sign through both kinds of
    # completion, not just through explicit String(...) observations.
    Case("0", "positive zero result"),
    Case("-0", "negative zero result"),
    Case("-(-0)", "negating negative zero"),
    Case("-1*0", "multiplication produces negative zero"),
    Case("1/(-Infinity)", "division produces negative zero"),
    Case("Math.round(-0.1)", "round produces negative zero"),
    Case("throw 0", "positive zero throw"),
    Case("throw -0", "negative zero throw"),
    Case("throw -1*0", "computed negative zero throw"),
    # Phase 727: uncaught throws complete their outer checkpoint.
    Case("var v=1;Promise.resolve().then(function(){v=2});throw {toString:function(){return String(v)}}", "promise mutates thrown global"),
    Case("var o={x:1,toString:function(){return String(this.x)}};queueMicrotask(function(){o.x=7});throw o", "queue mutates thrown object"),
    Case("var o={s:'',toString:function(){return this.s}};queueMicrotask(function(){o.s+='a'});queueMicrotask(function(){o.s+='b'});throw o", "jobs FIFO before thrown conversion"),
    Case("var o={s:'',toString:function(){return this.s}};queueMicrotask(function(){o.s+='a';queueMicrotask(function(){o.s+='c'})});queueMicrotask(function(){o.s+='b'});throw o", "nested microtask after throw"),
    Case("var o={s:'',toString:function(){return this.s}};Promise.resolve().then(function(){o.s+='a'}).then(function(){o.s+='c'});queueMicrotask(function(){o.s+='b'});throw o", "promise chain after throw"),
    Case("var x=1;queueMicrotask(function(){x=2});throw x", "primitive throw snapshot"),
    Case("var e=new TypeError('before');queueMicrotask(function(){e.message='after'});throw e", "thrown error property update"),
    Case("var o={x:1,toString:function(){return String(this.x)}};function job(){o.x=5};try{throw o}catch(e){queueMicrotask(job);throw e}", "catch rethrow object"),
    Case("var o={x:1,toString:function(){return String(this.x)}};function job(){o.x=5};try{throw 'old'}finally{queueMicrotask(job);throw o}", "finally throw replaces completion"),
    Case("var o={x:1,toString:function(){return String(this.x)}};function job(){o.x=5};try{throw o}finally{queueMicrotask(job)}", "finally schedules job"),
    Case("var o={s:'',toString:function(){return this.s}};Promise.reject('x').catch(function(x){o.s=x});throw o", "rejected promise handles throw"),
    Case("var x=1;var o={v:0,toString:function(){return String(this.v)}};queueMicrotask(function(){o.v=x});x=9;throw o", "callback sees latest global"),
    # Phase 713: host checkpoint runs queued jobs before result conversion.
    Case("var v=1,o={toString:function(){return String(v)}};Promise.resolve().then(function(){v=2});o", "promise mutation"),
    Case("var o={x:1,toString:function(){return String(this.x)}};queueMicrotask(function(){o.x=7});o", "queue microtask"),
    Case("var o={s:'',toString:function(){return this.s}};Promise.resolve().then(function(){o.s+='a'});Promise.resolve().then(function(){o.s+='b'});o", "two promise callbacks"),
    Case("var o={s:'',toString:function(){return this.s}};queueMicrotask(function(){o.s+='a';queueMicrotask(function(){o.s+='c'})});queueMicrotask(function(){o.s+='b'});o", "nested microtasks"),
    Case("var o={s:'',toString:function(){return this.s}};Promise.resolve().then(function(){o.s+='a'}).then(function(){o.s+='c'});queueMicrotask(function(){o.s+='b'});o", "promise chain"),
    Case("var v=1;Promise.resolve().then(function(){v=2});v", "primitive snapshotted"),
    Case("var o={x:1,toString:function(){return String(this.x)}};queueMicrotask(function(){o.x+=3});o.x=4;o", "object after synchronous changes"),
    Case("var o={x:0,toString:function(){return String(this.x)}};Promise.resolve(21).then(function(x){o.x=x});o", "callback receives value"),
    Case("var o={toString:function(){return String(this.x)}};queueMicrotask(function(){o.x=42});o", "late property"),
    Case("var o={x:2,toString:function(){return String(this.x)}};queueMicrotask(function(){1});o", "queue stable no mutation"),
    Case("var o={s:'',toString:function(){return this.s}};queueMicrotask(function(){o.s+='a';Promise.resolve().then(function(){o.s+='c'})});queueMicrotask(function(){o.s+='b'});o", "nested promise order"),
    Case("var o={s:'',toString:function(){return this.s}};Promise.reject('x').catch(function(x){o.s=x});o", "promise rejection recovered"),
    # Phase 703: uncaught script throws are now compared as throws.
    Case("try{throw [1]}catch([a]){{const a=3;a=4}}", "const plain assignment uncaught"),
    Case("try{throw [1]}catch([a]){{const [a]=[3];a=4}}", "const array assignment uncaught"),
    Case("try{throw [1]}catch([a]){{const [,a]=[3,4];a=5}}", "const elision assignment uncaught"),
    Case("try{throw [1]}catch([a]){{const [...a]=[3];a=4}}", "const rest assignment uncaught"),
    Case("throw undefined", "throw undefined"),
    Case("throw null", "throw null"),
    Case("throw false", "throw boolean"),
    Case("throw 42", "throw integer"),
    Case("throw \"failure\"", "throw string"),
    Case("throw \"\"", "throw empty string"),
    Case("throw \"line1\\nline2\"", "throw multiline"),
    Case("throw new TypeError(\"boom\")", "throw error"),
    Case("throw new ReferenceError(\"missing\")", "throw reference error"),
    Case("throw {x:1}", "throw plain object"),
    Case("throw {toString:function(){return \"custom\"}}", "throw custom tostring"),
    Case("try{throw \"x\"}catch(e){throw e+\"y\"}", "nested catch rethrows"),
    Case("try{throw \"x\"}finally{throw \"y\"}", "finalizer overrides throw"),
    Case("try{throw \"x\"}finally{3}", "finalizer preserves throw"),
    Case("function f(){throw \"from f\"}f()", "throw through function"),
    Case("var it={};it[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){return {}}}};var [x]=it;throw x", "throw after iterator close"),
    Case("throw \"not supported by the bytecode compiler\"", "runtime throw resembles compiler refusal"),
    Case("throw \"Switch compiled via AST interpreter\"", "runtime throw resembles alternate refusal"),
    Case("throw \"vm value 99\"", "runtime throw contains probe status"),
    Case("undefined", "successful undefined"),
    Case("\"TypeError: boom\"", "successful text resembles error"),
    # Phase 692: direct script completion, not eval delegated to the AST.
    Case("1;try{}finally{}", "empty try finally replaces prior value"),
    Case("1;try{}finally{2}", "empty try with finalizer expression"),
    Case("1;try{var a=2}finally{3}", "declaration only try"),
    Case("1;try{;}finally{4}", "empty block with semicolon"),
    Case("1;try{{}}finally{4}", "nested empty block"),
    Case("1;try{2}finally{3}", "try expression remains answer"),
    Case("1;try{2;var a=4}finally{3}", "try expression then declaration"),
    Case("1;try{if(false){2}}finally{3}", "empty conditional in try"),
    Case("1;try{try{}finally{2}}finally{3}", "nested empty try in try"),
    Case("1;try{try{2}finally{3}}finally{4}", "nested expression in try"),
    Case("1;try{2}finally{try{}finally{3}}", "finalizer nested completion ignored"),
    Case("1;try{throw 2}catch(e){}finally{3}", "catch arm empty"),
    Case("1;try{throw 2}catch(e){4}finally{3}", "catch arm value"),
    Case("1;try{}catch(e){2}finally{3}", "catch not executed"),
    Case("1;try{let a=2}finally{let b=3}", "try block local cleanup"),
    Case("1;try{let a=2;a}finally{let b=3;b}", "try value and local cleanup"),
    Case("1;try{}finally{}{}", "try survives empty following block"),
    Case("1;var i=0;while(i++<2){try{}finally{3}}", "try inside loop"),
    Case("1;var i=0;while(i++<2){try{2}finally{3}}", "try value inside loop"),
    Case("1;switch(1){case 1:try{}finally{3};break}", "try inside switch"),
    Case("1;switch(1){case 1:try{2}finally{3};break}", "try value inside switch"),
    Case("switch(1){case 1:try{10;break}finally{try{20}finally{30}}}",
         "a break through two nested finalizers keeps the value (row 95)"),
    Case("switch(1){case 1:try{10;break}finally{try{20;break}finally{30}}}",
         "a break in the inner finalizer supersedes and keeps its value (row 95)"),
    Case("switch(1){case 1:try{10;throw 2}finally{try{20;break}finally{30}}}",
         "a break in the finalizer of a throwing try keeps its value (row 95)"),
    Case("1;try{try{2}finally{throw 9}}catch(e){e}", "finalizer throws outer catch"),
    Case("1;try{try{throw 7}finally{3}}catch(e){e}finally{4}", "outer finally after caught throw"),
    Case("try{({v:7})}finally{gc()}", "object roots through finalizer"),
    Case("1;try{undefined}finally{2}", "empty try same as undefined"),
    Case("try{5}finally{try{throw [1]}catch([a]){{const a=3;a}}}", "let shadow catch within finalizer"),
    Case("1;try{}finally{};\"after\"", "last expression return fast path"),
    Case("1;try{}finally{if(false){throw 7}}", "empty finalizer abrupt branch false"),
    Case("1;if(true){2}", "if true preserves branch"),
    Case("1;if(false){2}", "if false no branch clears"),
    Case("1;if(false){2}else{3}", "if else preserves branch"),
    Case("1;if(true){var x=1}", "if empty branch clears"),
    Case("1;if(true){try{2}finally{3}}", "if nested try value"),
    Case("var i=0;while(i++<2){i}", "while value body"),
    Case("1;while(false){2}", "while zero iterations"),
    Case("var i=0;while(i++<2){2;break}", "while break preserves preceding value"),
    Case("var i=0;while(i++<2){2;if(true)break}", "while conditional break empty"),
    Case("var i=0;while(i++<2){i;continue}", "while continue preserves body"),
    Case("var i=0;while(i++<2){if(i==1){2}else{}}", "while prior body value with empty later"),
    Case("var i=0;do{i}while(i++<1)", "do while value"),
    Case("do{2;break}while(true)", "do while break"),
    Case("for(var i=0;i<2;i++){i}", "for body value"),
    Case("for(var i=0;i<2;i++){2}", "for update does not override"),
    Case("for(var i=0;i<2;i++){2;break}", "for break preserves body"),
    Case("for(var i=0;i<2;i++){i;continue}", "for continue preserves body"),
    Case("for(var x of [1,2]){x}", "for of body value"),
    Case("for(var x of [1,2]){x;break}", "for of break preserves body"),
    Case("for(var x of [1,2]){x;continue}", "for of continue preserves body"),
    Case("1;for(var x of []){x}", "for of zero iterations"),
    Case("var i=0;while(i++<2){for(var x of [1,2]){x}}", "nested loops result"),
    Case("1;if(true){2}{}", "if followed by empty block"),
    Case("function f(){if(true){2}return 3}f()", "function returns unaffected"),
    # Phase 678: caught const writes avoid eval_ast swallowing uncaught throws.
    Case("var s=\"\";try{throw [1]}catch([a]){{const a=3;s+=a}s+=\"/\"+a}String(s)", "const plain read and outer restored"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const a=3;try{a=4}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "const plain simple assignment"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const a=3;try{a+=4}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "const plain compound"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const a=3;try{a++}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "const postfix"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const a=3;try{++a}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "const prefix"),
    Case("var s=\"\";function rhs(){s+=\"r\";return 4}try{throw [1]}catch([a]){{const a=3;try{a=rhs()}catch(e){s+=e.name}}s+=\"/\"+a}String(s)", "assignment rhs evaluated first"),
    Case("var s=\"\";function rhs(){s+=\"r\";return 4}try{throw [1]}catch([a]){{const a=3;try{a+=rhs()}catch(e){s+=e.name}}s+=\"/\"+a}String(s)", "compound rhs evaluated first"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const [a]=[3];try{a=4}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "array const write"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const [,a]=[3,4];try{a=5}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "elided array const write"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const [...a]=[3,4];try{a=4}catch(e){s+=e.name}s+=\"/\"+a.length}s+=\"/\"+a}String(s)", "rest const write"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const [,...a]=[2,3];a.push(4);s+=a.join(\":\")}s+=\"/\"+a}String(s)", "const rest contents mutable"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const [a]=[];s+=String(a)}s+=\"/\"+a}String(s)", "empty array binding"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const a=3;{let a=4;a++;s+=a}s+=\"/\"+a}s+=\"/\"+a}String(s)", "nested let replaces const shadow"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const a=3;s+=a}a=4;s+=\"/\"+a}String(s)", "outer mutable after const"),
    Case("var s=\"\";try{throw [1]}catch([a]){{const a=3;s+=a}{let a=4;a=5;s+=\"/\"+a}s+=\"/\"+a}String(s)", "slot reuse let after const"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let a=3;a=4;s+=a}{const a=5;try{a=6}catch(e){s+=\"/\"+e.name}}s+=\"/\"+a}String(s)", "slot reuse const after let"),
    Case("var s=\"\",n=0;try{throw [1]}catch([a]){while(n++<3){const a=3;try{a=4}catch(e){s+=e.name}}s+=\"/\"+a}String(s)", "loop repeated const"),
    Case("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([a]){{const a=3;s+=a}s+=\"/\"+a}s+=\"/\"+a}String(s)", "nested catches"),
    Case("function f(){try{throw [1]}catch([a]){{const a=3;return a}}}String(f())", "return inner const"),
    Case("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{const a=3;s+=a;break}}}return s}String(f())", "break after const"),
    Case("function f(){var n=0,s=\"\";while(n++<3){try{throw [1]}catch([a]){{const a=3;s+=a;continue}}}return s}String(f())", "continue after const"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";return {value:9,done:false}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{const [,a]=[3,4];s+=a;try{a=2}catch(e){s+=e.name}}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "array const protocol close"),
    Case("var n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){gc();n++;return {value:{v:n},done:n>2}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{const [...a]=[3,4];gc();var s=a[0].v+\"/\"+a[1].v;try{a=0}catch(e){s+=\"/\"+e.name}}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "rest const protocol gc"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";throw \"E\"},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{const [a]=[3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "iterator throws before initialization"),
    # Phase 666: one-name rest shadows and iterator draining.
    Case("try{throw [1]}catch([a]){{let [...a]=[3];a}}", "original rest refusal"),
    Case("try{throw [1]}catch([a]){{let [,...a]=[3,4];a}}", "original elided rest refusal"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [...a]=[];s+=a.length}s+=\"/\"+a}String(s)", "empty rest and outer binding"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [...a]=[3,4,5];s+=a.join(\":\")}s+=\"/\"+a}String(s)", "several literal values"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [,,,...a]=[2,3];s+=a.length}s+=\"/\"+a}String(s)", "elisions exceed length"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [...a]=[3,4];a.push(5);s+=a.join(\":\")}s+=\"/\"+a}String(s)", "fresh mutable rest"),
    Case("var s=\"\";try{throw [1,2]}catch([a,b]){{let [,...a]=[3,4,5];s+=a.length+b}s+=a+b}String(s)", "two catch names"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [...a]=[3,4];s+=a.length;{let [,...a]=[4,5];s+=a.length}s+=a.length}s+=a}String(s)", "nested rest shadows"),
    Case("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([a]){{let [...a]=[3,4];s+=a.length}s+=a}s+=a}String(s)", "nested catch"),
    Case("var n=0,s=\"\";try{throw [1]}catch([a]){while(n++<3){let [,...a]=[2,3,4];s+=a.length}s+=a}String(s)", "loop repeated"),
    Case("function f(){try{throw [1]}catch([a]){{let [...a]=[3,4];return a}}}String(f().join(\"/\"))", "return rest array"),
    Case("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{let [,...a]=[2,3,4];s+=a.length;break}}}return s}String(f())", "break from catch"),
    Case("function f(){var n=0,s=\"\";while(n++<3){try{throw [1]}catch([a]){{let [...a]=[2,3];s+=a.length;continue}}}return s}String(f())", "continue from catch"),
    Case("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){n++;s+=\"n\";return {value:n,done:n>3}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,...a]=[3,4];s+=\":\"+a.join(\",\")}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "normal protocol drain"),
    Case("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){n++;s+=\"n\";if(n==3)throw \"E\";return {value:n,done:false}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3,4];s+=a.length}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "protocol failure after yield"),
    Case("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){n++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";if(n==2)throw \"E\";return n}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3,4];s+=a.length}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "protocol value failure"),
    Case("var n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){gc();n++;return {value:{v:n},done:n>3}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3,4];gc();var s=a[0].v+\"/\"+a[1].v+\"/\"+a[2].v}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "rest protects accumulated objects across gc"),
    Case("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){n++;var r={done:n>3};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return n}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,...a]=[3,4];s+=\":\"+a.join(\",\")}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "elided protocol value getter"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";return {done:true}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3,4];s+=a.length}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "iterator terminates immediately"),
    Case("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){n++;var r={value:n};Object.defineProperty(r,\"done\",{get:function(){s+=\"d\";if(n==2)throw \"E\";return false}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3];s+=a.length}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "done getter throws while draining"),
    Case("var s=\"\",n=0,o={},old=Array.prototype[Symbol.iterator];o[Symbol.iterator]=function(){return {next:function(){s+=\"N\";return {value:1,done:false}},return:function(){s+=\"R\";return {}}}};function iter(){return {next:function(){n++;s+=\"n\";if(n==2)throw \"E\";return {value:n,done:false}}}}try{for(var x of o){try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[2];s+=a.length}}finally{Array.prototype[Symbol.iterator]=old}}}}catch(e){s+=e}String(s)", "nested outer iterator closes on rest failure"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";return 1},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3];s+=a.length}}catch(e){s+=e.name}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "iterator non-object result"),
    Case("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{let [...a]=[3,4];try{s+=a.length;break}finally{s+=\"f\"}}}}return s}String(f())", "loop break finalizer"),
    # Phase 648: elisions in catch shadows and iterator step semantics.
    Case("try{throw [1]}catch([a]){{let [,a]=[3,4];a}}", "original refusal"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [,,,a]=[2,3,4,5];s+=a}s+=\"/\"+a}String(s)", "earlier holes and outer binding"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [a,,,]=[3,4,5,6];s+=a}s+=a}String(s)", "later holes and restored binding"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [,,a,,]=[3,4,5,6,7];s+=a}s+=a}String(s)", "holes around name"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [,,a]=[3];s+=String(a)}s+=\"/\"+a}String(s)", "exhausted before binding"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [,a]=[2,3];s+=a;{let [a,,]=[4,5];s+=a}s+=a}s+=a}String(s)", "nested shadows"),
    Case("var n=0,s=\"\";try{throw [1]}catch([a]){while(n++<3){let [,a]=[2,3];s+=a}s+=a}String(s)", "shadow in loop"),
    Case("function f(){try{throw [1]}catch([a]){{let [,a]=[2,3];return a}}}String(f())", "catch return"),
    Case("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{let [,a]=[2,3];s+=a;break}}}return s}String(f())", "catch break"),
    Case("function f(){var n=0,s=\"\";while(n++<3){try{throw [1]}catch([a]){{let [,a]=[2,3];s+=a;continue}}}return s}String(f())", "catch continue"),
    Case("var s=\"\",i=0,o={};o[Symbol.iterator]=function(){return {next:function(){i++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return i}});return r},return:function(){s+=\"r\";return {}}}};var [,x]=o;String(s+\"/\"+x)", "step value ignored"),
    Case("var s=\"\",i=0,o={};o[Symbol.iterator]=function(){return {next:function(){i++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return i}});return r},return:function(){s+=\"r\";return {}}}};var [x,,]=o;String(s+\"/\"+x)", "trailing elision ignores value"),
    Case("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){var r={done:false};Object.defineProperty(r,\"value\",{get:function(){throw \"V\"}});return r},return:function(){s+=\"r\";return {}}}};var [,,]=o;String(s)", "all holes no value"),
    Case("var s=\"\",i=0,o={};o[Symbol.iterator]=function(){return {next:function(){i++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return i}});return r},return:function(){s+=\"r\";return {}}}};try{throw o}catch([,x]){s+=x}String(s)", "catch pattern elision"),
    Case("var s=\"\",a=[1,2];Object.defineProperty(a,\"0\",{get:function(){s+=\"g\";return 7}});var [,x]=a;String(s+x)", "builtin array get still runs"),
    Case("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){var r={};Object.defineProperty(r,\"done\",{get:function(){s+=\"d\";throw \"E\"}});return r},return:function(){s+=\"r\";return {}}}};try{var [,x]=o}catch(e){s+=e}String(s)", "done getter failure does not close"),
    Case("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";throw \"E\"}});return r},return:function(){s+=\"r\";return {}}}};try{var [x]=o}catch(e){s+=e}String(s)", "value getter failure does not close"),
    Case("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return 1},return:function(){s+=\"r\";return {}}}};try{var [,x]=o}catch(e){s+=e.name}String(s)", "next nonobject no close"),
    Case("var s=\"\",i={},o={};i[Symbol.iterator]=function(){return {next:function(){var r={};Object.defineProperty(r,\"done\",{get:function(){s+=\"d\";throw \"E\"}});return r},return:function(){s+=\"i\";return {}}}};o[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:i,done:false}},return:function(){s+=\"o\";return {}}}};try{var [[,x]]=o}catch(e){s+=e}String(s)", "nested inner failure closes outer"),
    Case("var s=\"\",i=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){i++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return i}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,a,,]=[2,3];s+=a}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "custom array iterator shadow"),
    Case("var s=\"\",i=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){i++;if(i==2)throw \"E\";return {value:9,done:false}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a,,]=[2,3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "custom iterator throws after binding"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";return {value:9,done:false}},return:function(){s+=\"r\";throw \"E\"}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,a]=[2,3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "custom close throws"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){gc();s+=\"n\";return {value:{v:9},done:false}},return:function(){gc();s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,a,,]=[2,3];gc();s+=a.v}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "shadow gc iterator"),
    Case("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){var r={done:true};Object.defineProperty(r,\"value\",{get:function(){throw \"V\"}});return r},return:function(){s+=\"r\";return {}}}};var [,x]=o;String(s+\"/\"+x)", "exhaustion does not read value"),
    Case("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){return {value:undefined,done:false}},return:function(){s+=\"r\";return {}}}};function fail(){s+=\"f\";throw \"E\"}try{var [x=fail()]=o}catch(e){s+=e}String(s)", "default failure closes iterator"),
    Case("var s=\"\",i=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){i++;var r={value:9};Object.defineProperty(r,\"done\",{get:function(){if(i==2){s+=\"d\";throw \"E\"}return false}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a,,]=[2,3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "done fails after shadow initialized"),
    # Phase 634: a safe one-name destructuring shadow of an array catch binding.
    Case("try{throw [1]}catch([a]){{let [a]=[3];a}}", "original destructuring shadow refusal"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [a]=[3];s+=a}s+=\"/\"+a}String(s)", "outer binding restored"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [a]=[];s+=String(a)}s+=\"/\"+a}String(s)", "empty array binds undefined"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [a]=[3,4];s+=a}s+=a}String(s)", "surplus elements"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [a]=[\"x\"];s+=a}s+=a}String(s)", "string element"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [a]=[false,null];s+=a}s+=a}String(s)", "boolean and null"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [a]=[3];a=4;s+=a}s+=a}String(s)", "assigned shadow"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let [a]=[3];s+=a;{let [a]=[4];s+=a}s+=a}s+=a}String(s)", "nested shadows"),
    Case("var s=\"\";try{throw [1,2]}catch([a,b]){{let [a]=[3];s+=a+b}{let [b]=[4];s+=a+b}s+=a+b}String(s)", "two catch names"),
    Case("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([a]){{let [a]=[3];s+=a}s+=a}s+=a}String(s)", "nested catch"),
    Case("var s=\"\";try{throw [1]}catch([a]){if(true){let [a]=[3];s+=a}s+=a}String(s)", "if block"),
    Case("var s=\"\";try{throw [1]}catch([a]){if(false){let [a]=[3];s+=a}s+=a}String(s)", "if false"),
    Case("var n=0,s=\"\";try{throw [1]}catch([a]){while(n++<3){let [a]=[3];s+=a}s+=a}String(s)", "repeated in while"),
    Case("var s=\"\";try{throw [1]}catch([a]){for(var k of [1,2]){let [a]=[3];s+=a}s+=a}String(s)", "for of enclosing"),
    Case("var s=\"\";try{throw [1]}catch([a]){try{let [a]=[3];s+=a}finally{s+=a}}String(s)", "nested try and finalizer"),
    Case("function f(){try{throw [1]}catch([a]){{let [a]=[3];return a}}}String(f())", "return from shadow"),
    Case("var s=\"\";function f(){try{throw [1]}catch([a]){{let [a]=[3];return a}}finally{s+=\"f\"}}String(f()+\"/\"+s)", "return and finalizer"),
    Case("function f(){let x={v:7};try{throw [{v:1}]}catch([a]){{let [a]=[3];gc()}gc();return a.v+x.v}}String(f())", "object catch binding rooted"),
    Case("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{let [a]=[3];s+=a;break}}}return s}String(f())", "catch break cleans inner slot"),
    Case("function f(){var n=0,s=\"\";while(n++<3){try{throw [1]}catch([a]){{let [a]=[3];s+=a;continue}}}return s}String(f())", "catch continue cleans inner slot"),
    Case("function f(){var s=\"\";for(var x of [1,2]){try{throw [1]}catch([a]){{let [a]=[3];s+=a;break}}}return s}String(f())", "catch break closes for of"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){s+=\"n\";return {value:9,done:false}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a]=[3];s+=a}}finally{Array.prototype[Symbol.iterator]=old}s+=a}String(s)", "custom iterator and early close"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){s+=\"n\";throw \"E\"},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a]=[3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=a}String(s)", "iterator next throws"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){s+=\"n\";return {value:9,done:false}},return:function(){s+=\"r\";throw \"E\"}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a]=[3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=a}String(s)", "iterator close throws"),
    Case("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){gc();s+=\"n\";return {value:{v:9},done:false}},return:function(){gc();s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a]=[3];gc();s+=a.v}}finally{Array.prototype[Symbol.iterator]=old}s+=a}String(s)", "iterator step GC"),
    # Phase 622: a literal-initialized let may shadow a catch binding in a nested block.
    Case("try{throw [1]}catch([a]){{let a=3;a}}", "original nested catch shadowing refusal"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let a=3;s+=a}s+=\"/\"+a}String(s)", "outer binding restored"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let a=3;a=4;s+=a}s+=\"/\"+a}String(s)", "assignment to shadow"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let a;s+=String(a);a=4;s+=a}s+=\"/\"+a}String(s)", "empty initializer"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let a=\"s\";s+=a}s+=a}String(s)", "string literal"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let a=true;s+=a}s+=a}String(s)", "boolean literal"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let a=null;s+=a}s+=a}String(s)", "null literal"),
    Case("var s=\"\";try{throw [1]}catch([a]){{let a=3;s+=a;{let a=4;s+=a}s+=a}s+=a}String(s)", "two shadow levels"),
    Case("var s=\"\";try{throw [1,2]}catch([a,b]){{let a=3;s+=a+b}{let b=4;s+=a+b}s+=a+b}String(s)", "two catch bindings"),
    Case("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([a]){{let a=3;s+=a}s+=a}s+=a}String(s)", "nested catch binding"),
    Case("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([b]){{let a=3;s+=a+b}s+=a+b}}String(s)", "nested catch different binding"),
    Case("var s=\"\";try{throw [1]}catch([a]){if(true){let a=3;s+=a}s+=a}String(s)", "if block"),
    Case("var s=\"\";try{throw [1]}catch([a]){if(false){let a=3;s+=a}s+=a}String(s)", "if false skips inner block"),
    Case("var s=\"\",n=0;try{throw [1]}catch([a]){while(n++<3){{let a=3;s+=a}}s+=a}String(s)", "loop creates shadow each iteration"),
    Case("var s=\"\";try{throw [1]}catch([a]){try{let a=3;s+=a}finally{s+=a}}String(s)", "inner try and finally"),
    Case("var s=\"\";try{throw [1]}catch([a]){try{s+=a}finally{let a=3;s+=a}s+=a}String(s)", "inner finally shadow"),
    Case("var s=\"\";try{throw [1]}catch([a]){for(var x of [1,2]){let a=3;s+=a}s+=a}String(s)", "shadow inside for of"),
    Case("function f(){try{throw [1]}catch([a]){{let a=3;return a}}}String(f())", "return from shadow"),
    Case("var s=\"\";function f(){try{throw [1]}catch([a]){{let a=3;return a}}finally{s+=\"f\"}}String(f()+\"/\"+s)", "return through finally"),
    Case("function f(){let x={v:7};try{throw [{v:1}]}catch([a]){{let a=3;gc()}gc();return a.v+x.v}}String(f())", "catch object remains rooted"),
    Case("function f(){let a=7;try{throw [1]}catch([a]){{let a=3;gc()}gc();return a} }String(f())", "local inner and outer restoration"),
    # Phase 613: catch array patterns without defaults.
    Case("try { throw [1]; } catch ([e]) { e; }", "original catch array refusal"),
    Case("try{throw [1,2]}catch([a,b]){String(a+\"/\"+b)}", "two names"),
    Case("try{throw [1,2]}catch([,a,b]){String(a+\"/\"+b)}", "holes and undefined"),
    Case("var s=\"\";try{throw [1]}catch([]){s+=\"ok\"}String(s)", "empty pattern"),
    Case("try{throw [1,2,3]}catch([a,...r]){String(a+\"/\"+r.join(\"-\"))}", "rest binding"),
    Case("try{throw [[1,2],3]}catch([[a,b],c]){String(a+\"/\"+b+\"/\"+c)}", "nested pattern"),
    Case("try{throw \"abc\"}catch([a,,c]){String(a+c)}", "string iterator"),
    Case("var a=7,s=\"\";try{throw [3]}catch([a]){s+=a}String(s+\"/\"+a)", "outer shadowing restored"),
    Case("function f(){let a=9,s=\"\";try{throw [3,4]}catch([a,b]){let x=5;s+=a+b+x}let z=6;return s+\"/\"+a+\"/\"+z}String(f())", "local scopes restored"),
    Case("var a=7,s=\"\";try{throw [3]}catch([a]){a=4;s+=a}String(s+\"/\"+a)", "assignment to catch name"),
    Case("var s=\"\";try{s+=\"t\"}catch([a]){s+=\"c\"}finally{s+=\"f\"}String(s)", "catch without throw"),
    Case("var s=\"\";try{try{throw null}catch([a]){s+=\"body\"}}catch(e){s+=e.name}String(s)", "outer handler catches non iterable"),
    Case("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([b]){s+=a+b}}String(s)", "nested catch bindings"),
    Case("var s=\"\";try{throw [3]}catch([a]){s+=a}finally{s+=\"f\"}String(s)", "finally after binding"),
    Case("var s=\"\";function f(){try{throw [3]}catch([a]){return a}finally{s+=\"f\"}}String(f()+\"/\"+s)", "catch return with finally"),
    Case("function f(){let a={v:9};try{throw [{v:3}]}catch([b]){gc();return a.v+b.v}}String(f())", "binding references and gc"),
    Case("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:3,done:false}},return:function(){s+=\"c\";return {}}}};try{throw it}catch([a]){s+=a}String(s)", "iterator early close"),
    Case("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:3,done:false}},return:function(){s+=\"c\";return {}}}};try{throw it}catch([,a]){s+=a}String(s)", "iterator holes"),
    Case("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:3,done:false}},return:function(){s+=\"c\";throw \"E\"}}};try{try{throw it}catch([a]){s+=\"b\"}finally{s+=\"f\"}}catch(e){s+=e}String(s)", "iterator close throws"),
    Case("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:null,done:false}},return:function(){s+=\"c\";return {}}}};try{try{throw it}catch([[a]]){s+=\"b\"}}catch(e){s+=e.name}String(s)", "nested iterator binding failure"),
    Case("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";throw \"E\"},return:function(){s+=\"c\";return {}}}};try{try{throw it}catch([a]){s+=\"b\"}}catch(e){s+=e}String(s)", "iterator next throws"),
    Case("var s=\"\";for(var x of [1,2]){try{throw [x]}catch([a]){s+=a}}String(s)", "for of enclosing catch binding"),
    Case("var s=\"\",n=0;while(n++<3){try{throw [n]}catch([a]){s+=a}}String(s)", "repeated catches"),
    Case("var n=0,it={};it[Symbol.iterator]=function(){return {next:function(){gc();n++;return {value:{v:n},done:n>2}},return:function(){gc();return {}}}};try{throw it}catch([a,b]){gc();String(a.v+\"/\"+b.v)}", "gc during iteration and close"),
    Case("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:1,done:false}},return:function(){s+=\"r\";return 3}}};try{try{throw it}catch([]){s+=\"b\"}finally{s+=\"f\"}}catch(e){s+=e.name}String(s)", "empty pattern rejects nonobject close result"),
    Case("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:[3],done:false}},return:function(){s+=\"r\";return {}}}};try{throw it}catch([[a]]){s+=a}String(s)", "nested array closes outer iterator"),
    Case("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:null,done:false}},return:function(){s+=\"r\";throw \"C\"}}};try{try{throw it}catch([[a]]){s+=\"b\"}}catch(e){s+=e.name}String(s)", "abrupt binding preserves original error over close error"),
    Case("var s=\"\",i={};i[Symbol.iterator]=function(){return {next:function(){s+=\"n\";throw \"E\"},return:function(){s+=\"i\";return {}}}};var o={};o[Symbol.iterator]=function(){return {next:function(){s+=\"N\";return {value:i,done:false}},return:function(){s+=\"o\";return {}}}};try{try{throw o}catch([[x]]){s+=\"b\"}}catch(e){s+=e}String(s)", "inner next failure closes only outer cursor"),
    # Phase 601: a finalizer jump replaces a pending return.
    Case("function f(){while(true){try{return 1}finally{break}}return 2}f()", "original inlined-finalizer refusal"),
    Case("var s=\"\";function value(){s+=\"v\";return 1}function f(){while(true){try{return value()}finally{s+=\"f\";break}}return 2}String(f()+\"/\"+s)", "return value is evaluated before break"),
    Case("function f(){var n=0,s=\"\";while(n++<3){try{s+=\"t\";return n}finally{s+=\"f\";continue}}return n+\"/\"+s}String(f())", "continue replaces pending return"),
    Case("function f(){var n=0,s=\"\";while(n++<4){try{return n}finally{s+=n;if(n<3)continue;break}}return s+\"/\"+n}String(f())", "conditional break and continue"),
    Case("function f(n){while(true){try{return 7}finally{if(n)break}}return 9}String(f(0)+\"/\"+f(1))", "only some paths replace return"),
    Case("function f(){var n=0;while(n++<2){try{if(n==1)return 2;return 3}finally{if(n==1)continue;break}}return n}String(f())", "multiple return sites have separate fixups"),
    Case("function f(){let a=1;while(true){let x=2;try{return 9}finally{let y=3;break}}let z=4;return a+z}String(f())", "lexicals before and after loop"),
    Case("function f(){let a=4;while(true){{let x=3;try{return 9}finally{{let y=2;break}}}}let z=5;return a+z}String(f())", "nested block locals"),
    Case("function f(){let n=0;while(n<3){let x=8;n++;try{return n}finally{let z=2;continue}}let y=4;return n+y}String(f())", "continue cleans hidden return and locals"),
    Case("function f(){var s=\"\";try{while(true){try{return 7}finally{s+=\"i\";break}}s+=\"a\"}finally{s+=\"o\"}return s}String(f())", "outer finalizer remains active"),
    Case("function f(){var s=\"\";try{while(true){try{return 7}finally{break}}throw \"e\"}catch(e){s+=e}return s}String(f())", "outer catch remains active"),
    Case("function f(){var n=0,s=\"\";while(n++<3){try{try{return 5}finally{s+=\"i\"}}finally{s+=\"o\";continue}}return s}String(f())", "inner finalizer then continue"),
    Case("function f(){var n=0,s=\"\";while(n++<2){try{return 7}finally{while(true){s+=\"i\";break}s+=\"a\";continue}}return s}String(f())", "while inside inlined finalizer"),
    Case("function f(){var n=0,s=\"\";while(n++<2){try{return 7}finally{try{while(true){s+=\"i\";break}}finally{s+=\"o\"}continue}}return s}String(f())", "nested handler inside finalizer"),
    Case("var s=\"\",a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";return {}}}};function f(){for(var x of a){while(true){try{return 4}finally{s+=\"f\";break}}s+=\"a\";break}return s}String(f())", "enclosing iterator remains open"),
    Case("var s=\"\",a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";return {}}}};function f(){while(true){try{for(var x of a){return 4}}finally{s+=\"f\";break}}return s}String(f())", "inner iterator closes before finalizer"),
    Case("function f(){var s=\"\";while(true){try{return missing_name}finally{s+=\"f\";break}}return s}String(f())", "return expression throws before finalizer"),
    Case("function f(){let a={v:4};while(true){try{return {v:9}}finally{let b={v:2};gc();break}}gc();return a.v}String(f())", "finally local gc and outer root"),
    Case("function f(){while(true){try{return {v:9}}finally{gc();if(false)break}}}String(f().v)", "finally falls through preserves return root"),
    Case("function f(){var s=\"\";try{while(true){try{return 7}finally{throw \"x\";break}}}catch(e){s+=e}return s}String(f())", "finalizer throw overrides pending return"),
    Case("function f(){try{return {v:9}}finally{while(true){let x=4;break}gc()}}String(f().v)", "local while break preserves pending return"),
    Case("function f(){try{return {v:9}}finally{let n=0;while(n++<3){let x=4;continue}gc()}}String(f().v)", "local while continue preserves pending return"),
    Case("var s=\"\",a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";throw \"E\"}}};function f(){try{while(true){try{for(var x of a){return 4}}finally{s+=\"f\";break}}}catch(e){s+=e}return s}String(f())", "finalizer break overrides an inner iterator close failure"),
    # Phase 592: while jumps from finalizers without crossing live handlers.
    Case("function f(){let a=1;while(true){let x=2;break}let y=3;return a+y}f()", "ordinary while break cleans lexical locals"),
    Case("function f(){let a=1;while(true){{let x=2;let z=9;break}}let y=3;return a+y}f()", "ordinary while break cleans nested locals"),
    Case("function f(){let n=0;while(n<3){let x=8;n++;continue}let y=4;return n+y}f()", "ordinary while continue cleans lexical locals"),
    Case("function f(){let a=1;while(true){let x=2;try{throw 9}finally{break}}let y=3;return a+y}f()", "finalizer break cleans locals before later declaration"),
    Case("while(true){try{}finally{break}}", "original finalizer break"),
    Case("while(true){try{throw 2}finally{break}}", "script break overrides throw without expression completion"),
    Case("var n=0;while(n++<2){try{throw n}finally{continue}}", "script continue overrides throws without expression completion"),
    Case("function f(){var s=\"\";while(true){try{s+=\"t\"}finally{s+=\"f\";break}}return s}f()", "normal completion overridden by break"),
    Case("function f(){var s=\"\";while(true){try{throw \"T\"}finally{s+=\"f\";break}}return s}f()", "throw overridden by break"),
    Case("function f(){var s=\"\";try{while(true){try{throw \"T\"}finally{s+=\"f\";break}}s+=\"a\"}catch(e){s+=\"c\"}finally{s+=\"o\"}return s}f()", "outer handler preserved"),
    Case("function f(){var s=\"\";try{while(true){try{throw \"T\"}finally{s+=\"f\";break}}throw 7}catch(e){s+=e}return s}f()", "outer catch still catches after break"),
    Case("function f(){var s=\"\",n=0;while(n<3){n++;try{throw n}finally{s+=n;continue}}return s+\"/\"+n}f()", "continue replaces pending throws each iteration"),
    Case("function f(){var s=\"\",n=0;try{while(n<3){n++;try{throw n}finally{let x=n;s+=x;continue}}}finally{s+=\"o\"}return s}f()", "continue preserves outer finalizer"),
    Case("function f(){let a=4;while(true){try{throw 1}finally{let x=2;break}}return a}f()", "break discards finalizer and pending locals"),
    Case("function f(){let a={v:4};while(true){try{throw 1}finally{let x={v:2};gc();break}}gc();return a.v}f()", "object remains rooted after break"),
    Case("function f(){var s=\"\";try{try{throw 7}finally{while(true){try{throw 8}finally{s+=\"i\";break}}s+=\"o\"}}catch(e){s+=e}return s}f()", "inner loop break preserves outer pending throw"),
    Case("var s=\"\",a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"r\";return {}}}};function f(){for(var x of a){while(true){try{throw 3}finally{s+=\"f\";break}}s+=\"a\";break}return s}f()", "while break does not close enclosing iterator"),
    Case("function f(){var s=\"\";while(true){try{throw 1}finally{while(true){try{throw 2}finally{s+=\"i\";break}}s+=\"o\";break}}return \"3/\"+s}f()", "nested finalizer breaks"),
    Case("function f(){let a=4;while(true){break}return a}f()", "ordinary while break preserves function local"),
    Case("function f(){var s=\"\",n=0;while(n<4){n++;try{if(n==2)throw 7}finally{let x=n;if(n<3){s+=x;continue}s+=\"z\";break}}return s+\"/\"+n}f()", "conditional break and continue with lexical local"),
    Case("function f(){var s=\"\";let x=3;try{while(true){let x=4;try{throw 1}finally{let x=5;s+=x;break}}s+=x}finally{s+=\"o\"}return x+\"/\"+s}f()", "shadowing and outer handler scope"),
    Case("function f(){var s=\"\",n=0;while(n++<2){try{throw n}finally{try{while(true){s+=\"i\";break}}finally{s+=\"g\"}continue}}return s}f()", "inner loop keeps enclosing try handler"),
    Case("function f(){var s=\"\";try{while(true){try{throw 1}finally{break}}throw \"outer\"}catch(e){s+=e}return s}f()", "enclosing catch remains active"),
    Case("function f(){var s=\"\",n=0;while(n++<2){try{throw n}finally{let x={v:n};gc();s+=x.v;continue}}return s}f()", "GC during finalizer with continue"),
    Case("function f(){let n=0;while(n<3){n++;try{}finally{if(n<3)continue;break}}return n}f()", "conditional finalizer jump on normal paths"),

    # Phase 582: return from finally replaces its pending completion.
    Case("function f(){try{}finally{return 2}}f()", "original finalizer return after normal completion"),
    Case("function f(){try{throw 1}finally{return 2}}f()", "finalizer return replaces throw"),
    Case("function f(){try{return 1}finally{return 2}}f()", "finalizer return replaces return"),
    Case("var s=\"\";function f(){try{try{return 1}finally{return 2}}finally{s+=\"o\"}}String(f()+\"/\"+s)", "outer finalizer after replaced return"),
    Case("var s=\"\";function f(){try{try{throw 1}finally{return 2}}finally{s+=\"o\"}}String(f()+\"/\"+s)", "outer finalizer after replaced throw"),
    Case("var s=\"\";function f(){try{try{return 1}finally{try{return 2}finally{return 3}}}finally{s+=\"o\"}}String(f()+\"/\"+s)", "inner finalizer return replaces earlier returns"),
    Case("var s=\"\";function f(){try{throw 1}catch(e){return e}finally{return 2}}f()", "finalizer return replaces catch return"),
    Case("function f(){try{return 1}finally{try{return 2}finally{throw 3}}}try{f()}catch(e){String(e)}", "inner finalizer throw replaces return"),
    Case("function f(){try{throw 1}finally{try{return 2}catch(e){return 4}}}f()", "nested catch cannot intercept a nonthrowing return"),
    Case("function f(){try{throw 1}finally{try{return missing_name}catch(e){return e.name}}}f()", "nested catch intercepts return expression throw"),
    Case("var s=\"\";function f(){try{throw 1}finally{let x=4;try{throw 2}catch(e){return x+e}}}String(f()+\"/\"+s)", "catch local and finalizer lexical local"),
    Case("var s=\"\";function f(){try{throw 1}finally{try{return {v:2}}finally{gc()}}}String(f().v)", "replacement object rooted across nested finalizer GC"),
    Case("var s=\"\";function f(){try{throw 1}finally{let [a,b]=[2,3];return a+b}}f()", "finalizer destructuring before return"),
    Case("function f(){try{throw 1}finally{return {v:2}}}var o={};Object.defineProperty(o,\"x\",{get:f});String(o.x.v)", "reentrant getter returns replacement object"),
    Case("function f(){try{throw 1}finally{try{throw 2}finally{return 3}}}f()", "nested finalizer return replaces throw"),
    Case("var s=\"\";function f(){try{try{s+=\"t\"}finally{s+=\"f\";return 2}}finally{s+=\"o\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "normal try then finalizer return then outer finalizer"),
    Case("var s=\"\";function f(){try{try{s+=\"t\"}finally{s+=\"f\";return 2}}finally{s+=\"o\";throw \"O\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "outer throw replaces finalizer return"),
    Case("var s=\"\";function f(){try{try{s+=\"t\"}finally{s+=\"f\";return 2}}finally{s+=\"o\";return 3}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "outer finalizer return replaces inner return"),
    Case("var s=\"\";function f(){try{try{s+=\"t\";return 1}finally{s+=\"f\";return 2}}finally{s+=\"o\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "original return replaced by finalizer return"),
    Case("var s=\"\";function f(){try{try{s+=\"t\";throw \"T\"}finally{s+=\"f\";return 2}}finally{s+=\"o\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "pending throw replaced by finalizer return"),
    Case("var s=\"\";function f(){try{try{s+=\"t\";throw \"T\"}finally{s+=\"f\";return 2}}finally{s+=\"o\";throw \"O\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "outer throw replaces finalizer return after pending throw"),
    Case("var s=\"\";function f(){try{try{s+=\"t\";throw \"T\"}finally{s+=\"f\";return 2}}finally{s+=\"o\";return 3}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "outer return wins after pending throw"),
    Case("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return {}}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return 2}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "iterator close after finalizer return"),
    Case("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return {}}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return missing_name}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "expression throw wins over pending return and closes iterator"),
    Case("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return {}}}};function f(){try{for(var x of a){try{throw \"T\"}finally{s+=\"f\";throw \"F\"}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "finalizer throw wins over pending throw and closes iterator"),
    Case("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';throw \"C\"}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return 2}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "failing iterator close replaces finalizer return"),
    Case("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';throw \"C\"}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return missing_name}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "expression throw wins over failing close"),
    Case("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return 3}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return 2}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "invalid close replaces finalizer return"),
    Case("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return 3}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return missing_name}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "expression throw wins over invalid close"),
    Case("var s=\"\";function f(){let a=1;try{let a=2;try{return 3}finally{let b=4;return a+b}}finally{s+=a}}String(f()+\"/\"+s)", "scope, nested catch, iterator or GC witness 0"),
    Case("var s=\"\";function f(){let a=1;try{let a=2;try{throw 3}finally{let b=4;return a+b}}finally{s+=a}}String(f()+\"/\"+s)", "scope, nested catch, iterator or GC witness 1"),
    Case("var s=\"\";function f(){try{try{return 1}finally{try{return missing_name}catch(e){s+=e.name;return 2}}}finally{s+=\"o\"}}String(f()+\"/\"+s)", "scope, nested catch, iterator or GC witness 2"),
    Case("var s=\"\";function f(){try{try{throw 1}finally{try{return 2}finally{s+=\"i\"}}}catch(e){s+=\"c\"}finally{s+=\"o\"}}String(f()+\"/\"+s)", "scope, nested catch, iterator or GC witness 3"),
    Case("var s=\"\";var a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"a\";return {}}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+=\"b\";return {}}}};function f(){try{for(var x of a){try{for(var y of b){try{throw y}finally{s+=\"i\";return {v:y}}}}finally{s+=\"m\"}}}finally{s+=\"o\"}}String(f().v+\"/\"+s)", "scope, nested catch, iterator or GC witness 4"),
    Case("var s=\"\";var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";throw \"C\"}}};function f(){try{for(var x of a){try{throw \"T\"}finally{return 2}}}catch(e){s+=e;return 7}finally{s+=\"o\"}}String(f()+\"/\"+s)", "scope, nested catch, iterator or GC witness 5"),
    Case("var s=\"\";var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";throw \"C\"}}};function f(){try{for(var x of a){try{throw \"T\"}finally{throw \"F\"}}}catch(e){s+=e;return 7}finally{s+=\"o\"}}String(f()+\"/\"+s)", "scope, nested catch, iterator or GC witness 6"),
    Case("var s=\"\";var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";gc();return {}}}};function f(){try{for(var x of a){try{throw {v:3}}finally{return {v:5}}}}finally{gc();s+=\"o\"}}String(f().v+\"/\"+s)", "scope, nested catch, iterator or GC witness 7"),
    Case("var s=\"\";function f(){try{return 1}finally{try{throw 2}catch(e){s+=e;return 3}finally{s+=\"i\"}}}String(f()+\"/\"+s)", "scope, nested catch, iterator or GC witness 8"),
    Case("var s=\"\";function f(){try{return 1}finally{try{return 2}catch(e){s+=\"c\"}finally{s+=\"i\"}}}String(f()+\"/\"+s)", "scope, nested catch, iterator or GC witness 9"),

    # Phase 568: interleaved finalizers and cursor closes run in lexical order.
    Case("var s='';var a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';return {}}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';return {}}}};function f(){try{for(var x of a){try{for(var y of b){try{return {v:y}}finally{s+=\"i\"}}}finally{s+=\"m\"}}}catch(e){s+='c'+e;return {v:9}}finally{s+='o'}}String(f().v+'/'+s)", "nested close and finalizer failure combination 0"),
    Case("var s='';var a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';return {}}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';return {}}}};function f(){try{for(var x of a){try{for(var y of b){try{return {v:y}}finally{s+=\"i\"}}}finally{s+=\"m\";throw \"M\"}}}catch(e){s+='c'+e;return {v:9}}finally{s+='o'}}String(f().v+'/'+s)", "nested close and finalizer failure combination 1"),
    Case("var s='';var a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';return {}}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';throw \"B\"}}};function f(){try{for(var x of a){try{for(var y of b){try{return {v:y}}finally{s+=\"i\"}}}finally{s+=\"m\"}}}catch(e){s+='c'+e;return {v:9}}finally{s+='o'}}String(f().v+'/'+s)", "nested close and finalizer failure combination 4"),
    Case("var s='';var a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';throw \"A\"}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';return {}}}};function f(){try{for(var x of a){try{for(var y of b){try{return {v:y}}finally{s+=\"i\"}}}finally{s+=\"m\"}}}catch(e){s+='c'+e;return {v:9}}finally{s+='o'}}String(f().v+'/'+s)", "nested close and finalizer failure combination 8"),
    Case("var s='';var a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';throw \"A\"}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';throw \"B\"}}};function f(){try{for(var x of a){try{for(var y of b){try{return {v:y}}finally{s+=\"i\"}}}finally{s+=\"m\"}}}catch(e){s+='c'+e;return {v:9}}finally{s+='o'}}String(f().v+'/'+s)", "nested close and finalizer failure combination 12"),
    Case("var s='';var a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';throw \"A\"}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';throw \"B\"}}};function f(){try{for(var x of a){try{for(var y of b){try{return {v:y}}finally{s+=\"i\";throw \"I\"}}}finally{s+=\"m\";throw \"M\"}}}catch(e){s+='c'+e;return {v:9}}finally{s+='o'}}String(f().v+'/'+s)", "nested close and finalizer failure combination 15"),
    Case("function f(){try{for(var x of [1]){try{throw x}catch(e){return e}finally{}}}finally{}}f()", "original catch return through loop between finalizers"),
    Case("function f(){try{for(var x of [1]){try{return x}finally{}}}catch(e){}}f()", "original return through loop between catch and finalizer"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\"}}}finally{s+=\"o\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 0"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\"}}}finally{s+=\"o\";throw \"O\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 1"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\"}}}finally{s+=\"o\";gc()}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 2"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\";throw \"I\"}}}finally{s+=\"o\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 3"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\";throw \"I\"}}}finally{s+=\"o\";throw \"O\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 4"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\";gc()}}}finally{s+=\"o\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 6"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';throw \"R\"}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\"}}}finally{s+=\"o\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 9"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';throw \"R\"}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\"}}}finally{s+=\"o\";throw \"O\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 10"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';throw \"R\"}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\";throw \"I\"}}}finally{s+=\"o\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 12"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return 3}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\"}}}finally{s+=\"o\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 18"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return 3}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\";throw \"I\"}}}finally{s+=\"o\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 21"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return 3}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\";gc()}}}finally{s+=\"o\";gc()}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 26"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';gc();return {}}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\"}}}finally{s+=\"o\"}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 27"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';gc();return {}}}};function f(){try{for(var x of a){try{throw x}catch(e){return {v:e}}finally{s+=\"i\";gc()}}}finally{s+=\"o\";gc()}}try{var z=f();s+='/'+z.v}catch(e){s+='/E'+String(e)}String(s)", "interleaved handler and cursor: witness 35"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){let q=7;try{for(var x of a){let z=4;try{return x+z}finally{s+=\"i\"}}}catch(e){s+='c'+q+e;return 9}finally{s+='o'+q}}String(f()+'/'+s)", "interleaved handler and cursor: witness 36"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){let q=7;try{for(var x of a){let z=4;try{return x+z}finally{s+=\"i\";throw \"I\"}}}catch(e){s+='c'+q+e;return 9}finally{s+='o'+q}}String(f()+'/'+s)", "interleaved handler and cursor: witness 37"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';throw \"R\"}}};function f(){let q=7;try{for(var x of a){let z=4;try{return x+z}finally{s+=\"i\"}}}catch(e){s+='c'+q+e;return 9}finally{s+='o'+q}}String(f()+'/'+s)", "interleaved handler and cursor: witness 38"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';throw \"R\"}}};function f(){let q=7;try{for(var x of a){let z=4;try{return x+z}finally{s+=\"i\";throw \"I\"}}}catch(e){s+='c'+q+e;return 9}finally{s+='o'+q}}String(f()+'/'+s)", "interleaved handler and cursor: witness 39"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return 3}}};function f(){let q=7;try{for(var x of a){let z=4;try{return x+z}finally{s+=\"i\"}}}catch(e){s+='c'+q+e;return 9}finally{s+='o'+q}}String(f()+'/'+s)", "interleaved handler and cursor: witness 40"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return 3}}};function f(){let q=7;try{for(var x of a){let z=4;try{return x+z}finally{s+=\"i\";throw \"I\"}}}catch(e){s+='c'+q+e;return 9}finally{s+='o'+q}}String(f()+'/'+s)", "interleaved handler and cursor: witness 41"),
    Case("var s='';var a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';return {}}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';return {}}}};function f(){try{for(var x of a){try{for(var y of b){try{return y}finally{s+='i'}}}finally{s+='m'}}}finally{s+='o'}}String(f()+'/'+s)", "interleaved handler and cursor: witness 44"),
    Case("var s='';function f(){try{for(var x of [1]){let y=3;try{return y}finally{s+=y}}}finally{let y=8;s+=y}}String(f()+'/'+s)", "interleaved handler and cursor: witness 45"),
    Case("var s='';function f(){try{for(var x of [1]){try{return x}finally{s+='i'}}}finally{let [a,b]=[2,3];s+=a+b}}String(f()+'/'+s)", "interleaved handler and cursor: witness 46"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){try{for(var x of a){try{return x}finally{s+='i'}}}catch(e){s+='c'}finally{s+='o'}}String(f()+'/'+s)", "outer catch is removed only after close"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';throw 'R'}}};function f(){try{for(var x of a){try{return x}catch(e){s+='bad'}finally{s+='i'}}}catch(e){s+='c'+e;return 8}finally{s+='o'}}String(f()+'/'+s)", "close throw bypasses exited inner catch"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';throw 'R'}}};function f(){try{for(var x of a){try{return missing_name}finally{s+='i'}}}catch(e){s+='c'+e.name;return 8}finally{s+='o'}}String(f()+'/'+s)", "expression error precedes finalizer and close"),
    Case("var s='';function f(){try{while(true){try{return 3}finally{s+='i'}}}finally{s+='o'}}String(f()+'/'+s)", "while between finalizers"),
    Case("var s='';function f(){try{switch(1){case 1:try{return 3}finally{s+='i'}}}finally{s+='o'}}String(f()+'/'+s)", "switch between finalizers"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';gc();return {}}}};function f(){try{for(var x of a){try{return {v:x}}finally{s+='i';gc()}}}finally{s+='o';gc()}}var o={};Object.defineProperty(o,'x',{get:f});String(o.x.v+'/'+s)", "rooting and reentrant getter"),

    # Phase 558: finalizers nested inside loops run before iterator close.
    Case("function f(){for(var x of [1]){try{throw x}catch(e){return e}finally{}}}f()", "original catch return through finalizer and for-of"),
    Case("function f(){for(var x of [1]){try{return x}finally{}}}f()", "original try return through finalizer and for-of"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{throw x}catch(e){s+='c';return e}finally{s+='f'}}}String(f()+'/'+s)", "catch then finalizer then close"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{return x}finally{s+='f'}}}String(f()+'/'+s)", "try return finalizer then close"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{try{throw x}catch(e){return e}finally{s+='i'}}finally{s+='o'}}}String(f()+'/'+s)", "nested finalizers before iterator close"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{throw x}catch(e){return {v:e}}finally{gc();s+='f'}}}String(f().v+'/'+s)", "returned object survives finalizer collection"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{throw x}catch(e){return missing_name}finally{s+='f'}}}try{f()}catch(e){s+=e.name}String(s)", "throw in return expression still closes"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';throw 'close'}}};function f(){for(var x of a){try{throw x}catch(e){return e}finally{s+='f'}}}try{f()}catch(e){s+=e}String(s)", "close throw replaces return"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';throw 'close'}}};function f(){for(var x of a){try{throw x}catch(e){return e}finally{s+='f';throw 'fin'}}}try{f()}catch(e){s+=e}String(s)", "finalizer throw wins over close throw"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};var b={};b[Symbol.iterator]=function(){return {next:function(){return {value:7,done:false}},return:function(){s+='b';return {}}}};function f(){for(var x of a){for(var y of b){try{throw y}catch(e){return e}finally{s+='f'}}}}String(f()+'/'+s)", "nested cursors close inside out"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{throw x}catch(e){try{return e}finally{s+='i'}}finally{s+='o'}}}String(f()+'/'+s)", "inner and outer finalizers precede close"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{throw x}catch(e){return e}finally{s+='f'}}}var o={};Object.defineProperty(o,'x',{get:f});String(o.x+'/'+s)", "reentrant getter return and close"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){let k=2;try{throw x}catch(e){let v=e+k;return v}finally{s+=k}}}String(f()+'/'+s)", "locals visible in finalizer"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{throw x}catch(e){return e}finally{let [u,v]=[3,4];s+=u+v}}}String(f()+'/'+s)", "finalizer destructuring cursor before loop close"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:5,done:false}},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{throw x}catch(e){return e}finally{try{throw 3}catch(q){s+=q}}}}String(f()+'/'+s)", "handled finalizer throw"),
    Case("var s='';function f(){while(true){try{throw 1}catch(e){return e}finally{s+='f'}}}String(f()+'/'+s)", "while encloses finalizer"),
    Case("var s='';function f(){switch(1){case 1:try{throw 1}catch(e){return e}finally{s+='f'}}}String(f()+'/'+s)", "switch encloses finalizer"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';return {}}}};var b={};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';throw 'B'}}};function f(){for(var x of a){for(var y of b){try{throw y}catch(e){return e}finally{s+='f'}}}}try{f()}catch(e){s+=e}String(s)", "nested close failure keeps first throw"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='r';gc();return {}}}};function f(){for(var x of a){try{throw {v:x}}catch(e){return e}finally{s+='f';gc()}}}String(f().v+'/'+s)", "GC during finalizer and close keeps result"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='r';return 3}}};function f(){for(var x of a){try{throw x}catch(e){return e}finally{s+='f'}}}try{f()}catch(e){s+=e.name}String(s)", "invalid close result replaces return"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){s+='n';throw 4},return:function(){s+='r';return {}}}};function f(){for(var x of a){try{throw x}catch(e){return e}finally{s+='f'}}}try{f()}catch(e){s+=e}String(s)", "failing iterator step does not close"),
    Case("var s='';function f(){for(var x of [2]){try{return missing_name}catch(e){s+=e.name;return 7}finally{s+='f'}}}String(f()+'/'+s)", "catch handles return expression throw"),

    # Phase 540: a catch return runs its surrounding finalizers.
    Case("function f(){try{throw 1}catch(e){return e}finally{}}f()", "original catch return through finalizer"),
    Case("var s='';function f(){try{throw 3}catch(e){s+='c';return e}finally{s+='f'}}String(f()+'/'+s)", "catch and finalizer order"),
    Case("var s='';function f(){try{throw 2}catch(e){try{return e}finally{s+='i'}}finally{s+='o'}}String(f()+'/'+s)", "return through nested finalizers from catch"),
    Case("var s='';function f(){try{throw 2}catch(e){try{return e}catch(x){s+='c'}finally{s+='i'}}finally{s+='o'}}String(f()+'/'+s)", "nested catch handler is skipped"),
    Case("var s='';function f(){try{throw 2}catch(e){return missing_name}finally{s+='f'}}try{f()}catch(e){s+=e.name}String(s)", "throw in return expression runs finalizer"),
    Case("var s='';function f(){try{throw 2}catch(e){return e}finally{s+='f';throw 7}}try{f()}catch(e){s+=e}String(s)", "finalizer throw replaces return"),
    Case("var e=8,s='';function f(){try{throw 2}catch(e){return e}finally{s+=e}}String(f()+'/'+s)", "catch binding is out of scope in outer finalizer"),
    Case("var s='';function f(){try{throw 2}catch(e){try{throw 4}catch(e){return e}finally{s+=e}}finally{s+='o'}}String(f()+'/'+s)", "nested catch shadows and restores binding"),
    Case("var s='';function f(){try{try{throw 2}catch(e){return e}finally{s+='i';throw 7}}catch(e){s+=e;return e+1}finally{s+='o'}}String(f()+'/'+s)", "outer catch receives inner finalizer throw"),
    Case("function f(){try{throw {x:3}}catch(e){return e}finally{gc()}}String(f().x)", "caught return object stays rooted"),
    Case("var s='';function f(){try{throw 2}catch(e){try{return e}catch(x){s+='c'}finally{e=9;s+=e}}finally{s+='o'}}String(f()+'/'+s)", "inner finalizer sees enclosing catch binding"),
    Case("function f(){try{throw 2}catch{return;}finally{gc()}}String(f())", "optional catch binding and undefined return"),
    Case("var s='';function f(){try{throw 2}catch(e){return e}finally{s+='f'}}var o={};Object.defineProperty(o,'x',{get:f});String(o.x+'/'+s)", "return from reentrant getter"),
    Case("var s='';function f(){try{throw 1}catch(e){try{return e}finally{try{throw 3}catch(e){s+=e}}}finally{s+='o'}}String(f()+'/'+s)", "finalizer handles its own throw"),
    Case("var s='';function f(){try{try{throw 2}catch(e){return missing_name}finally{s+='i'}}catch(e){s+=e.name;return 7}finally{s+='o'}}String(f()+'/'+s)", "outer catch handles return expression throw"),
    Case("var s='';function f(){try{throw 1}catch(e){try{try{throw 3}catch(x){return x}finally{s+='a'}}finally{s+='b'}}finally{s+='c'}}String(f()+'/'+s)", "three finalizers run inside out"),
    Case("var s='';function f(){try{throw 1}catch(e){let x={v:e};return x}finally{gc()}}var a=f();String(a.v+'/'+s)", "catch local compacted while pending result is rooted"),
    Case("var s='';function f(){try{throw 5}catch(e){if(e==5)return e;return 7}finally{s+='f'}}String(f()+'/'+s)", "compiler state restored for branch returns"),
    Case("var s='';function f(){try{throw 1}catch(e){try{return missing_name}catch(x){s+=x.name}finally{s+='i'}}finally{s+='o'}return 9}String(f()+'/'+s)", "inner catch handles return expression throw"),

    # Phase 524: returns unwind catch and finally handlers in order.
    Case("function f(){try{try{return 1}catch(e){}finally{}}finally{}}f()", "original return across nested catch and finally"),
    Case("function f(){try{return 1}catch(e){}} f()", "return from catch-protected block"),
    Case("var s='';function f(){try{try{return 4}catch(e){s+='c'}finally{s+='i'}}finally{s+='o'}}String(f()+'/'+s)", "return skips catch and runs both finalizers"),
    Case("var s='';function f(){try{try{return missing_name}catch(e){s+=e.name}finally{s+='i'}}finally{s+='o'}return 9}String(f()+'/'+s)", "return expression throws into active catch"),
    Case("var s='';function f(){try{try{try{return 1}finally{s+='i';throw 7}}catch(e){s+=e}finally{s+='o'}}finally{s+='p'}return 9}String(f()+'/'+s)", "outer catch handles inner finalizer throw"),
    Case("var s='';function f(){try{try{return 1}catch(e){s+='c'}finally{s+='i';throw 7}}catch(e){s+=e}finally{s+='o'}return 9}String(f()+'/'+s)", "same try catch does not catch its finalizer"),
    Case("var s='';function f(){try{try{return 1}catch(e){s+='c'}finally{s+='i';throw 7}}finally{s+='o'}}try{f()}catch(e){s+=e}String(s)", "outer finalizer runs before throw escapes"),
    Case("function f(){try{let a=1;try{let b=2;return {v:a+b}}catch(e){}finally{gc()}}finally{gc()}}String(f().v)", "pending value rooted across handlers and GC"),
    Case("var s='';function f(){let x=1;try{let x=2;try{let x=3;return x}catch(e){}finally{s+=x}}catch(e){}finally{s+=x}}String(f()+'/'+s)", "shadowed lexical locals are trimmed at each boundary"),
    Case("var n=0;function f(v){try{if(v)return n++;return 5}catch(e){n=8}finally{n++}}String(f(true)+'/'+f(false)+'/'+n)", "conditional returns evaluate before finalizer"),
    Case("var s='';function f(){try{try{return 1}finally{s+='i'}}catch(e){s+='c'}finally{s+='o'}}String(f()+'/'+s)", "outer catch stays active for inner finalizer"),
    Case("function f(){try{return;}catch{}finally{gc()}}String(f())", "optional catch binding and undefined return"),

    Case("var s='';function f(){try{return 3}catch(e){s+='c'}}try{s+=f();throw 7}catch(e){s+=e}String(s)", "no stale catch handler after return"),
    Case("var s='';function f(){try{try{return 1}catch(e){s+='c'}finally{s+='i'}}finally{s+='o'}}var o={};Object.defineProperty(o,'x',{get:f});String(o.x+'/'+s)", "return via reentrant getter"),
    Case("var s='';function f(){try{try{return 1}finally{throw 7}}catch(e){s+=e}return 9}String(f()+'/'+s)", "catch around finalizer can handle its throw"),
    Case("var s='';function f(){try{try{return 1}catch(e){s+='a'}finally{s+='i'}}catch(e){s+='b'}finally{s+='o'}}String(f()+'/'+s)", "multiple catch and finalizer handlers"),

    # Phase 504: a return runs nested finalizers from inside out.
    Case("function f(){try{try{return 1}finally{}}finally{}}f()", "the original nested-finally return refusal"),
    Case("var s='';function f(){try{try{return 4}finally{s+='i'}}finally{s+='o'}}String(f()+'/'+s)", "inner finalizer precedes outer"),
    Case("var s='';function f(){try{try{try{return 7}finally{s+='a'}}finally{s+='b'}}finally{s+='c'}}String(f()+'/'+s)", "three finalizers run inside out"),
    Case("var s='';function f(){try{let a=3;try{let b=4;return a+b}finally{s+=a}}finally{s+='o'}}String(f()+'/'+s)", "each finalizer sees its lexical scope"),
    Case("var s='';function f(){let x=1;try{let x=2;try{let x=3;return x}finally{s+=x}}finally{s+=x}}String(f()+'/'+s)", "shadowed locals unwind between finalizers"),
    Case("var s='';function f(){try{try{return 1}finally{s+='i';throw 7}}finally{s+='o'}}try{f()}catch(e){s+=e}String(s)", "outer finalizer runs after inner throw"),
    Case("var s='';function f(){try{try{return 1}finally{s+='i'}}finally{s+='o';throw 8}}try{f()}catch(e){s+=e}String(s)", "outer finalizer throw replaces return"),
    Case("var s='';function f(){try{try{return missing_name}finally{s+='i'}}finally{s+='o'}}try{f()}catch(e){s+=e.name}String(s)", "throw in return expression runs both finalizers"),
    Case("function f(){try{try{return {x:2}}finally{gc()}}finally{gc()}}String(f().x)", "return value survives GC in each finalizer"),
    Case("function f(){var x={v:1};try{try{return x}finally{x.v=2}}finally{x.v+=3}}String(f().v)", "both finalizers can mutate returned object"),
    Case("function f(v){try{try{if(v)return 1;return 2}finally{v=3}}finally{v=4}}String(f(true)+'/'+f(false))", "branch returns survive both finalizers"),
    Case("function f(){try{try{return 1}finally{try{throw 2}catch(e){}}}finally{}}String(f())", "inner finalizer can catch its own throw"),

    # Phase 496: the tree-walker and VM both reject a nullish read before
    # coercing an object key. The key expression itself still executes.
    Case("var s='';var k={toString:function(){s+='c';return 'x'}};try{null[k]}catch(e){s+=e.name}String(s)", "nullish object key is not coerced"),
    Case("var k={toString:function(){throw 'converted'}};try{undefined[k]}catch(e){e.name}", "nullish base wins over throwing key conversion"),
    Case("var s='';var k={toString:function(){s+='c';return 'x'}};function key(){s+='k';return k}try{null[key()](s+='a')}catch(e){s+=e.name}String(s)", "key expression runs before error, call arguments do not"),
    # Phase 474: a nullish property read throws rather than producing undefined.
    Case("try { null.foo; } catch (e) { e.name; }", "null dot read throws"),
    Case("try { undefined.foo; } catch (e) { e.name; }", "undefined dot read throws"),
    Case("try { null['foo']; } catch (e) { e.name; }", "null index read throws"),
    Case("try { undefined['foo']; } catch (e) { e.message; }", "undefined index read reports the property"),
    Case("try { typeof null.foo; } catch (e) { e.name; }", "typeof does not suppress a property error"),
    Case("var s=''; try { null[(s += 'k')]; } catch(e) { s += e.name; } String(s)", "computed key expression runs before the error"),
    Case("function f(){return null.foo;} try{f()}catch(e){e.name}", "a TypeError unwinds a call"),

    # Phase 479: a simple return carries its value through a finalizer.
    Case("function f(){try{return 1}finally{}}f()", "the original return-through-finally refusal"),
    Case("var s='';function f(){try{return 1}finally{s+='f'}}String(f()+'/'+s)", "finalizer runs before return"),
    Case("function f(){var x=3;try{return x}finally{x=7}}String(f())", "return expression is evaluated first"),
    Case("function f(){try{{let a=2;let b=3;return a+b}}finally{let z=7;z}}String(f())", "return removes inner locals"),
    Case("function f(){let x=9;try{let x=3;return x}finally{x+=1}}String(f())", "finalizer sees outer scope"),
    Case("function f(){try{return {x:7}}finally{gc()}}String(f().x)", "return object stays rooted across GC"),
    Case("function f(){try{return 1}finally{throw 3}}try{f()}catch(e){e}", "finalizer throw overrides return"),
    Case("function f(){try{return missing_name}finally{throw 8}}try{f()}catch(e){e}", "finalizer throw overrides failed return expression"),
    Case("var s='';function f(){try{return missing_name}finally{s+='f'}}try{f()}catch(e){s+=e.name}String(s)", "failed return expression still runs finalizer"),
    Case("function f(x){try{if(x)return 3;return 5}finally{x=2}}String(f(true)+'/'+f(false))", "conditional return paths"),
    Case("var s='';function f(){try{return 3}finally{try{throw 5}catch(e){s+=e}}}String(f()+'/'+s)", "caught finalizer error preserves return"),
    Case("function f(){try{return;}finally{gc()}}String(f())", "empty return"),
    Case("function f(){var a={x:1};try{return a}finally{a.x=7}}String(f().x)", "returned object observes finalizer mutation"),
    Case("var n=0;function f(){try{return n++}finally{n++}}String(f()+'/'+n)", "return expression and finalizer each run once"),

    # Phase 464: the finalizer runs for normal and throwing completions.
    Case("try { 1; } finally { 2; }", "the original finally refusal"),
    Case("try{1;}finally{}", "empty finalizer preserves completion"),
    Case("var x=0;try{x=1}finally{x+=2}String(x)", "normal finalizer runs once"),
    Case("try{try{throw 7}finally{2}}catch(e){e}", "pending throw is resumed"),
    Case("try{try{throw 7}finally{throw 8}}catch(e){e}", "finalizer throw overrides pending throw"),
    Case("try{try{1}finally{throw 8}}catch(e){e}", "a finalizer can throw after normal completion"),
    Case("var s='';try{try{missing_name}finally{s+='f'}}catch(e){s+=e.name}String(s)", "finally preserves the VM's missing-global ReferenceError"),
    Case("try{try{missing_name}finally{throw 8}}catch(e){e}", "a finalizer throw replaces a missing-global ReferenceError"),
    Case("var x='';try{throw 1}catch(e){x+=e}finally{x+='f'}String(x)", "finalizer follows catch"),
    Case("try{try{throw 1}catch(e){throw 3}finally{2}}catch(e){e}", "catch throw passes through finalizer"),
    Case("try{try{throw 1}catch(e){throw 3}finally{throw 4}}catch(e){e}", "finalizer overrides catch throw"),
    Case("var x='';try{try{throw 1}finally{x+='a'}}catch(e){x+=e}finally{x+='b'}String(x)", "nested finalizers run inside out"),
    Case("try{try{throw {v:8}}finally{let a=2;gc();a;}}catch(e){e.v}", "pending object survives finalizer locals and GC"),
    Case("function f(){try{var x=1}finally{x+=2}return x}String(f())", "finalizer modifies a function local"),
    Case("try{throw 2}catch(e){e}finally{let e=4;e}", "finalizer has its own lexical scope"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='r';return {}}}};try{try{for(var x of a){throw 1}}finally{s+='f'}}catch(e){s+=e}String(s)", "iterator closes before an enclosing finalizer"),
    Case("var s='';var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='r';return {}}}};try{for(var x of a){try{throw 1}finally{s+='f'}}}catch(e){s+=e}String(s)", "an inner finalizer precedes iterator close"),

    # Phase 456: the protected block either completes or transfers the thrown
    # value to a fresh catch binding; no finalizer or pattern is implied.
    Case("try { 1; } catch (e) { 2; }", "the original try/catch refusal"),
    Case("try { throw 7; } catch (e) { e; }", "catch receives a thrown number"),
    Case("try { throw 3; } catch { 7; }", "optional catch binding"),
    Case("var x=7;try{throw 3}catch(x){x+=2}String(x)", "catch shadows an outer binding"),
    Case("var s='';try{throw 3}catch(e){s+=e;}String(s)", "catch effects survive the block"),
    Case("try { Object.create(42); } catch(e) { e.name; }", "native TypeError is caught"),
    Case("function f(){throw 8} try{f()}catch(e){e}", "a throw crosses a VM call frame"),
    Case("var o={};Object.defineProperty(o,'x',{get:function(){try{throw 5}catch(e){return e}}});try{o.x+2}catch(e){99}", "a reentrant callback catches within its own frame"),
    Case("var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){throw 7}}};try{for(var x of a){throw 4}}catch(e){e}", "the original throw wins over a failing iterator close"),
    Case("try{try{throw 1}catch(e){throw e+2}}catch(x){x}", "nested handler rethrows to outer handler"),
    Case("try{1;throw 2}catch(e){}", "empty catch preserves prior completion"),
    Case("try{throw 1}catch(e){e+2};", "completion survives a trailing empty statement"),
    Case("5;try{}catch(e){}", "empty try preserves earlier completion"),
    Case("try{1;while(false){}}catch(e){}", "empty loop resets script completion"),
    Case("try{throw 1}catch(e){let x=e; x+2}", "catch and block locals remain distinct"),
    Case("function f(){try{throw 3}catch(e){return e+1}}String(f())", "return from the catch"),
    Case("var n=0;try{throw 2}catch(e){n=e}try{throw 3}catch(e){n+=e}String(n)", "handlers do not leak"),
    Case("var s='';var it={};it[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='r';return {}}}};try{for(var x of it){throw 'x'}}catch(e){s+=e}String(s)", "abrupt loop exit closes before catch"),
    Case("var s='';var it={};it[Symbol.iterator]=function(){return {next:function(){throw 'x'},return:function(){s+='r';return {}}}};try{for(var x of it){}}catch(e){s+=e}String(s)", "iterator step error does not close"),

    Case("1 + 2", "a constant expression"),
    Case("'a' + 'b'", "string concatenation"),
    Case("7 * 6 - 2", "left-to-right precedence"),
    Case("[1,2,3].length", "an array literal and a property read"),
    Case("String(1 < 2) + String(2 <= 2) + String(1 !== 1)", "comparisons"),
    Case("function f(a) { return a + 1; } String(f(41))", "a function call"),

    # `var`: the compiler refused it outright, which made every ordinary
    # script uncompilable. It is a binding of the enclosing function, and at
    # the top level that function is the script, whose bindings are the global
    # object's.
    Case("var a = 1; String(a)", "a top-level var"),
    Case("var a = 1, b = 2; String(a + b)", "two declarators in one statement"),
    Case("var a = 1; { var b = 2; } String(a + b)",
         "a var nested in a block outlives the block"),
    Case("var x = 1; x += 4; String(x)", "a compound assignment to a var"),
    Case("function f() { var t = 7; return t; } String(f())",
         "a var in a function body is that function's, not the script's"),
    Case("function g() { var t = 0; for (var w = 0; w < 4; w++) t = t + w; return t; } String(g())",
         "a var inside a for inside a function"),

    # The ternary, which was refused as an unsupported expression.
    Case("true ? 'y' : 'n'", "the consequent is taken"),
    Case("1 > 2 ? 'y' : 'n'", "the alternate is taken"),

    # `do`/`while`, which was refused as an unsupported statement.
    Case("var e = 0; do { e = e + 1; } while (e < 2); String(e)", "a do loop round twice"),
    Case("var k = 0; do { k = k + 1; } while (false); String(k)",
         "a do loop runs its body once even when the test is false"),

    # `break` and `continue`, which were refused.
    Case("var m = 0; while (true) { m++; if (m > 3) break; } String(m)",
         "break out of a while whose test never fails"),
    Case("var t = 0; for (var i = 0; i < 10; i++) { if (i > 4) break; t += i; } String(t)",
         "break out of a for"),
    Case("var z = 0; do { z = z + 1; if (z > 2) break; } while (z < 10); String(z)",
         "break out of a do loop"),
    Case("var u = 0; for (var i = 0; i < 5; i++) { if (i == 2) continue; u += i; } String(u)",
         "continue in a for runs the update"),
    Case("var v = 0; for (var i = 0; i < 4; i++) { continue; v += 100; } String(v)",
         "continue as the whole body still advances the loop"),
    Case("var w = 0; var j = 0; while (j < 5) { j++; if (j == 3) continue; w += j; } String(w)",
         "continue in a while goes back to the test"),
    Case("var z = 0; var q = 0; do { q++; if (q == 2) continue; z += q; } while (q < 4); String(z)",
         "continue in a do loop goes to the test"),
    Case("String((function(){ var r = 0; for (var i = 0; i < 3; i++) "
         "{ for (var j = 0; j < 3; j++) { if (j == 1) continue; r++; } } return r; })())",
         "continue in an inner loop does not leave the outer one"),

    # Nested loops and the arithmetic that carries them.
    Case("var t = 0; for (var u = 0; u < 3; u++) { for (var v = 0; v < 3; v++) { t++; } } String(t)",
         "an inner loop runs to its end each time"),
    Case("function h(n) { var acc = 1; for (var i = 2; i <= n; i++) acc *= n; return acc; } String(h(5))",
         "a loop that multiplies"),
    Case("var arr = [1,2,3]; var n = 0; for (var i = 0; i < arr.length; i++) { n = n + arr[i]; } String(n)",
         "indexing an array in a loop"),
    Case("let s = 0; for (let z = 0; z < 4; z++) { s += z; } String(s)",
         "a let loop counter"),

    # `typeof`, the one unary operator the compiler refused. The VM answers
    # with the tree-walker's own `js_typeof_value`, so the two cannot drift;
    # an undeclared global is `undefined` on both paths, which is the one
    # place `typeof` must not throw (ECMA-262 §13.5.3).
    Case("String(typeof 1)", "typeof a number"),
    Case("String(typeof 'x') + String(typeof true) + String(typeof undefined)",
         "typeof a string, a boolean and an undefined"),
    Case("String(typeof null) + ' ' + String(typeof Symbol('s')) + ' ' + String(typeof Symbol)",
         "typeof null is object; typeof a symbol and of the Symbol function"),
    Case("String(typeof neverDeclaredAnywhere)",
         "typeof an unresolvable reference is undefined, not a ReferenceError"),
    Case("function f() { return 1; } String(typeof f) + String(typeof f())",
         "typeof a function and of its return"),

    # `switch`, which the compiler refused outright ("Switch compiled via AST
    # interpreter"). The discriminant is evaluated once and kept on the stack;
    # each clause test is a strict equality evaluated in source order until the
    # first match (ECMA-262 14.13.4), and a plain `break` leaves the switch
    # where a `continue` would reach the enclosing loop. Clause bodies share
    # one block scope, as in the tree-walker.
    Case("switch (1) { case 1: break; }", "the original refusal, and it takes the case"),
    Case("var r = 0; switch (2) { case 1: r = 1; break; case 2: r = 2; break; default: r = 3; } String(r)",
         "a middle clause is taken"),
    Case("var r = 0; switch (9) { case 1: r = 1; break; default: r = 3; case 2: r = 2; break; } String(r)",
         "default is taken when nothing matches, wherever the clause sits"),
    Case("var r = 'x'; switch ('b') { case 'a': r = 'A'; case 'b': r = 'B'; case 'c': r = 'C'; } String(r)",
         "fall-through: a matched clause runs to the end of the switch"),
    Case("var r = 0; switch ('1') { case 1: r = 10; break; case '1': r = 11; break; } String(r)",
         "the match is a strict equality, not a coercion ('1' is not 1)"),
    Case("var r = 0; switch (1) { case 1: r = 1; } switch (2) { case 1: r = 2; } String(r)",
         "a switch runs when nothing matches and one of no default exits cleanly"),
    Case("var n = 0; for (var i = 0; i < 3; i++) { switch (i) { case 1: continue; default: n += 1; } } String(n)",
         "continue inside a switch reaches the enclosing loop, not the switch"),
    Case("var r = 0; switch (1) { default: r = 5; break; case 1: r = 7; } String(r)",
         "fall-through from a matched clause into a default that sits after it"),
    Case("var r = 0; switch (3) { case 1: r += 1; case 2: r += 2; case 3: r += 3; default: r += 100; } String(r)",
         "fall-through chains from the only match to the end"),
    Case("var d = 0; function side() { d += 1; return 2; } var r = 0; switch (side()) { case 1: r = 1; break; case 2: r = d; } String(r) + '/' + String(d)",
         "the discriminant is evaluated exactly once"),

    # Object-literal spread, which the compiler refused with "This object
    # literal form is not supported by the bytecode compiler". The spread is
    # evaluated at its position, and CopyDataProperties (ECMA-262 §7.3.24) —
    # the tree-walker's own routine — copies the source's own enumerable keys
    # via a CreateDataProperty each. Null and undefined copy nothing.
    Case("var o = {a: 1, ...{b: 2}}; String(o.b)", "the original refusal"),
    Case("var o = {a: 1, ...undefined, ...null, ...7}; String(o.a) + '/' + String(Object.keys(o).length)",
         "spreading null, undefined or a number copies nothing"),
    Case("var o = {...{a: 1, b: 2, c: 3}, b: 9}; String(o.b) + '/' + String(o.a) + '/' + String(o.c)",
         "an own key written after the spread wins"),
    Case("var o = {a: 1, ...{a: 2, b: 2}, c: 3, ...{c: 4}}; String(o.a) + '/' + String(o.c)",
         "a later spread overwrites an earlier one"),
    Case("var o = {...[7, 8]}; String(o[0]) + '/' + String(o[1]) + '/' + String(Object.keys(o).join(','))",
         "an array spreads its indices"),
    Case("var o = {...'abc'}; String(o[0]) + '/' + String(o[1]) + '/' + String(o[2])",
         "a string spreads its positions"),
    Case("var d = ''; function mark(x) { d += x; return {p: x}; } var o = {...mark('a'), ...mark('b')}; String(d) + '/' + String(o.p)",
         "each spread is evaluated at its position"),
    Case("var o = {a: {...{b: {...{c: 5}}}}}; String(o.a.b.c)",
         "spread composes with nesting"),
    Case("var o = {}; var src = {x: 1}; o['s'] = 9; var p = {...src, s: o.s}; String(p.x) + '/' + String(p.s)",
         "spread next to an ordinary key, the key order agrees"),

    # Tagged templates, which the compiler refused with "Unsupported
    # expression in bytecode compiler". The tag runs first, the substitutions
    # after it, and the template object is built fresh on every evaluation —
    # the tree-walker does the same today, and neither path freezes the
    # arrays or caches per call site. `raw` is defined hidden, as
    # eval_tagged_template does.
    Case("function f() { return 1; } String(f`x`)", "the original refusal"),
    Case("var f = function(s) { return s[0] + '/' + s.raw[0]; }; String(f`abc`)",
         "the tag receives the cooked and the raw strings"),
    Case("var f = function(s, x, y) { return s[0] + x + s[1] + y + s[2]; }; String(f`a${40 + 2}b${6 * 7}c`)",
         "substitutions evaluate in order, left to right"),
    Case("var f = function(s) { return s.raw[0] + '/' + s[0]; }; String(f`\\u0041`)",
         "an escape: raw keeps the escape, cooked does not"),
    Case("var d = ''; var f = function(s) { d += 't'; return s[0].length; }; function sub() { d += 's'; return 'y'; } var r = f`q${sub()}w`; String(d) + '/' + String(r)",
         "the tag runs before the substitutions"),
    Case("var f = function(s) { return Object.keys(s).join(','); }; String(f`ab${1}cd`)",
         "the raw property is not enumerable on the strings array"),
    Case("var o = {f: function(s) { return s[0] + s.raw[0]; }}; String(o.f`xy`)",
         "a member-expression tag is bound to its receiver"),
    # Array binding patterns (Phase 421): original refusal first.
    Case("var [a, b] = [1, 2]; String(a)", "the original refusal"),
    Case("var [a,,b]=[1,2,3]; String(a+','+b)", "elisions still pull"),
    Case("var [a=5,b=4,c=9]=[undefined,null,0]; String(a+','+b+','+c)", "defaults only for undefined"),
    Case("var [[a,b],...c]=[[1,2],3,4]; String(a+','+b+','+c)", "nested patterns and rest"),
    Case("var [a,...b]='abc'; String(a+'/'+b.length+'/'+b)", "string iteration and rest"),
    Case("var src={}; var n=0; src['@@iterator']=function(){return {n:40,next:function(){n++;this.n++;return {value:this.n,done:false};},return:function(){n+=10;return {};}}}; var [a,b]=src; String(a+','+b+'/'+n)", "lazy protocol, receiver, and close"),
    Case("var a=42; function f(){var [a]=[1]; return a;} String(f()+'/'+a)", "function var does not overwrite global"),
    Case("function f(a){var [a,b]=[3,4]; return String(a)+','+b;} String(f(8))", "parameter redeclaration"),
    Case("var out=''; {let [a,b]=[1,2];out=String(a)+String(b);} String(out)", "block lexical bindings"),
    Case("var [a=function(){}]=[]; String(a.name)", "inferred default function name"),
    Case("var [a=3,b=a+2]=[]; String(a+','+b)", "defaults observe earlier bindings"),
    Case("var n=0; var src={}; src['@@iterator']=function(){return {next:function(){n++;return {value:n,done:n>3};}}}; var [a,...b]=src; String(a+'/'+b+'/'+n)", "rest drains the iterator"),
    Case("var a=[1,2]; a['@@iterator']=function(){return {next:function(){return {value:9,done:false};}}}; var [x]=a; String(x)", "array iterator override"),
    Case("var a=[1,2]; a[Symbol.iterator]=function(){return {next:function(){return {value:9,done:false};}}}; var [x]=a; String(x)", "symbol iterator override"),
    Case("var a=42; function f(){let [a]=[1]; return a;} String(f()+'/'+a)", "function lexical scope"),
    Case("function f(a){var [b]=[3]; return String(a)+','+b;} String(f(1,2,3))", "extra call arguments do not shift slots"),

    # for-of over a simple var or identifier (Phase 446).
    Case("var s = \"\"; for (var k of [1,2]) { s += k; } String(s)", "the original refusal"),
    Case("var s=\"\"; for(var x of [1,undefined,3]){s+=String(x)+\",\";} String(s)", "undefined remains an element"),
    Case("var s=\"before\"; for(var x of []) {s=\"bad\";} String(s)", "empty iterable"),
    Case("var s=\"\"; for(var x of \"a💡b\") {s+=x+\"/\";} String(s)", "string code points"),
    Case("var n=0;for(var x of [1,2,3,4]) {if(x==2)continue;if(x==4)break;n+=x;}String(n)", "break and continue"),
    Case("var s=\"\";for(var x of [1,2]){for(var y of [3,4]){s+=x*y+\",\";}}String(s)", "nested loops"),
    Case("var a=9; function f(a){for(var a of [1,2]){}return a;} String(f(6)+\"/\"+a)", "a parameter is updated, not the global"),
    Case("var x=0;for(x of [4,5]){}String(x)", "assignment to an existing name"),
    Case("var n=0;var a=[1,2];a[Symbol.iterator]=function(){return {next:function(){n++;return {value:9,done:n>2};}}};for(var x of a){n+=10;break;}String(x+\"/\"+n)", "overridden array iterator"),
    Case("var n=0;var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){n++;return {}}}};for(var x of a){break;}String(n)", "break closes"),
    Case("var n=0;var a={};a[Symbol.iterator]=function(){return {next:function(){n++;return {value:n,done:n>3}},return:function(){n+=100;return {}}}};for(var x of a){if(x<3)continue;break;}String(n)", "continue does not close"),
    Case("var n=0;var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){n++;return {}}}};function f(){for(var x of a){return 7;}}String(f()+\"/\"+n)", "return closes"),
    Case("var s=0;for(var x of [1,2,3]){{let y=x*2;if(x==2)continue;s+=y;}}String(s)", "continue unwinds a block local"),
    Case("var s=0;for(var x of [1,2,3]){{let y=x*2;if(x==2)break;s+=y;}}String(s)", "break unwinds a block local"),
    Case("var s=\"\";for(var x of [1,2,3]){switch(x){case 2:continue;default:s+=x;}}String(s)", "continue from switch"),
    Case("var a=[];for(var x of [1,2]) {a.push(x);}String(a)", "body calls array push"),
    Case("var a=[];a.length=3;var r=\"\";for(var x of a){r+=String(x)+\",\"}String(r)", "sparse length yields holes"),
    Case("var a=[1,2];var s=\"\";for(var x of a){s+=x;if(x==1)a.push(3)}String(s)", "array growth during iteration"),
    Case("var n=0;var a={};a[Symbol.iterator]=function(){return {next:function(){n++;return {done:n>2,value:n}},return:function(){n+=10;return {}}}};for(var x of a){}String(n)", "normal exhaustion does not close"),
    Case("var n=0;var a={};a[Symbol.iterator]=function(){return {next:function(){n++;return {done:false,value:n}},return:function(){n+=10;return {}}}};function f(){for(var x of a){for(var y of a){return x+y;}}}String(f()+\"/\"+n)", "nested return closes inside out"),
    Case("var n=0;for(var x of [1,2]){var [v]=[x];n+=v;}String(n)", "nested destructuring in the body"),

    Case("var a=[]; a.length=2; Object.defineProperty(a,\"1\",{get:function(){return 9;},configurable:true}); var [u,v]=a; String(v)", "a sparse binding reads an accessor beyond stored elements"),
    Case("var a=[];a.length=2;Object.defineProperty(a,\"1\",{get:function(){return 9;},configurable:true});var s=\"\";for(var x of a){s+=String(x)+\",\"}String(s)", "for-of reads sparse accessors"),
    Case("for(var k of []){} String(k)", "empty var loop still declares the name"),
    Case("var k=7;for(var k of []){} String(k)", "empty loop does not overwrite an existing binding"),
    # Phase 546: OpCall rejects non-callables as TypeErrors without coercion.
    Case("try{(0)()}catch(e){e.name}", "non-callable number throws TypeError"),
    Case("try{null()}catch(e){e.name}", "null call throws TypeError"),
    Case("try{undefined()}catch(e){e.name}", "undefined call throws TypeError"),
    Case("try{Symbol('x')()}catch(e){e.name}", "symbol call throws TypeError"),
    Case("try{(0)()}catch(e){String(Object.getPrototypeOf(e)===TypeError.prototype)}", "TypeError has the correct prototype"),
    Case("var s='';try{(0)(s+='a',s+='b')}catch(e){s+=e.name}String(s)", "call arguments run before TypeError"),
    Case("function arg(){throw 'argument'}try{(0)(arg())}catch(e){e}", "argument throw precedes IsCallable"),
    Case("var s='',o={toString:function(){s+='c';return 'x'}};try{o()}catch(e){s+=e.name}String(s)", "non-callable object is not coerced"),
    Case("var o={toString:function(){throw 'converted'}};try{o()}catch(e){e.name}", "conversion cannot replace TypeError"),
    Case("function f(){(0)()}try{f()}catch(e){e.name}", "TypeError unwinds a VM frame"),
    Case("var s='';try{try{(0)()}finally{s+='f'}}catch(e){s+=e.name}String(s)", "TypeError runs finalizer"),
    # Phase 552: dotted assignment evaluates its base before the RHS, then
    # rejects a nullish base at the store rather than discarding the write.
    Case("try{null.x=1}catch(e){e.name}", "null dotted write throws"),
    Case("try{undefined.x=1}catch(e){e.name}", "undefined dotted write throws"),
    Case("try{null.x=1}catch(e){e.message}", "null dotted write diagnostic"),
    Case("var s='';function base(){s+='b';return null}function rhs(){s+='r';return 1}try{base().x=rhs()}catch(e){s+=e.name}String(s)", "base then RHS then TypeError"),
    Case("var s='';function base(){s+='b';throw 'base'}function rhs(){s+='r';return 1}try{base().x=rhs()}catch(e){s+=e}String(s)", "base throw prevents RHS"),
    Case("var s='';function base(){s+='b';return null}function rhs(){s+='r';throw 'rhs'}try{base().x=rhs()}catch(e){s+=e}String(s)", "RHS throw precedes nullish store"),
    Case("var s='';function base(){s+='b';return undefined}try{base().x+=(s+='r')}catch(e){s+=e.name}String(s)", "compound nullish read precedes RHS"),
    Case("var s='';function base(){s+='b';return null}try{base().x++}catch(e){s+=e.name}String(s)", "nullish update reads first"),
    Case("var s='',o={x:1},saved=o;function base(){s+='b';return o}function rhs(){s+='r';o=null;gc();return 7}var v=(base().x=rhs());String(s+'/'+saved.x+'/'+v)", "original base survives RHS mutation and GC"),
    Case("var a={},b={};var v=(a.x=b.y=4);String(a.x+'/'+b.y+'/'+v)", "nested dotted assignment values"),
    Case("function f(){null.x=1}try{f()}catch(e){e.name}", "nullish store unwinds a frame"),
    Case("var s='';try{try{undefined.x=(s+='r')}finally{s+='f'}}catch(e){s+=e.name}String(s)", "nullish store runs finally"),
    Case("var s='',it={};it[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return {}}}};try{for(var x of it){null.x=1}}catch(e){s+=e.name}String(s)", "nullish store closes iterator"),
    # Phase 563: compound dotted writes and updates retain the resolved base.
    Case("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=(base().x+=3);String(n+'/'+a.x+'/'+b.x+'/'+v)", "compound plus reference"),
    Case("var a={x:12},b={x:50},n=0;function base(){n++;return n==1?a:b}var v=(base().x-=5);String(n+'/'+a.x+'/'+b.x+'/'+v)", "compound minus reference"),
    Case("var a={x:6},n=0;function base(){n++;return a}var v=(base().x*=3);String(n+'/'+a.x+'/'+v)", "compound multiply reference"),
    Case("var a={x:12},n=0;function base(){n++;return a}var v=(base().x/=3);String(n+'/'+a.x+'/'+v)", "compound divide reference"),
    Case("var a={x:13},n=0;function base(){n++;return a}var v=(base().x%=5);String(n+'/'+a.x+'/'+v)", "compound remainder reference"),
    Case("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=base().x++;String(n+'/'+a.x+'/'+b.x+'/'+v)", "postfix increment reference"),
    Case("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=++base().x;String(n+'/'+a.x+'/'+b.x+'/'+v)", "prefix increment reference"),
    Case("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=base().x--;String(n+'/'+a.x+'/'+b.x+'/'+v)", "postfix decrement reference"),
    Case("var a={x:2},b={x:40},n=0;function base(){n++;return n==1?a:b}var v=--base().x;String(n+'/'+a.x+'/'+b.x+'/'+v)", "prefix decrement reference"),
    Case("var s='',v=2,o={};Object.defineProperty(o,'x',{get:function(){s+='g';return v},set:function(x){s+='s';v=x}});function base(){s+='b';return o}function rhs(){s+='r';return 3}var result=(base().x+=rhs());String(s+'/'+v+'/'+result)", "compound accessor order"),
    Case("var s='',v=2,o={};Object.defineProperty(o,'x',{get:function(){s+='g';return v},set:function(x){s+='s';v=x}});function base(){s+='b';return o}var result=base().x++;String(s+'/'+v+'/'+result)", "postfix accessor order"),
    Case("var a={x:1},b={x:4},o=a;function rhs(){o=b;return 2}var v=(o.x+=rhs());String(a.x+'/'+b.x+'/'+v)", "RHS changes base variable"),
    Case("var a={x:2},b={x:4},n=0;function base(){n++;return a}var v=(base().x+=(b.x*=2));String(n+'/'+a.x+'/'+b.x+'/'+v)", "nested dotted compounds"),
    Case("var s='';function base(){s+='b';throw 'base'}function rhs(){s+='r';return 2}try{base().x+=rhs()}catch(e){s+=e}String(s)", "base throw"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';throw 'get'}});function base(){s+='b';return o}function rhs(){s+='r';return 2}try{base().x+=rhs()}catch(e){s+=e}String(s)", "getter throw before RHS"),
    Case("var s='',o={x:1};function base(){s+='b';return o}function rhs(){s+='r';throw 'rhs'}try{base().x+=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "RHS throw before store"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return 1},set:function(x){s+='s';throw 'set'}});function base(){s+='b';return o}try{base().x++}catch(e){s+=e}String(s)", "setter throw"),
    Case("var s='';function base(){s+='b';return null}function rhs(){s+='r';return 2}try{base().x+=rhs()}catch(e){s+=e.name}String(s)", "nullish compound read"),
    Case("var s='';function base(){s+='b';return undefined}try{base().x++}catch(e){s+=e.name}String(s)", "nullish postfix read"),
    Case("var out=0;function base(){var o={};Object.defineProperty(o,'x',{get:function(){gc();return 5},set:function(v){out=v}});return o}function rhs(){gc();return 2}var v=(base().x+=rhs());String(out+'/'+v)", "GC retains compound base"),
    Case("var out=0;function base(){var o={};Object.defineProperty(o,'x',{get:function(){gc();return 5},set:function(v){gc();out=v}});return o}var v=base().x++;String(out+'/'+v)", "GC retains update base"),
    Case("var s='',o={x:2};function base(){s+='b';return o}function f(){try{return base().x++}finally{s+='f'}}String(f()+'/'+s)", "postfix result through finally"),
    # Phase 578: update expressions convert once before incrementing.
    Case("var x='2';var r=x++;String(r+'/'+x+'/'+typeof r+'/'+typeof x)", "postfix string"),
    Case("var x='2';var r=++x;String(r+'/'+x+'/'+typeof r)", "prefix string"),
    Case("var x='2';var r=x--;String(r+'/'+x+'/'+typeof r)", "postfix decrement string"),
    Case("var x='2';var r=--x;String(r+'/'+x+'/'+typeof r)", "prefix decrement string"),
    Case("function f(){var x='0x10';var r=x++;return String(r+'/'+x+'/'+typeof r)}f()", "local hex string update"),
    Case("var o={x:' 3 '};var r=o.x++;String(r+'/'+o.x+'/'+typeof r+'/'+typeof o.x)", "dotted postfix string"),
    Case("var o={x:'3'};var r=++o.x;String(r+'/'+o.x+'/'+typeof r)", "dotted prefix string"),
    Case("var o={x:'3'};var r=o['x']--;String(r+'/'+o.x+'/'+typeof r)", "computed postfix string"),
    Case("var x=true;var r=x++;String(r+'/'+x+'/'+typeof r)", "boolean update"),
    Case("var x=null;var r=x--;String(r+'/'+x+'/'+typeof r)", "null update"),
    Case("var x=undefined;var r=x++;String(r+'/'+x+'/'+typeof r)", "undefined update"),
    Case("var x='no';var r=++x;String(r+'/'+x+'/'+typeof r)", "NaN update"),
    Case("var x=-0;var r=x++;String(1/r+'/'+x)", "postfix minus zero"),
    Case("var x=Infinity;var r=x--;String(r+'/'+x)", "infinite decrement"),
    Case("var s='',x={valueOf:function(){s+='v';return '4'}};var r=x++;String(s+'/'+r+'/'+x+'/'+typeof r)", "valueOf conversion"),
    Case("var s='',x={valueOf:function(){s+='v';return {}},toString:function(){s+='t';return '6'}};var r=--x;String(s+'/'+r+'/'+x)", "valueOf fallback toString"),
    Case("var s='',x={};x[Symbol.toPrimitive]=function(h){s+=h;return '7'};var r=x++;String(s+'/'+r+'/'+x)", "Symbol.toPrimitive number hint"),
    Case("var s='',x={valueOf:function(){s+='v';throw 'coerce'}};try{x++}catch(e){s+=e}String(s+'/'+typeof x)", "throw during conversion"),
    Case("var x=Symbol('x');try{x++}catch(e){String(e.name+'/'+typeof x)}", "symbol rejects numeric conversion"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return {valueOf:function(){s+='v';return '4'}}},set:function(v){s+='s'+v}});var r=o.x++;String(s+'/'+r+'/'+typeof r)", "getter conversion setter order"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return {valueOf:function(){s+='v';throw 'bad'}}},set:function(v){s+='s'}});try{o.x++}catch(e){s+=e}String(s)", "conversion throw prevents setter"),
    Case("var s='';function base(){s+='b';return {x:{valueOf:function(){s+='v';gc();return 3}}}}var r=base().x++;String(s+'/'+r)", "ephemeral dotted base across GC"),
    Case("var s='',x={valueOf:function(){s+='v';gc();return '3'}};var r=x++;String(s+'/'+r+'/'+x)", "operand across GC"),
    Case("var x={valueOf:function(){return {}}};x.toString=function(){return {}};try{x++}catch(e){String(e.name+'/'+typeof x)}", "object conversion rejects nonprimitives"),
    Case("var s='',x={valueOf:function(){s+='v';return 4}};function f(){try{return x++}finally{s+='f'}}String(f()+'/'+x+'/'+s)", "postfix result through finally"),
    Case("var x={tag:7,valueOf:function(){x=null;gc();return this.tag}};var r=x++;String(r+'/'+x)", "mutated operand across GC"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){return {tag:4,valueOf:function(){gc();return this.tag}}},set:function(v){s+=v}});var r=o.x++;String(r+'/'+s)", "getter operand across GC"),
    Case("var s='',x={};x[Symbol.toPrimitive]=function(h){s+=h;return Symbol('x')};try{x++}catch(e){s+=e.name}String(s+'/'+typeof x)", "symbol produced by conversion"),
    # Phase 588: computed assignment references retain base and raw key.
    Case("var s='',o={x:2};function base(){s+='b';return o}function key(){s+='k';return 'x'}function rhs(){s+='r';return 7}var v=(base()[key()]=rhs());String(s+'/'+o.x+'/'+v)", "simple computed reference order"),
    Case("var s='';function base(){s+='b';throw 'base'}function key(){s+='k';return 'x'}function rhs(){s+='r';return 7}try{base()[key()]=rhs()}catch(e){s+=e}String(s)", "base throw prevents key and RHS"),
    Case("var s='',o={};function base(){s+='b';return o}function key(){s+='k';throw 'key'}function rhs(){s+='r';return 7}try{base()[key()]=rhs()}catch(e){s+=e}String(s)", "key throw prevents RHS"),
    Case("var s='';function base(){s+='b';return null}function key(){s+='k';return 'x'}function rhs(){s+='r';return 7}try{base()[key()]=rhs()}catch(e){s+=e.name}String(s)", "nullish store after RHS"),
    Case("var s='';function base(){s+='b';return null}function key(){s+='k';return 'x'}function rhs(){s+='r';throw 'rhs'}try{base()[key()]=rhs()}catch(e){s+=e}String(s)", "throwing RHS wins over nullish store"),
    Case("var s='',k={toString:function(){s+='t';return 'x'}};function key(){s+='k';return k}function rhs(){s+='r';return 7}try{null[key()]=rhs()}catch(e){s+=e.name}String(s)", "nullish skips object key conversion"),
    Case("var s='',a={x:2},b={x:40},n=0;function base(){s+='b';n++;return n==1?a:b}function key(){s+='k';return 'x'}function rhs(){s+='r';return 3}var v=(base()[key()]+=rhs());String(s+'/'+a.x+'/'+b.x+'/'+v)", "compound retains base and key"),
    Case("var s='',a={x:2,y:40},n=0;function key(){s+='k';n++;return n==1?'x':'y'}var v=(a[key()]+=3);String(s+'/'+a.x+'/'+a.y+'/'+v)", "compound key expression runs once"),
    Case("var s='',a={x:2},b={x:40},o=a,k='x';function rhs(){s+='r';o=b;k='y';gc();return 3}var v=(o[k]+=rhs());String(s+'/'+a.x+'/'+b.x+'/'+v)", "RHS mutates base and key"),
    Case("var a={x:12};String((a['x']-=5)+'/'+(a['x']*=3)+'/'+(a['x']/=3)+'/'+(a['x']%=4)+'/'+a.x)", "computed numeric compounds"),
    Case("var s='',a={x:2},b={x:40},n=0;function base(){s+='b';n++;return n==1?a:b}function key(){s+='k';return 'x'}var v=base()[key()]++;String(s+'/'+a.x+'/'+b.x+'/'+v)", "postfix retains base and key"),
    Case("var s='',a={x:'2'},b={x:40},n=0;function base(){s+='b';n++;return n==1?a:b}function key(){s+='k';return 'x'}var v=++base()[key()];String(s+'/'+a.x+'/'+b.x+'/'+v+'/'+typeof v)", "prefix retains base and key"),
    Case("var a={x:2},n=0;function key(){n++;return 'x'}var p=a[key()]--;var q=--a[key()];String(n+'/'+a.x+'/'+p+'/'+q)", "computed decrements"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return 2},set:function(v){s+='s'+v}});function base(){s+='b';return o}function key(){s+='k';return 'x'}function rhs(){s+='r';return 3}var v=(base()[key()]+=rhs());String(s+'/'+v)", "compound getter RHS setter order"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return '2'},set:function(v){s+='s'+v}});function key(){s+='k';return 'x'}var v=o[key()]++;String(s+'/'+v+'/'+typeof v)", "postfix getter setter order"),
    Case("var s='';function base(){s+='b';return null}function key(){s+='k';return 'x'}function rhs(){s+='r';return 3}try{base()[key()]+=rhs()}catch(e){s+=e.name}String(s)", "nullish compound read before RHS"),
    Case("var s='';function base(){s+='b';return undefined}function key(){s+='k';return 'x'}try{base()[key()]++}catch(e){s+=e.name}String(s)", "nullish update read"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';throw 'get'}});function key(){s+='k';return 'x'}function rhs(){s+='r';return 3}try{o[key()]+=rhs()}catch(e){s+=e}String(s)", "getter throw before RHS"),
    Case("var s='',o={x:2};function key(){s+='k';return 'x'}function rhs(){s+='r';throw 'rhs'}try{o[key()]+=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "RHS throw prevents store"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){s+='g';return 2},set:function(v){s+='s';throw 'set'}});function key(){s+='k';return 'x'}try{o[key()]++}catch(e){s+=e}String(s)", "setter throw"),
    Case("var k=Symbol('k'),o={};o[k]=3;var v=o[k]++;String(v+'/'+o[k])", "symbol key update"),
    Case("var a={},b={};var v=(a['x']=b['y']=4);String(a.x+'/'+b.y+'/'+v)", "nested computed assignment"),
    Case("var s='',o={x:3};function key(){s+='k';return 'x'}function f(){try{return o[key()]++}finally{s+='f'}}String(f()+'/'+o.x+'/'+s)", "postfix result through finally"),
    Case("var out=0;function base(){var o={};Object.defineProperty(o,'x',{get:function(){gc();return 5},set:function(v){out=v}});return o}function rhs(){gc();return 2}var v=(base()['x']+=rhs());String(out+'/'+v)", "ephemeral computed base across GC"),
    Case("var out=0;function base(){var o={};Object.defineProperty(o,'x',{get:function(){gc();return '5'},set:function(v){gc();out=v}});return o}var v=base()['x']++;String(out+'/'+v)", "computed update base across GC"),
    Case("var out=0;function base(){var o={};Object.defineProperty(o,'x',{set:function(v){gc();out=v}});return o}function key(){return {toString:function(){gc();return 'x'}}}function rhs(){gc();return 9}var v=(base()[key()]=rhs());String(out+'/'+v)", "computed store base and key across GC"),
    Case("var s='',it={};it[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return {}}}};function key(){s+='k';return 'x'}function rhs(){s+='r';return 2}try{for(var x of it){null[key()]=rhs()}}catch(e){s+=e.name}String(s)", "nullish store closes iterator"),
    Case("var s='',o={x:2};function key(){s+='k';throw 'key'}try{o[key()]++}catch(e){s+=e}String(s+'/'+o.x)", "computed update key throws"),
    Case("var s='',o={};Object.defineProperty(o,'x',{get:function(){return {valueOf:function(){s+='v';return '4'}}},set:function(x){s+='s'+x}});function key(){s+='k';return 'x'}var v=o[key()]++;String(s+'/'+v+'/'+typeof v)", "postfix numeric conversion before store"),
    Case("var s='',o={},k={toString:function(){s+='t';return 'x'}};function rhs(){s+='r';return 7}var v=(o[k]=rhs());String(s+'/'+o.x+'/'+v)", "simple object-key conversion after RHS"),
    Case("var s='',k={toString:function(){s+='t';return 'x'}};function base(){s+='b';return {}}function key(){s+='k';return k}function rhs(){s+='r';throw 'rhs'}try{base()[key()]=rhs()}catch(e){s+=e}String(s)", "RHS throw avoids key conversion"),
    Case("var s='',k={toString:function(){s+='t';return 'x'}},o={x:1};function rhs(){s+='r';return 4}var v=(o[k]=rhs());String(s+'/'+o.x+'/'+v)", "simple object key store"),
    # Phase 589: object keys are converted at both accesses in both engines.
    Case("var s='',o={x:2},k={toString:function(){s+='t';return 'x'}};function base(){s+='b';return o}function key(){s+='k';return k}function rhs(){s+='r';return 3}var v=(base()[key()]+=rhs());String(s+'/'+o.x+'/'+v)", "computed object key access 1"),
    Case("var s='',o={x:2},k={toString:function(){s+='t';return 'x'}};function key(){s+='k';return k}var v=o[key()]++;String(s+'/'+o.x+'/'+v)", "computed object key access 2"),
    Case("var n=0,o={x:2,y:40},k={toString:function(){n++;return n==1?'x':'y'}};var v=(o[k]+=3);String(n+'/'+o.x+'/'+o.y+'/'+v)", "computed object key access 3"),
    Case("var n=0,o={x:2,y:40},k={toString:function(){n++;return n==1?'x':'y'}};var v=o[k]++;String(n+'/'+o.x+'/'+o.y+'/'+v)", "computed object key access 4"),
    Case("var s='',o={x:2},k={toString:function(){s+='t';if(s=='t')return 'x';throw 'store'}};function rhs(){s+='r';return 3}try{o[k]+=rhs()}catch(e){s+=e}String(s+'/'+o.x)", "computed object key access 5"),
    Case("var s='',k={toString:function(){s+='t';gc();return 'x'}},o={x:2};function rhs(){s+='r';gc();return 3}var v=(o[k]+=rhs());String(s+'/'+o.x+'/'+v)", "computed object key access 6"),
    # Phase 623: break and continue from catch without crossing live handlers or case lexicals.
    Case("while(true){try{throw 1}catch(e){break}}", "original jump from catch"),
    Case("for(var i=0;i<3;i++){try{if(i===1)throw 1}catch(e){break}}", "for break from catch"),
    Case("var n=0;do{try{throw 1}catch(e){break}}while(n++<3);", "do-while break from catch"),
    Case("for(var x of [1,2]){try{throw 1}catch(e){break}}", "for-of break from catch"),
    Case("switch(1){case 1:try{throw 1}catch(e){break}}", "switch break from catch"),
    Case("function f(){var i=0,s='';while(i<4){i++;try{if(i===2)throw 'c';if(i===3)throw 'b'}catch(e){if(e==='c')continue;break}s+=i}return s}String(f())", "while continue and break from catch"),
    Case("function f(){var s='';for(var i=0;i<5;i++){try{if(i%2===1)throw 'c';if(i===4)throw 'b'}catch(e){if(e==='c')continue;break}s+=i}return s}String(f())", "for continue and break from catch"),
    Case("function f(){var i=0,s='';do{i++;try{if(i===2)throw 'c';if(i===4)throw 'b'}catch(e){if(e==='c')continue;break}s+=i}while(i<5);return s}String(f())", "do-while continue and break from catch"),
    Case("function f(){var s='';for(var x of [1,2,3,4]){try{if(x===2)throw 'c';if(x===3)throw 'b'}catch(e){if(e==='c')continue;break}s+=x}return s}String(f())", "for-of continue and break from catch"),
    Case("function f(){let a=9;for(var i=0;i<3;i++){try{throw 1}catch(e){let x=4;break}}let b=2;return a+b}String(f())", "for break keeps outer locals balanced"),
    Case("function f(){let a=9,i=0;do{try{throw 1}catch(e){let x=5;break}}while(i++<3);let b=2;return a+b}String(f())", "do-while break keeps outer locals balanced"),
    Case("function f(){let a=9;switch(1){case 1:try{throw 1}catch(e){let x=5;break}}let b=2;return a+b}String(f())", "switch break keeps outer locals balanced"),
    Case("function f(){let a=9,s=0;for(var i=0;i<3;i++){try{throw i}catch(e){let x=10;s+=e+x;continue}}let b=2;return a+b+s}String(f())", "for continue pops catch and block locals"),
    Case("function f(){let a=9,s='';for(var i=0;i<4;i++){try{throw i}catch(e){switch(e){case 1:{let y=5;continue}case 3:break}s+=e}}let b=2;return s+':'+(a+b)}String(f())", "continue skips lexical-free switch from catch"),
    Case("function f(){let a=9,s=0;for(let i=0;i<5;i++){try{if(i===1||i===3)throw i}catch(e){s+=e;continue}if(i===4)break;s+=10}let b=2;return a+b+s}String(f())", "for let init survives continue and drops on break"),
    Case("function f(){let a=9;while(true){try{throw [1,[2,3]]}catch([x,[y,z]]){let t=x+y+z;if(t===6)break}}let b=2;return a+b}String(f())", "array catch destructuring break cleanup"),
    Case("var n=0,s='';var it={};it[Symbol.iterator]=function(){return {next:function(){n++;return {value:n,done:n>3}},return:function(){s+='R';return {done:true}}}};function f(){for(var x of it){try{if(x===1)throw 'c';if(x===2)throw 'b'}catch(e){s+=e;if(e==='c')continue;break}}return s}String(f())", "for-of continue skips close and break closes"),
    Case("var n=0,s='';var it={};it[Symbol.iterator]=function(){return {next:function(){n++;return {value:n,done:false}},return:function(){s+='R';throw 'ret'}}};function f(){try{for(var x of it){try{throw x}catch(e){s+=e;break}}}catch(o){s+=':'+o}return s}String(f())", "for-of close error from catch break reaches outer catch"),
    Case("function f(){let a=9,s='';while(true){try{try{throw 1}catch(e){s+='c';return 2}}finally{try{throw 3}catch(e2){s+='f'+e2;break}}}let b=2;return s+':'+(a+b)}String(f())", "catch inside inlined finalizer breaks outer while"),
    Case("function f(){let a=9,s='';while(true){try{s+='t';throw 1}finally{try{throw 2}catch(e){s+='c'+e;break}}}let b=2;return s+':'+(a+b)}String(f())", "catch inside throw finalizer breaks outer while"),
    # Phase 637: break and continue across live handlers and nested inlined finalizers.
    Case("while(true){try{try{}finally{break}}finally{}}", "original jump through live outer finalizer"),
    Case("function f(){while(true){try{try{return 1}finally{try{return 2}finally{break}}}finally{}}return 3}String(f())", "original nested inlined finalizer jump"),
    Case("function f(){while(true){try{try{throw 1}catch(e){break}}catch(o){}}}f()", "original jump from catch through live outer catch"),
    Case("function f(){while(true){try{try{throw 1}catch(e){break}}finally{}}}f()", "original jump from catch through live outer finalizer"),
    Case("function f(){var s='';while(true){try{s+='t';break}finally{s+='f'}}return s}f()", "while break directly from try runs finally"),
    Case("function f(){var s='';for(var i=0;i<3;i++){try{s+=i;if(i==1)continue;s+='a'}finally{s+='f'}}return s}f()", "for continue directly from try runs finally"),
    Case("function f(){var i=0,s='';do{i++;try{s+='t'+i;if(i==2)break}finally{s+='f'}}while(i<5);return s}f()", "do-while break directly from try runs finally"),
    Case("function f(){var s='';for(var x of [1,2,3]){try{s+=x;if(x==2)break}finally{s+='f'}}return s}f()", "for-of break directly from try runs finally"),
    Case("function f(){var s='';switch(1){case 1:try{s+='t';break}finally{s+='f'}s+='x'}return s}f()", "switch break directly from try runs finally"),
    Case("function f(){var s='';while(true){try{try{s+='t';throw 1}finally{s+='i';break}}catch(e){s+='c'}finally{s+='o'}}return s}f()", "throwing finally break through outer catch and finally"),
    Case("function f(){var s='';for(var i=0;i<3;i++){try{try{if(i==1)throw 1}finally{s+='i'+i;continue}}finally{s+='o'+i}}return s}f()", "finally continue through outer finally on for"),
    Case("function f(){var s='';for(var x of [1,2,3]){try{if(x==2)throw 9}finally{s+='f'+x;if(x==2)break}}return s}f()", "for-of direct break from throwing finally"),
    Case("function f(){var s='';while(true){try{try{throw 1}catch(e){s+='c'+e;break}}catch(o){s+='o'}finally{s+='f'}}return s}f()", "catch break skips outer catch and runs outer finally"),
    Case("function f(){var s='';for(var i=0;i<3;i++){try{try{if(i==1)throw 'k'}catch(e){s+=e;continue}}catch(o){s+='o'}finally{s+='f'}}return s}f()", "catch continue skips outer catch and runs outer finally"),
    Case("function f(){var s='';while(true){try{try{throw [7]}catch([a]){s+=a;break}}finally{let a=3;s+=':'+a}}return s}f()", "outer finally after exited array catch allows lexical a"),
    Case("function f(){var s='';try{throw [5]}catch([a]){while(true){try{try{throw 1}catch(e){break}}finally{{let a=3;s+=a}}}s+='/'+a}return s}f()", "nested catch jump preserves outer array catch guard"),
    Case("function f(){var s='';while(true){try{try{return 1}finally{s+='i';try{return 2}finally{s+='j';break}}}finally{s+='o'}}return s}f()", "nested inlined finalizer break unwinds outer finally"),
    Case("function f(c){var s='';while(true){try{try{return 10}finally{try{return 20}finally{s+='j';if(c)break}}}finally{s+='o'}}return s+':after'}f(0)+'/'+f(1)", "conditional break in nested inlined finalizer preserves fallthrough return"),
    Case("function f(){var s='';for(var i=0;i<3;i++){try{return 1}finally{try{return 2}finally{s+=i;continue}}}return s}f()", "nested inlined finalizer continue targets outer for"),
    Case("var s='',a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';return {}}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';return {}}}};function f(){for(var x of a){try{try{for(var y of b){return 1}}finally{s+='i';break}}finally{s+='o'}}return s}f()", "interleaved for-of return and inlined finalizer break close inner then outer"),
    Case("function f(){var s='';for(var i=0;i<3;i++){try{switch(i){case 0:try{continue}finally{s+='a';break}s+='bad';case 1:s+='1';break}s+='x'}finally{s+='o'+i}}return s}f()", "finally break to inner switch survives outer handler unwind"),
    Case("function f(){var n=0,s='';while(n++<2){try{try{continue}finally{while(true){s+='w';break}if(n==2)break}}finally{s+='o'}}return s}f()", "inner loop inside unwound finally preserves outer loop break"),
    Case("function f(){var s='';try{while(true){try{try{break}finally{s+='i'}}finally{s+='o';throw 'Z'}}}catch(e){s+=':'+e}return s}f()", "throw inside unwound outer finally overrides break"),
    Case("function f(){var s='';while(true){try{try{break}finally{s+='i'}}finally{s+='o';return s}}return 'bad'}f()", "return inside unwound outer finally overrides break"),
    Case("function f(){let a=10,s=0;for(let i=0;i<4;i++){let b=20;try{let c=30;try{let d=40;if(i<3)continue;break}finally{let e=5;s+=e}}finally{let g=1;s+=g}}let z=5;return a+z+s}String(f())", "for let locals stay aligned across multi-handler continue and break"),
    Case("for(var x of [1,2]){try{try{break}finally{}}finally{}}", "script empty completion for-of break through nested finalizers"),
    # Phase 650: switch case lexicals, TDZ/const, function hoisting, and jump unwinding across lexical switches.
    Case("function f(){let a=9;while(true){try{switch(2){case 1:let x=3;case 2:return 1}}finally{break}}let z=4;return a+z}String(f())", "switch removed before inlined finalizer"),
    Case("function f(){let a=9;switch(2){case 1:let x=3;case 2:while(true){try{throw 1}finally{break}}}let z=4;return a+z}f()", "finalizer while jump inside switch with skipped local"),
    Case("function f(){let a=9,n=0;while(n++<2){try{throw 1}finally{switch(2){case 1:let x=3;case 2:continue}}}let z=4;return a+z}f()", "continue from finalizer past switch with skipped local"),
    Case("function f(){switch(2){case 1:let x=3;case 2:try{throw 1}catch(e){break}}}f()", "switch break from catch with skipped case local"),
    Case("function f(){for(var i=0;i<2;i++){try{throw 1}catch(e){switch(2){case 1:let x=3;case 2:continue}}}}f()", "continue from catch past switch with skipped case local"),
    Case("function f(){switch(2){case 1:let x=3;case 2:try{break}finally{}}}f()", "try/finally break inside switch with skipped case local"),
    Case("var a=9;function f(){try{switch(1){case a:return 1;case 2:let a=1}}catch(e){return e.name}}f()", "switch case test reads predeclared TDZ local"),
    Case("var a=9;function f(){try{switch(1){case typeof a:return 1;case 2:let a=1}}catch(e){return e.name}}f()", "switch case test typeof in TDZ throws ReferenceError"),
    Case("function f(){try{switch(2){case 1:let a=1;case 2:return a}}catch(e){return e.name}}f()", "skipped switch let throws ReferenceError on read"),
    Case("function f(){try{switch(2){case 1:const a=1;case 2:return typeof a}}catch(e){return e.name}}f()", "skipped switch const throws ReferenceError on typeof"),
    Case("var s='';function rhs(){s+='r';return 2}function f(){switch(2){case 1:let x=1;case 2:try{x=rhs()}catch(e){s+=e.name}}}f();s", "switch TDZ simple assign evaluates RHS before throwing"),
    Case("var s='';function rhs(){s+='r';return 2}function f(){switch(2){case 1:let x=1;case 2:try{x+=rhs()}catch(e){s+=e.name}}}f();s", "switch TDZ compound assign throws before RHS"),
    Case("function f(){try{switch(2){case 1:let x=1;case 2:x++}}catch(e){return e.name}}f()", "switch TDZ update throws ReferenceError"),
    Case("function f(){try{switch(1){case 1:let a=a}}catch(e){return e.name}}f()", "switch self-referential let throws ReferenceError"),
    Case("function f(){try{switch(1){case 1:let [a=b,b=1]=[]}}catch(e){return e.name}}f()", "switch array destructuring forward default hits TDZ"),
    Case("function f(){switch(1){case 1:let [a,b=a]=[3];return a+b}}f()", "switch array destructuring earlier element visible in later default"),
    Case("function f(){let r=0;for(let k=1;k>=0;k--){try{switch(k){case 1:let x=10;r+=x;break;case 0:r+=x}}catch(e){r+=100}}return r}f()", "switch re-arms TDZ on every loop entry"),
    Case("function f(){switch(1){case 1:let a=1;case 2:{let a=2;return a}}}f()", "inner block shadows switch case lexical"),
    Case("function f(){const a=1;try{a=2}catch(e){return e.name}}f()", "const simple reassignment throws TypeError"),
    Case("function f(){const a=1;try{a+=2}catch(e){return e.name}}f()", "const compound reassignment throws TypeError"),
    Case("function f(){const a=1;try{a++}catch(e){return e.name}}f()", "const update throws TypeError"),
    Case("var s='';function rhs(){s+='r';return 2}function f(){const a=1;try{a=rhs()}catch(e){s+=e.name}}f();s", "const assignment evaluates RHS before throwing TypeError"),
    Case("function f(){const [a,...r]=[1,2,3];try{r=[]}catch(e){return e.name}}f()", "destructured const rest binding throws TypeError"),
    Case("function f(){try{for(const i=0;i<2;i++){}}catch(e){return e.name}}f()", "for const head update throws TypeError"),
    Case("function f(){let s='';for(let i=0;i<2;i++){const k=i;s+=k;try{if(i===1)k=9}catch(e){s+=e.name}}return s}f()", "loop-body const binding clears on iteration and catches TypeError"),
    Case("function f(){switch(1){case 1:const a=1;try{a=2}catch(e){return e.name}}}f()", "initialized switch const throws TypeError on write"),
    Case("function f(){switch(2){case 1:const a=1;case 2:try{a=2}catch(e){return e.name}}}f()", "uninitialized switch const throws ReferenceError before TypeError"),
    Case("function f(){{const a=1}{let b=2;b=3;return b}}f()", "let slot reusing prior const block slot stays mutable"),
    Case("function f(){switch(2){case 1:function g(){return 1}case 2:function g(){return 2}return g()}}f()", "switch hoists last duplicate case function declaration"),
    Case("function f(){switch(1){case g():return 9;case 2:function g(){return 1}}return 0}f()", "switch hoists case function before case tests"),
    Case("function f(){switch(2){case 1:function g(){return 1}case 2:g=42;return g}}f()", "hoisted switch function binding is mutable"),
    Case("function f(g){switch(2){case 1:function g(){return 1}case 2:break}return g()}f(function(){return 9})", "switch function scope does not clobber outer parameter"),
    Case("switch(1/2){case 1:function g(){return 1}}typeof g", "script switch function stays scoped to switch"),
    Case("switch(2){case 1:function g(){return 1}case 2:g()}", "script switch calls hoisted case function"),
    Case("function f(){let out='';switch(2){case 1:let x=1;case 2:try{break}finally{out+='a';try{out+=x}catch(e){out+=e.name}}}return out}f()", "finally on switch break observes skipped case lexical in TDZ"),
    Case("function f(){let a=9,s='';for(let i=0;i<2;i++){try{switch(i){case 0:let x=10;s+=x;break;case 1:s+='c';continue}s+='.'}finally{s+='f'+i}}return s+':'+a}f()", "for loop switch break and continue preserve outer locals across finally"),
    Case("function f(){let s=0;for(var x of [1,2,3]){try{switch(x){case 1:let a=10;s+=a;continue;case 2:let b=20;s+=b;break;case 3:throw 9}s+=100}catch(e){s+=e;break}finally{s+=1}}return s}f()", "for-of switch case lexicals unwind across catch and finally"),
    Case("function f(){let a=9,s='';while(true){try{try{switch(2){case 1:let x=3;case 2:return 1}}finally{s+='i';switch(2){case 1:let y=7;case 2:break}}}finally{s+='o';break}}let z=4;return s+':'+(a+z)}f()", "nested inlined switch finalizers preserve locals on outer break"),
    Case("var keep={v:11};function f(){for(var i=0;i<25;i++){try{switch(i%3){case 0:let a={x:i};gc();continue;case 1:let b={y:i};gc();break;case 2:function g(){return keep.v}gc();if(i===23)return g()+i}}finally{gc()}}}f()", "GC across repeated switch lexicals, functions, and finalizer unwinds"),
    # Object binding patterns and catch object bindings (Phase 908): original refusal first.
    Case("try{throw {a:1}}catch({a}){a}", "object catch binding"),
    Case("var {a,b}={a:1,b:2};a+b", "var object shorthand"),
    Case("let {a:x,b:y}={a:10,b:20};x+y", "let object renamed"),
    Case("const {a,b}={a:3,b:4};a*b", "const object shorthand"),
    Case("{const {a}={a:1};try{a=2;'ok'}catch(e){e.name}}", "block const object binding immutable"),
    Case("function f(){const {a}={a:1};try{a=2;return 'ok'}catch(e){return e.name}}f()", "function const object binding immutable"),
    Case("var {'a-b':x,0:y,1.5:z}={'a-b':7,0:8,1.5:9};x+y+z", "string and numeric object pattern keys"),
    Case("var {a=5,b=6,c=7,d=8}={a:undefined,b:null,c:0,d:''};String(a)+'/'+b+'/'+c+'/'+d", "object pattern defaults only on undefined"),
    Case("function f(){let {a=5,b=6,c=7,d=8}={a:undefined,b:null,c:0,d:''};return String(a)+'/'+b+'/'+c+'/'+d}f()", "function local object defaults keep slot alignment"),
    Case("function f(){let [a=5,b]=[undefined,7];return a+'/'+b}f()", "function local array default keeps slot alignment"),
    Case("var {a=function(){}}={};a.name", "object default shorthand infers function name"),
    Case("var {a:fn=function(){}}={};fn.name", "object default renamed infers function name"),
    Case("var {['k']:fn=function(){}}={};fn.name", "object default computed key infers function name"),
    Case("var {a=3,b=a+4}={};a+b", "object default observes earlier property binding"),
    Case("var n=0;var {[n++]:a,[n++]:b}=['x','y'];a+b+n", "computed object pattern keys evaluate in source order"),
    Case("var k={toString:function(){return 'p'}};var {[k]:x}={p:42};x", "computed object pattern key converts via toString"),
    Case("var sym=Symbol('s');var o={a:1};o[sym]=99;var {[sym]:x,...r}=o;x+'/'+r.a+'/'+r[sym]", "symbol computed key excluded from object rest"),
    Case("var {a,...r}={a:1,b:2,c:3};a+'/'+r.a+'/'+r.b+'/'+r.c", "object rest copies remaining own properties"),
    Case("var {...c}={x:1,y:2};c.x+c.y", "object rest shallow clone"),
    Case("var o={a:1,b:2};Object.defineProperty(o,'h',{value:9,enumerable:false});var {...r}=o;String(r.a)+'/'+r.h", "object rest skips non-enumerable properties"),
    Case("var proto={a:1,b:2};var o=Object.create(proto);o.own=3;var {a,...r}=o;a+'/'+r.own+'/'+r.hasOwnProperty('a')+'/'+r.hasOwnProperty('b')", "object rest copies own properties only"),
    Case("var {a:{b:[c,...d]=[10,20,30]}={},...e}={a:{b:[4,5,6]},z:7};c+'/'+d.join(',')+'/'+e.z+'/'+e.a", "nested object and array patterns"),
    Case("var [{a},{b:{c}}]=[{a:1},{b:{c:2}}];a+c", "object pattern nested inside array pattern"),
    Case("try{let {}=null;'ok'}catch(e){e.name}", "empty object pattern rejects null"),
    Case("try{let {}=undefined;'ok'}catch(e){e.name}", "empty object pattern rejects undefined"),
    Case("var calls=0;try{let {[calls++]:a}=null}catch(e){e.name+'/'+calls}", "nullish check precedes computed object key"),
    Case("var {length}='hello';var {1:ch,...r}='abc';length+'/'+ch+'/'+r[0]+'/'+r[1]+'/'+r[2]", "string primitive object destructuring and rest"),
    Case("var {toFixed}=42;typeof toFixed", "number primitive object destructuring"),
    Case("var {...r}=true;Object.keys(r).length", "boolean primitive object rest"),
    Case("var {slice}=[10,20];String(slice.call([30,40],1))", "extracted array method keeps unbound this"),
    Case("var {toString}={};toString.call(null)", "extracted Object.prototype.toString keeps unbound this"),
    Case("var a=42;function f(){var {a}={a:1};return a}f()+'/'+a", "function var object binding does not overwrite global"),
    Case("function f(a){var {a,b}={a:3,b:4};return a+','+b}f(8)", "object var redeclares parameter"),
    Case("function f(a){var {b}={b:3};return a+','+b}f(1,2,3)", "extra call args do not shift object pattern local slots"),
    Case("function f(){{var {a,b:[c]}={a:2,b:[3]}}return a+c}f()", "block var object binding hoists to function scope"),
    Case("function f(){let a=1;{let {x,y}={x:2,y:3};let z=4;return a+x+y+z}}f()", "block local object pattern keeps surrounding slot offsets"),
    Case("function g(){gc();return 5}function f(){let {a=g(),b}={b:{v:7}};gc();return a+b.v}f()", "GC roots object destructuring source across default"),
    Case("var s='';var o={};Object.defineProperty(o,'a',{get:function(){s+='g';let {x,...ir}={x:1,y:2};return ir.y},enumerable:true});Object.defineProperty(o,'b',{get:function(){gc();s+='b';return 3},enumerable:true});var {a,...r}=o;s+'/'+a+'/'+r.b+'/'+r.hasOwnProperty('a')", "getter runs nested destructuring and GC during rest"),
    Case("var s='';var o={};Object.defineProperty(o,'a',{get:function(){s+='g';throw 'boom'}});function d(){s+='d';return 1}try{var {a=d()}=o}catch(e){s+=e}s", "throwing getter skips object default"),
    Case("function f(){try{switch(1){case 1:let {a=b,b}={b:2};return a}}catch(e){return e.name}}f()", "switch TDZ in object destructuring default"),
    Case("function f(){try{switch(2){case 1:let {a,b}={a:1,b:2};case 2:return a}}catch(e){return e.name}}f()", "skipped switch object binding stays in TDZ"),
    Case("function f(){switch(1){case 1:let {a=1,b=a+2}={};return a+b}}f()", "switch object pattern earlier property visible in later default"),
    Case("var a=7,s='';try{throw {a:3,b:4}}catch({a,b:c}){s=a+'/'+c}s+'/'+a", "catch object binding restores outer global"),
    Case("function f(){let a=9,s='';try{throw {a:3,b:4}}catch({a,b}){let x=5;s=a+b+x}let z=6;return s+'/'+a+'/'+z}f()", "catch object binding restores local scopes"),
    Case("var s='';try{try{throw null}catch({a}){s+='bad'}}catch(e){s+=e.name}s", "null thrown to catch object pattern throws TypeError"),
    Case("var s='';try{throw {a:1}}catch({}){s='ok'}s", "empty catch object pattern"),
    Case("try{throw {a:1,b:2,c:3}}catch({a,...r}){a+'/'+r.b+'/'+r.c+'/'+r.hasOwnProperty('a')}", "catch object pattern with rest"),
    Case("try{throw {a:[10,{b:20}]}}catch({a:[x,{b:y}]}){x+y}", "catch nested object and array pattern"),
    Case("var s='';try{throw {a:1}}catch({a}){{let a=3;s+=a}s+='/'+a}s", "catch object pattern literal block shadow"),
    Case("function f(){let a={v:9};try{throw {b:{v:3}}}catch({b}){gc();return a.v+b.v}}f()", "catch object pattern roots binding across GC"),
    Case("var s='';function f(){try{throw {a:3}}catch({a}){return a}finally{s+='f'}}f()+'/'+s", "catch object pattern return with finally"),
    Case("function inner(){let {x=(function(){throw 'I'})()}={}}function f(){try{let {a=inner()}={}}catch(e){let {c}={c:3};return e+':'+c}}f()", "abrupt nested object pattern unwinds call_compiled state"),
    # Phase 936: block, function-body, for-head, and catch-parameter lexical TDZ + function hoisting.
    Case("try{throw [1]}catch([a]){{const a=a;a}}", "const self reference"),
    Case("try{throw [1]}catch([a]){{a;const a=3;a}}", "const pre-read"),
    Case("try{throw [1]}catch([a]){{const a=String(3);a}}", "const plain expression source"),
    Case("try{throw [1]}catch([a]){{const [a]=[a];a}}", "const array self reference"),
    Case("try{throw [1]}catch([a]){{const [,a=a]=[3];a}}", "const elision default"),
    Case("try{throw [1]}catch([a]){{const [...a]=[a];a}}", "const rest self reference"),
    Case("try{throw [1]}catch([a]){{const [a,b]=[3,4];a}}", "const multiple targets"),
    Case("try{throw [1]}catch([a]){{const [[a]]=[[3]];a}}", "const nested binding"),
    Case("try{throw [1]}catch([a]){{const a=3,b=4;a}}", "const multiple declarations"),
    Case("try{throw [1]}catch([a]){switch(2){case 1:let x=3;case 2:{const a=3;a}}}", "const shadow inside switch"),
    Case("try{throw [1]}catch([a]){{const [...a]=String(3);a}}", "const rest source expression"),
    Case("try{throw [1]}catch([a]){{let [...a]=[a];a}}", "rest reads shadow before init"),
    Case("try{throw [1]}catch([a]){{let [,...a]=[3,a];a}}", "elided rest reads shadow"),
    Case("try{throw [1]}catch([a]){{let [...a]=String(3);a}}", "rest nonliteral source"),
    Case("try{throw [1]}catch([a]){{let [b,...a]=[3,4];a}}", "rest multiple names"),
    Case("try{throw [1]}catch([a]){{let [...[a]]=[3];a}}", "rest nested target"),
    Case("try{throw [1]}catch([a]){{a;let [...a]=[3];a}}", "read before rest binding"),
    Case("try{throw [1]}catch([a]){{let [...a]=[3],b=4;a}}", "rest multiple declarators"),
    Case("try{throw [1]}catch([a]){{let [,a=a]=[3];a}}", "elision default"),
    Case("try{throw [1]}catch([a]){{let [,a]=[3,a];a}}", "elision nonliteral"),
    Case("try{throw [1]}catch([a]){{let [,a,b]=[3,4,5];a}}", "elision two names"),
    Case("try{throw [1]}catch([a]){{let [,[a]]=[3,[4]];a}}", "elision nested pattern"),
    Case("try{throw [1]}catch([a]){{a;let [,a]=[3,4];a}}", "read before elision binding"),
    Case("try{throw [1]}catch([a]){switch(2){case 1:let x=3;case 2:{let [,a]=[3,4];a}}}", "elision active switch"),
    Case("try{throw [1]}catch([a]){{let [a]=[a];a}}", "self-reference in initializer"),
    Case("try{throw [1]}catch([a]){{let [a=a]=[];a}}", "array binding default and TDZ"),
    Case("try{throw [1]}catch([a]){{let [a]=[String(3)];a}}", "side effect in source array"),
    Case("try{throw [1]}catch([a]){{let [[a]]=[[3]];a}}", "nested binding"),
    Case("try{throw [1]}catch([a]){{let [a,b]=[3,4];a}}", "multiple bindings"),
    Case("try{throw [1]}catch([a]){{a;let [a]=[3];a}}", "read before binding"),
    Case("try{throw [1]}catch([a]){switch(2){case 1:let x=3;case 2:{let [a]=[3];a}}}", "active switch"),
    Case("try{throw [1]}catch([a]){{a;let a=3}}", "read before declaration"),
    Case("try{throw [1]}catch([a]){{let a=a;a}}", "self-referential initializer"),
    Case("try{throw [1]}catch([a]){{let a=String(3);a}}", "side-effectful initializer"),
    Case("try{throw [1]}catch([a]){{let a=3,b=4;a}}", "multiple declarators"),
    Case("try{throw [1]}catch([a]){switch(2){case 1:let x=3;case 2:{let a=3;a}}}", "declaration in active switch"),
    Case("switch(2){case 1:let x=3;case 2:try{throw [1]}catch([a]){{let a=3;a}}}", "switch enclosing catch"),
    Case("try{throw [1]}catch([a]){for(let a=3;a<4;a++){}}", "shadow after direct loop initializer"),
    Case("try{throw []}catch([a=1]){a}", "catch array default and TDZ"),
    Case("try{throw [[]]}catch([[a=1]]){a}", "nested catch array default"),
    Case("try{throw {}}catch({a=1}){a}", "catch object default and TDZ"),
    Case("try{throw {a:1}}catch({['a']:a}){a}", "catch object computed key and TDZ"),
    Case("try{throw {a:1}}catch({a}){{let {a}={a:2};a}}", "object destructuring shadow inside catch"),
    # Additional Phase 936 witnesses for block, function-body, for-head, script function hoisting, and catch TDZ.
    Case("var a=1;{try{a}catch(e){e.name};let a=2}", "block TDZ shadows global var"),
    Case("var a=1;{let a=a}", "block TDZ self-referential let throws ReferenceError"),
    Case("var s='';function rhs(){s+='r';return 2}{try{x=rhs()}catch(e){s+=e.name}let x=1}s", "block TDZ simple assign evaluates RHS before throwing"),
    Case("var s='';function rhs(){s+='r';return 2}{try{x+=rhs()}catch(e){s+=e.name}let x=1}s", "block TDZ compound assign throws before RHS"),
    Case("try{{let a=1;{typeof a;let a=2}}}catch(e){e.name}", "block TDZ typeof throws ReferenceError"),
    Case("function f(){var s='';for(let i=0;i<2;i++){try{if(i===1){s+=typeof a;continue}}catch(e){s+=e.name}const a=i+1;s+=a}return s}f()", "block TDZ re-arms on every loop entry across continue"),
    Case("var a=9;function f(){try{return typeof a}catch(e){return e.name}let a=1}f()", "function body lexical TDZ shadows global"),
    Case("function f(){try{a=1}catch(e){return e.name}const a=2}f()", "function body uninitialized const throws ReferenceError before TypeError"),
    Case("{var r=typeof g;function g(){return 1}function g(){return 2}r+':'+g()}", "block hoists duplicate function declarations"),
    Case("function f(){let g=9;{var r=typeof g;function g(){return 1}r=r+':'+g()}return r+':'+g}f()", "block hoisted function shadows outer let without overwriting it"),
    Case("function f(g){var r=typeof g;function g(){return 1}return r+':'+g()}f(42)", "function body hoists function over parameter"),
    Case("function f(){var g=9;function g(){return 1}return g}f()", "function var assignment overwrites hoisted function"),
    Case("function f(){function g(){return 1}var g;return typeof g}f()", "empty var does not overwrite hoisted function"),
    Case("var r=typeof g;function g(){return 1}r", "script hoists top-level function declaration"),
    Case("var g=9;function g(){return 1}typeof g", "script var assignment overwrites hoisted function"),
    Case("1;function g(){return 1}", "script completion preserved across hoisted function"),
    Case("var j=9;try{for(let i=j,j=1;false;){}}catch(e){e.name}", "for head TDZ prevents outer leak"),
    Case("var i=9;try{for(let i=i;false;){}}catch(e){e.name}", "for head self-referential TDZ throws ReferenceError"),
    Case("var a=9;try{throw []}catch([a=a]){a}", "catch array self-referential default hits TDZ"),
    Case("try{throw []}catch([a=b,b=1]){a}", "catch array forward default hits TDZ"),
    Case("try{throw [1,undefined]}catch([a,b=a+2]){b}", "catch array earlier element visible in later default"),
    Case("try{throw {}}catch({[a]:b,a=1}){b}", "catch object computed key hits TDZ before binding"),
    Case("try{throw {k:5}}catch({a='k',[a]:b}){b}", "catch object earlier default visible in later computed key"),
    Case("var x=1;try{throw []}catch([a=x]){let x=2;a}", "catch parameter default sees outer scope rather than catch body"),
    Case("try{throw [2]}catch([a]){{let {[a]:a}={2:9};a}}", "nested block computed key hits own TDZ before catch binding"),
    Case("var s='';var it={};it[Symbol.iterator]=function(){return {next:function(){s+='n';return {value:undefined,done:false}},return:function(){s+='r';return {}}}};try{try{throw it}catch([a=b,b]){s+='body'}}catch(e){s+=':'+e.name}s", "abrupt catch TDZ closes iterator quietly"),
    Case("var k=function(){throw 'K'};try{throw null}catch({[k()]:a}){'bad'}", "nullish catch throws TypeError before computed key"),
    Case("function g(){gc();return 5}try{throw [undefined,undefined]}catch([a=g(),b=a+2]){a+':'+b}", "GC across catch default keeps catch slots aligned"),
    # Phase 958: Annex B.3.3 sloppy block/switch/if function hoisting and
    # non-capturing (shadowed / top-level) nested functions.
    Case("{ function g() { return 1; } } typeof g", "sloppy block function visible after block"),
    Case("{ function g() { return 1; } } g()", "sloppy block function callable after block"),
    Case("var b = typeof g; { function g() { return 1; } } b + ':' + g()", "sloppy block function initialized to undefined before block"),
    Case("if (false) { function g() { return 1; } } typeof g + ':' + g", "skipped block function leaves outer var undefined"),
    Case("if (true) function g() { return 1; } g()", "Annex B.3.4 if-arm function declaration executes and hoists"),
    Case("if (false) function g() { return 1; } else function g() { return 2; } g()", "Annex B.3.4 else-arm function declaration executes and hoists"),
    Case("if (false) function g() { return 1; } typeof g + ':' + g", "Annex B.3.4 untaken if-arm leaves var undefined"),
    Case("let g = 1; if (true) function g() { return 2; } g", "Annex B.3.4 if-arm function does not clash with outer let"),
    Case("function h() { var b = g; { function g() { return 9; } } return typeof b + ':' + g(); } h()", "sloppy block function inside function initializes undefined then updates"),
    Case("function h(g) { { function g() { return 2; } } return g; } h(1)", "block function skips hoisting when parameter shares name"),
    Case("switch (1) { case 1: function g() { return 4; } } g()", "switch case function hoists when clause runs"),
    Case("switch (2) { case 1: function g() { return 4; } } typeof g + ':' + g", "switch case function stays undefined when clause skipped"),
    Case("'use strict'; { function g() { return 1; } } typeof g", "strict block function does not hoist"),
    Case("let g = 10; { function g() { return 20; } } g", "block function skips hoisting when script let shares name"),
    Case("var f = 1; { f = 2; function f() { return 3; } } f", "block function copies current block binding value on evaluation"),
    Case("var f = 1; { function f() { return 2; } f = 3; } typeof f + ':' + f()", "later mutation of block binding leaves hoisted var untouched"),
    Case("function o() { { function f() { return 1; } { function f() { return 2; } } } return f(); } o()", "nested block function skips hoisting when outer block declares same name"),
    Case("function o() { let x = 1; function f() { var x = 2; return x; } return f() + ':' + x; } o()", "inner var shadowing outer let does not capture"),
    Case("function o() { let x = 1; function f(x) { return x; } return f(2) + ':' + x; } o()", "inner parameter shadowing outer let does not capture"),
    Case("function fact(n) { return n <= 1 ? 1 : n * fact(n - 1); } fact(4)", "top-level script recursion stays on VM"),
    # Phase 1312: closures over enclosing local bindings and named function
    # expression self-references now execute on the VM via upvalue cells.
    Case("{ function f() { return x; } let x = 1; f() }", "block function reading block let"),
    Case("{ var f = function () { return x; }; let x = 2; f() }", "function expression reading block let"),
    Case("{ let f = () => x; let x = 3; f() }", "arrow function reading block let"),
    Case("{ let x = 1; var f = () => { x++; return x; }; f(); f() }", "arrow function updating block let"),
    Case("function f() { let x = 1; function g() { return x; } x = 7; return g(); } f()", "nested function reading enclosing function let"),
    Case("{ let x = 1; function f() { return typeof x; } f() }", "typeof on enclosing block let"),
    Case("{ let x = 1; function f() { x = 9; } f(); x }", "assignment to enclosing block let"),
    Case("{ let x = 1; function f() { x += 2; } f(); x }", "compound assignment to enclosing block let"),
    Case("{ let x = 1; function f() { for (x of [4, 5]) {} } f(); x }", "for-of assignment to enclosing block let"),
    Case("{ const x = 5; function f() { return x; } f() }", "block function reading block const"),
    Case("function f(a) { function g() { return a; } return g(); } f(4)", "nested function reading enclosing parameter"),
    Case("function f() { var a = 4; function g() { return a; } return g(); } f()", "nested function reading enclosing function var"),
    Case("function f() { let x = 1; function g() { function h() { return x; } return h(); } return g(); } f()", "multi-level closure reading outer let"),
    Case("{ function f() { return g(); } function g() { return 42; } f() }", "sibling hoisted block function capture"),
    Case("{ function f() { return typeof f; } f() }", "self-referencing block function"),
    Case("function o() { function f() { return g(); } function g() { return 42; } return f(); } o()", "sibling hoisted inner function capture"),
    Case("switch (1) { case 1: let x = 9; function f() { return x; } f(); }", "function reading switch-scope let"),
    Case("var f = function self(n) { return n <= 1 ? 1 : n * self(n - 1); }; f(4)", "named function expression self-reference"),
    # Phase 1369: script-level break/continue across try/catch/finally keep
    # ECMA-262 §14.15.3 completion values (saving m_completion_slot across
    # inlined finalizers and clearing it before exception-handler finalizers).
    Case("while(true){try{1}finally{break}}", "script finalizer jump with expression completion"),
    Case("while(true){try{1;throw 2}catch(e){break}}", "script catch jump with expression completion"),
    Case("while(true){try{1;try{break}finally{}}catch(e){}}", "script live-handler jump with expression completion"),
    Case("while(true){1;try{2;break}finally{3}}", "script try break preserves completion across normal finalizer"),
    Case("while(true){1;try{2;break}finally{}}", "script try break preserves completion across empty finalizer"),
    Case("while(true){1;try{break}finally{3}}", "script empty try break stays undefined across normal finalizer"),
    Case("while(true){1;try{2}finally{3;break}}", "script normal finalizer expression break overrides try"),
    Case("while(true){1;try{2;throw 9}finally{3;break}}", "script exception finalizer expression break overrides throw"),
    Case("while(true){1;try{2;throw 9}finally{break}}", "script exception finalizer empty break clears try completion"),
    Case("while(true){1;try{2;throw 9}catch(e){3;break}}", "script catch expression break preserves catch value"),
    Case("while(true){1;try{2;throw 9}catch(e){3;break}finally{4}}", "script catch break preserves completion across finalizer"),
    Case("while(true){1;try{2;throw 9}catch(e){break}finally{4}}", "script catch empty break stays undefined across finalizer"),
    Case("while(true){try{1;try{2;break}finally{3}}catch(e){4}}", "script nested try break unwinds inner finalizer and outer catch"),
    Case("while(true){try{1;try{2;break}finally{3}}finally{4}}", "script nested try break preserves value across two finalizers"),
    Case("while(true){try{1;try{2;break}finally{3;break}}finally{4}}", "script inner finalizer break overrides try and survives outer finalizer"),
    Case("while(true){try{1;try{2;break}finally{break}}finally{4}}", "script inner finalizer empty break stays undefined across outer finalizer"),
    Case("while(true){try{try{try{5;break}finally{6}}finally{7}}finally{8}}", "script three-level nested finalizer break"),
    Case("var i=0;while(i<1){i++;7;try{2;continue}finally{3}}", "script while continue preserves try value across finalizer"),
    Case("var i=0;while(i<1){i++;7;try{continue}finally{3}}", "script while empty continue stays undefined across finalizer"),
    Case("var i=0;while(i<1){i++;7;try{2}finally{3;continue}}", "script while normal finalizer continue overrides try"),
    Case("var i=0;while(i<1){i++;7;try{2}finally{continue}}", "script while normal finalizer empty continue clears try"),
    Case("var i=0;while(i<2){i++;try{1;if(i===1){2;continue}3;break}finally{9}}", "script while continue then break across finalizer"),
    Case("var i=0;while(i<2){i++;try{10}finally{if(i===1){20;continue}30;break}}", "script while finalizer conditional continue then break"),
    Case("var i=0;do{i++;1;try{2;continue}finally{3}}while(i<1)", "script do-while continue preserves try value across finalizer"),
    Case("var i=0;do{i++;1;try{2}finally{3;continue}}while(i<1)", "script do-while finalizer continue overrides try"),
    Case("for(var i=0;i<1;i++){1;try{2;continue}finally{3}}", "script for continue preserves try value across finalizer"),
    Case("for(var i=0;i<1;i++){1;try{2;break}finally{3}}", "script for break preserves try value across finalizer"),
    Case("for(var x of [1]){10;try{20;break}finally{30}}", "script for-of break preserves try value across finalizer"),
    Case("for(var x of [1]){10;try{20;continue}finally{30}}", "script for-of continue preserves try value across finalizer"),
    Case("switch(1){case 1:7;try{2;break}finally{3}}", "script switch break preserves try value across finalizer"),
    Case("switch(1){case 1:7;try{2}finally{3;break}}", "script switch finalizer break overrides try"),
    Case("switch(1){case 1:7;try{1;throw 2}catch(e){3;break}finally{4}}", "script switch catch break preserves value across finalizer"),
    Case("var i=0;while(i<1){i++;switch(1){case 1:try{2;break}finally{3;continue}}}", "script switch break redirected by finalizer continue"),
    Case("var r=null;while(true){try{r={v:7};break}finally{let t={v:2};gc();({v:9})}}r.v", "script break with gc inside finalizer keeps outer binding"),
    Case("while(true){try{1;throw [7]}catch([a]){a;break}finally{9}}", "script array destructuring catch break across finalizer"),
    Case("while(true){try{1;throw {a:8}}catch({a}){a;break}finally{9}}", "script object destructuring catch break across finalizer"),
    Case("while(true){try{1;throw 2}catch(e){try{3;break}finally{4}}}", "script nested try break inside catch arm"),
    Case("while(true){try{1;throw 2}catch(e){try{3}finally{4;break}}}", "script nested finalizer break inside catch arm"),
    Case("while(true){try{1;throw 2}catch(e){try{3}finally{break}}}", "script nested finalizer empty break inside catch arm"),
    # Phase 1410: functions and closures inside catch and finally.
    Case("try{throw 3}catch(e){function f(){return e}f()}", "function in catch captures its binding"),
    Case("try{throw {a:1}}catch({a}){function f(){return a}f()}", "function in object catch captures its binding"),
    Case("try{}finally{let x=2;var f=function(){return x};f()}", "closure inside finalizer"),
    Case("try{throw [5,6]}catch([a,b]){function f(){return a+b}f()}", "function in array catch captures bindings"),
    Case("try{throw [5]}catch([a,b=9]){function f(){return a+b}f()}", "function in array catch with default"),
    Case("try{throw {a:1}}catch({a,b=2}){function f(){return a*10+b}f()}", "function in object catch with default"),
    Case("var g;try{throw 7}catch(e){g=function(){return e}}g()", "closure escaping catch binding"),
    Case("var g;try{throw {a:11}}catch({a}){g=function(){return a}}g()", "closure escaping object catch binding"),
    Case("var g;try{throw [12]}catch([a]){g=function(){return a}}g()", "closure escaping array catch binding"),
    Case("var r,w;try{throw 1}catch(e){r=function(){return e};w=function(v){e=v};w(9)}r()", "shared catch upvalue mutation"),
    Case("var r,w;try{throw 1}catch(e){r=function(){return e};w=function(v){e=v}}w(15);r()", "closed catch upvalue mutation"),
    Case("var g;try{try{throw 42}catch(e){g=function(){return e};throw 'x'}}catch(z){}g()", "catch closure closed on throw unwind"),
    Case("var g;try{try{throw {v:9}}catch({v}){g=function(){return v};throw 'x'}}catch(z){}g()", "object catch closure closed on throw unwind"),
    Case("function h(){try{throw 22}catch(e){return function(){return e}}}h()()", "catch closure returned"),
    Case("function h(){try{throw {k:23}}catch({k}){return function(){return k}}}h()()", "object catch closure returned"),
    Case("var g;while(true){try{throw 31}catch(e){g=function(){return e};break}}g()", "catch closure closed on break"),
    Case("var arr=[];for(var i=0;i<3;i++){try{throw i}catch(e){arr.push(function(){return e});continue}}arr[0]()*100+arr[1]()*10+arr[2]()", "catch closure closed on continue"),
    Case("var g;try{throw 5}catch(e){g=function(){return e};e=6}finally{g()}", "catch closure read in finally"),
    Case("var g;try{}finally{let x=3;g=function(){return x}}g()", "finalizer lexical closure escaping"),
    Case("var g;try{try{throw 'boom'}finally{let x=5;g=function(){return x}}}catch(z){g()}", "finalizer closure on exception path"),
    Case("var g;function h(){try{return 99}finally{let x=7;g=function(){return x}}}h()+g()", "finalizer closure on return path"),
    Case("var g;{let x=1;while(true){try{break}finally{g=function(){return x}}}x=88}g()", "inlined finalizer break preserves outer is_captured"),
    Case("var g;{let x=1;for(var i=0;i<1;i++){try{continue}finally{g=function(){return x}}}x=99}g()", "inlined finalizer continue preserves outer is_captured"),
    Case("var g;function h(){{let x=1;try{return 0}finally{g=function(){return x}}}}h();gc();g()", "inlined finalizer return preserves outer is_captured"),
    Case("var g;{let x={v:7};switch(1){case 1:try{break}finally{g=function(){let t={v:2};gc();return x.v}}}}gc();g()", "inlined finalizer switch break keeps gc-rooted outer object"),
    Case("var arr=[];for(var i=0;i<2;i++){let y=i+10;try{if(i===0)continue;break}finally{arr.push(function(){return y})}}arr[0]()*100+arr[1]()", "inlined finalizer captures loop body local"),
    Case("var arr=[];for(var i=0;i<3;i++){try{}finally{let z=i+5;arr.push(function(){return z})}}arr[0]()*100+arr[1]()*10+arr[2]()", "fresh closed cell per finalizer iteration"),
    Case("var g;try{try{throw 10}catch(e){try{throw 20}finally{g=function(){return e}}}}catch(z){}g()", "inner finalizer captures outer catch binding"),
    Case("var g;try{throw 1}catch(e){g=function(){return x};try{g()}catch(err){var bad=err.name};let x=3}bad+','+g()", "tdz inside catch closure"),
    Case("var g;try{}finally{g=function(){return x};try{g()}catch(err){var bad=err.name};let x=4}bad+','+g()", "tdz inside finalizer closure"),
    Case("var g;try{throw {v:7}}catch(e){g=function(){let t={v:2};gc();return e.v}}gc();g()", "gc-rooted closed object from catch"),
    Case("var g;try{}finally{let o={v:9};g=function(){let t={v:2};gc();return o.v}}gc();g()", "gc-rooted closed object from finalizer"),
    Case("try{throw 3}catch(e){function f(){return e}}f()", "annex b function hoisted from catch"),
    Case("function h(){try{throw 8}catch(e){function f(){return e}}return f()}h()", "annex b function hoisted from catch inside function"),
    Case("var g1,g2;{let x=5;while(true){try{throw 1}catch(e){g1=function(){return x+e};break}finally{g2=function(){return x}}}x=50}gc();g1()*100+g2()", "catch and finally share outer captured binding across break"),
    Case("var g;try{throw {a:1,b:2,c:3}}catch({a,...r}){g=function(){return a+r.b+r.c}}g()", "object rest destructuring catch captured by closure"),
    Case("var r;try{throw 5}catch(n){r=(function fact(k){return k<=1?1:k*fact(k-1)})(n)}r", "named function expression self recursion in catch"),
    Case("var r;try{}finally{r=(function fact(k){fact=999;return k<=1?1:k*fact(k-1)})(4)}r", "named function expression sloppy write in finalizer"),
    # Phase 1429: array literal holes and spread (`OpArrayPush`, `OpArrayHole`,
    # `OpArraySpread`). Former REFUSES entry:
    Case("try{throw [1]}catch([a]){{let [...a]=[...[3]];a}}", "rest spread source"),
    Case("let a=[,];[a.length,a.hasOwnProperty(0),a[0]===undefined].join(',')", "single leading hole"),
    Case("let a=[,,];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1)].join(',')", "two holes"),
    Case("let a=[1,,3];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a[0],a[1],a[2]].join(',')", "middle hole"),
    Case("let a=[1,,3,];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3)].join(',')", "trailing comma does not add hole"),
    Case("let a=[1,,3,,];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3)].join(',')", "double trailing comma adds hole"),
    Case("let a=[,1,,2,];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3),Object.keys(a).join('|')].join(',')", "leading middle trailing holes"),
    Case("let a=[1,undefined,,4];[a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3)].join(',')", "undefined distinct from hole"),
    Case("JSON.stringify([1,,3,,])", "json stringify array holes"),
    Case("let a=[1,,3].map(function(x){return x*2});[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a[0],a[2]].join(',')", "map preserves holes"),
    Case("let a=[...[,1,,2,]];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3),a.join('|')].join(',')", "spread fills holes with undefined"),
    Case("let a=[...[1,2],,4];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3)].join(',')", "hole after spread"),
    Case("let a=[,,...[1,2],,,...[3],,];[a.length,Object.keys(a).join('|'),a.join(':')].join(',')", "holes before between after spreads"),
    Case("let log=[];function p(v){log.push(v);return v}function s(v,r){log.push(v);return r}let a=[p(1),...s(2,[3,4]),p(5),,p(6)];a.join(',')+'|'+log.join(',')", "array spread evaluation order"),
    Case("[...'abc'].join(',')", "spread string"),
    Case("[...'a\\u{1F600}b'].length", "spread surrogate pair string"),
    Case("[...[...[1,,2]],,...[3]].length", "nested array spread with holes"),
    Case("let it={};it[Symbol.iterator]=function(){let i=0;return {next:function(){return i<4?{value:i++,done:false}:{done:true}}}};[...it].join(',')", "spread custom iterable"),
    Case("let it={};it[Symbol.iterator]=function(){let i=0;return {next:function(){if(i===2)throw 'boom';return {value:i++,done:false}}}};let r='ok';try{[1,...it,9]}catch(e){r='caught:'+e}r", "spread custom iterable throws mid-way"),
    Case("let o={};Object.defineProperty(o,Symbol.iterator,{get:function(){throw 'bad'}});try{[...o];'ok'}catch(e){'caught:'+e}", "spread iterator getter throws"),
    Case("let it={};it[Symbol.iterator]=function(){return {next:function(){return 42}}};try{[...it];'ok'}catch(e){e.name}", "spread next returns non-object"),
    Case("try{[...null];'ok'}catch(e){e.name}", "spread null throws TypeError"),
    Case("try{[...undefined];'ok'}catch(e){e.name}", "spread undefined throws TypeError"),
    Case("try{[...42];'ok'}catch(e){e.name}", "spread number throws TypeError"),
    Case("try{[...{}];'ok'}catch(e){e.name}", "spread plain object throws TypeError"),
    Case("let log=[];function boom(){log.push('boom');throw 'E'}let r='ok';try{let a=[...[1,2],boom(),3]}catch(e){r='caught:'+e}finally{log.push('fin')}r+'|'+log.join(',')", "element throwing after spread unwinds"),
    # Phase 1519: VM delete, in, instanceof, optional chaining, spread calls/new,
    # rich object literals (computed keys, methods, accessors, __proto__), and
    # global property/const parity.
    Case("var o = {a: 1, b: 2}; [delete o.a, 'a' in o, o.b].join(',')", "delete dotted property"),
    Case("var o = {a: 1}; [delete o['a'], 'a' in o, delete o.missing].join(',')", "delete computed and missing property"),
    Case("var a = [10, 20, 30]; [delete a[1], 1 in a, a.length, a.join(',')].join('|')", "delete array index leaves hole"),
    Case("'use strict'; var o = {}; Object.defineProperty(o, 'x', {value: 1, configurable: false}); try { delete o.x; } catch(e){ e.name + ':' + e.message }", "strict delete non-configurable throws TypeError"),
    Case("'use strict'; try { delete 'abc'[0]; } catch(e){ e.name }", "strict delete string index throws TypeError"),
    Case("'use strict'; var p = new Proxy({}, { deleteProperty: function(){ return false; } }); try { delete p.x; } catch(e){ e.name + ':' + e.message }", "strict proxy deleteProperty false throws TypeError"),
    Case("var p = new Proxy({x:1}, { deleteProperty: function(t,k){ delete t[k]; return false; } }); delete p.x + ',' + ('x' in p)", "sloppy proxy deleteProperty false returns false"),
    Case("var log = ''; try { delete null[(log += 'e', {toString:function(){log += 'k'; return 'a'}})]; } catch(e){ log + ':' + e.name }", "delete nullish computed evaluates expr without ToPropertyKey"),
    Case("var v = 1; function f() {} u = 2; globalThis.g = 3; [delete v, typeof v, delete f, typeof f, delete u, typeof u, delete g, typeof g, delete this.u, delete this.v].join(',')", "delete global bindings vs global properties"),
    Case("q = 7; [delete globalThis.q, typeof q, delete undefined, delete NaN, delete Infinity, delete Math, typeof Math].join(',')", "delete globalThis own property and builtins"),
    Case("let lex = 1; [delete lex, typeof lex, delete notDeclared99].join(',')", "delete global lexical vs undeclared identifier"),
    Case("(() => { var loc = 1; let l2 = 2; function inner(){ return l2; } return [delete loc, delete l2, delete this, delete 42, delete (0, loc)].join(','); })()", "delete local upvalue this and non-reference"),
    Case("(() => { 'use strict'; return delete this; })()", "strict delete this returns true"),
    Case("var o = {a:1}; var a = null; [delete a?.b.c, delete (o?.a), 'a' in o, delete f?.()].join(',')", "delete optional chain and parenthesized optional chain"),
    Case("var a = null; try { delete (a?.b).c; } catch(e){ e.name }", "delete outside parens after optional chain throws TypeError"),
    Case("var log = ''; ({toString:function(){log+='k';return 'a'}} in (log+='r', {a:1})) + ':' + log", "in evaluates RHS before ToPropertyKey on LHS"),
    Case("var log = ''; try { ({toString:function(){log+='k';return 'a'}}) in 42 } catch(e){ log + ':' + e.name }", "in primitive RHS throws TypeError before ToPropertyKey"),
    Case("[0 in [,], 1 in [,2], 'toString' in {}, Symbol.iterator in []].join(',')", "in sparse array holes inherited key and symbol"),
    Case("var p = new Proxy({}, { has: function(t, k){ return k === 'magic'; } }); ['magic' in p, 'nope' in p].join(',')", "in triggers Proxy has trap"),
    Case("function F(){} var f = new F(); var P = { [Symbol.hasInstance]: function(v){ return v === 1; } }; [f instanceof F, 1 instanceof P, 2 instanceof P, 1 instanceof Number].join(',')", "instanceof prototype chain and Symbol.hasInstance"),
    Case("function F(){} var B = F.bind({}); [new B() instanceof F, new F() instanceof B].join(',')", "instanceof delegates through bound constructor"),
    Case("try { ({}) instanceof 123 } catch(e){ e.name }", "instanceof non-object RHS throws TypeError"),
    Case("try { ({}) instanceof ({}) } catch(e){ e.name }", "instanceof non-callable RHS throws TypeError"),
    Case("var a = null, u = undefined; [a?.b, u?.[(() => { throw 'boom'; })()], a?.(1, (() => { throw 'boom'; })()), a?.b.c(1)].map(String).join(',')", "optional chain short circuits skip key and args"),
    Case("var o = { b: null }; try { o?.b.c } catch(e){ e.name }", "non-optional member after optional still throws on null"),
    Case("var o = { x: 42, m: function(a){ 'use strict'; return this ? this.x + a : 'undef'; } }; [o?.m(1), o.m?.(2), o['m']?.(3), o?.['m'](4), (o?.m)(5), (o?.missing)?.(6)].map(String).join(',')", "optional call receiver preservation"),
    Case("var log = ''; var o = { get m(){ log += 'g'; return null; } }; [String(o.m?.((log += 'a', 1))), log].join(',')", "optional call getter returning nullish skips args"),
    Case("var log = ''; var o = { m: 123 }; try { o.m?.((log += 'a', 1)); } catch(e){ log + ':' + e.name }", "optional call non-nullish non-callable runs args then throws"),
    Case("var o = { b: { c: 7 } }; var a = null; [String((a?.b)?.c), String((o?.b)?.c), (() => { try { return (a?.b).c; } catch(e){ return e.name; } })()].join(',')", "nested and grouped optional chains"),
    Case("typeof (null?.x) + ',' + `${undefined?.y}`", "optional chain inside typeof and template literal"),
    Case("function sum(a, b, c, d){ return a + b + c + d; } sum(1, ...[2, 3], 4)", "call with spread arguments"),
    Case("var big = []; for (var i = 0; i < 300; i++) big.push(i); (function(a, b){ return a + ',' + b; })(...big)", "call spread past 255 arguments"),
    Case("var o = { x: 10, m: function(a, b, c){ return this.x + a + b + (c || 0); } }; [o.m(...[1, 2]), o['m'](...[3, 4, 5]), o.m?.(...[6, 7]), (null)?.m(...[(() => { throw 'boom'; })()])].map(String).join(',')", "method and optional spread calls"),
    Case("function Box(a, b, c){ this.sum = a + b + c; } var b = new Box(1, ...[20, 300]); var o = { C: Box }; [b.sum, new o.C(...[4, 5, 6]).sum].join(',')", "new constructor with spread arguments"),
    Case("var it = { [Symbol.iterator]: function(){ var i = 0; return { next: function(){ return i < 2 ? { value: 10 + i++, done: false } : { done: true }; } }; } }; (function(a, b){ return a + ',' + b; })(...it)", "spread call custom iterator"),
    Case("var log = ''; var f = 123; try { f(...(log += 's', [1])); } catch(e){ log + ':' + e.name }", "spread call evaluates arguments before callable check"),
    Case("try { (function(){})(...42); } catch(e){ e.name }", "spread call non-iterable throws TypeError"),
    Case("function f(a, b, c){ return String(a) + ',' + String(b) + ',' + String(c); } f(...[1, , 3])", "spread call sparse array passes undefined for hole"),
    Case("function F(a, b){ gc(); this.v = a + b; } var it = { [Symbol.iterator]: function(){ var i = 0; return { next: function(){ gc(); return i < 2 ? { value: 10 + i++, done: false } : { done: true }; } }; } }; new F(...it).v", "gc inside spread constructor iterator and body"),
    Case("var log = ''; var o = { [{toString:function(){log+='k';return 'a'}}]: (log+='v', 10), ['b' + 1]: 20 }; [o.a, o.b1, log].join(',')", "computed object keys convert before value evaluation"),
    Case("var log = ''; try { var o = { [{toString:function(){log+='k';throw 'E'}}]: (log+='v', 1) }; } catch(e){ log += ':' + e; } log", "computed object key throw skips property value"),
    Case("var o = { x: 5, m(a){ return this.x + a; }, ['n'](b){ return this.x * b; } }; var err = ''; try { new o.m(); } catch(e){ err = e.name; } [o.m(2), o.n(3), o.m.name, o.n.name, o.m.hasOwnProperty('prototype'), err].join(',')", "object shorthand and computed methods are non-constructors"),
    Case("var o = { _x: 1, get x(){ return this._x * 10; }, set x(v){ this._x = v + 1; }, get ['y'](){ return 77; }, set ['y'](v){ this._y = v; } }; o.x = 4; o.y = 8; [o.x, o._x, o.y, o._y, Object.getOwnPropertyDescriptor(o, 'x').get.name, Object.getOwnPropertyDescriptor(o, 'x').set.name].join(',')", "object literal getters and setters"),
    Case("function deep(n){ return n ? deep(n - 1) + 1 : 0; } var o = { get v(){ return deep(10); }, set v(x){ this.r = x + deep(5); } }; o.v = 3; [o.v, o.r].join(',')", "compiled getter and setter invoking recursive helper"),
    Case("var o = { x: 1, get x(){ return 2; } }; var p = { get y(){ return 2; }, y: 3 }; [o.x, p.y].join(',')", "accessor and data property overwrite in same literal"),
    Case("var base = { inherited: 9 }; var o1 = { __proto__: base, own: 1 }; var o2 = { __proto__: null }; var o3 = { ['__proto__']: 42 }; var o4 = { __proto__: function(){} }; [o1.inherited, o1.own, Object.getPrototypeOf(o2) === null, 'toString' in o2, Object.getPrototypeOf(o3) === Object.prototype, o3.__proto__, Object.getPrototypeOf(o4) !== Object.prototype].join(',')", "object literal __proto__ vs computed __proto__"),
    Case("var s1 = Symbol('foo'), s2 = Symbol(), s3 = Symbol(''); var o = { [s1]: function(){}, ['foo' + 'b'](){}, get [s2](){}, set [s3](v){}, ['k']: function named(){}, [s2]: function(){} }; [o[s1].name, o.foob.name, Object.getOwnPropertyDescriptor(o, s2).get.name === 'get ', Object.getOwnPropertyDescriptor(o, s3).set.name, o.k.name].join('|')", "SetFunctionName with Symbol and computed keys"),
    Case("var o = { get a(){ return this.v; }, ...{ v: 10 }, ['b']: 20, get c(){ return this.a + this.b; } }; o.c", "interleaved spread getter and computed key"),
    Case("var o = { get a() { gc(); return { x: 42 }; }, ...{ y: 7 }, [{ toString(){ gc(); return 'b'; } }]: { z: 9 } }; [o.a.x, o.y, o.b.z].join(',')", "gc inside object literal getter and computed key"),
    Case("var q = 2; [Object.getOwnPropertyDescriptor(this, 'q').configurable, Object.getOwnPropertyDescriptor(this, 'q').writable].join(',')", "top-level var global object descriptor attributes"),
    Case("'use strict'; var errs = []; try { und100 = 1; } catch(e){ errs.push(e.name); } try { undefined = 1; } catch(e){ errs.push(e.name); } errs.join(',')", "top-level strict global writes throw ReferenceError and TypeError"),
    Case("const c = 5; try { c = 6; } catch(e){ e.name }", "top-level const reassignment throws TypeError"),
    # Phase 1485: VM constructors (new, new.target), lexical and receiver this,
    # receiver-preserving method/template calls, function object metadata,
    # implicit undefined return, and global-object resolution.
    Case("function F(){ this.a = 1; } new F().a", "new constructor instance field"),
    Case("function F(){ this.a = 1; } var x = new F(); (x.constructor === F) + ',' + (Object.getPrototypeOf(x) === F.prototype)", "new instance constructor and prototype"),
    Case("function F(){ this.a = 1; return 42; } new F().a", "new ignores primitive number return"),
    Case("function F(){ this.a = 1; return null; } new F().a", "new ignores null return"),
    Case("function F(){ this.a = 1; return {b: 2}; } var r = new F(); (r.a === undefined) + ',' + r.b", "new overrides instance with object return"),
    Case("function F(){ this.a = 1; return () => 9; } typeof new F() + ',' + new F()()", "new overrides instance with function return"),
    Case("function F(){ this.a = {b: 1}; } new F().a.b", "new chains member read after constructor without return"),
    Case("function f(){ 42; } f()", "function ending in expression statement returns undefined"),
    Case("function F(){ this.a = 1; } F.prototype = 42; var x = new F(); (Object.getPrototypeOf(x) === Object.prototype) + ',' + x.a", "new falls back to Object.prototype for non-object prototype"),
    Case("var o = { C: function(x){ this.x = x; } }; new o.C(7).x + ',' + new o['C'](8).x", "new member and computed constructors"),
    Case("new Date(0).getTime() + ',' + new Map([['a', 2]]).get('a') + ',' + new Set([1, 2, 2]).size", "new builtin Date Map Set constructors"),
    Case("var P = new Proxy(function(x){ this.x = x; }, { construct: function(t, a){ return { wrapped: a[0] }; } }); new P(5).wrapped", "new Proxy construct trap"),
    Case("function F(a, b){ this.v = a + b; } var B = F.bind({v: 99}, 10); var r = new B(5); (Object.getPrototypeOf(r) === F.prototype) + ',' + r.v", "new bound constructor ignores bound this"),
    Case("function F(a){ this.nt = new.target; } function G(){} var x = Reflect.construct(F, [1], G); (x.nt === G) + ',' + (Object.getPrototypeOf(x) === G.prototype)", "Reflect.construct passes bytecode newTarget"),
    Case("var a = () => 1; try { new a(); } catch(e) { e.name + ':' + e.message }", "new arrow throws TypeError"),
    Case("try { new Math.sin(); } catch(e) { e.name }", "new non-constructor builtin throws TypeError"),
    Case("var log = ''; var f = () => 1; try { new f((log += 'arg', 2)); } catch(e) { log + ':' + e.name }", "new evaluates arguments before non-constructor check"),
    Case("function F(){ return new.target === F; } F() + ',' + (typeof new F() === 'boolean') + ',' + (function(){ return new.target === undefined; })()", "new.target distinguishes call from construct"),
    Case("function F(){ return () => () => new.target === F; } new F()()() + ',' + (F()()() === undefined)", "arrow captures enclosing new.target across multiple levels"),
    Case("function F(x){ return new.target ? this.x = x : new F(x); } F(9).x + ',' + new F(10).x", "new.target self-constructing factory"),
    Case("this === globalThis", "top-level this equals globalThis"),
    Case("var x = 10; this.x", "top-level var visible on global this"),
    Case("var x = 10; this.x = 25; x", "writing global this updates top-level var"),
    Case("let y = 10; this.y === undefined && (this.y = 99, y + ',' + this.y) === '10,99'", "top-level let hidden from global object properties"),
    Case("globalThis.zz = 7; zz = 8; globalThis.zz + ',' + zz", "bare global reads and updates globalThis own property"),
    Case("var gobj = { depth: 0 }; Object.defineProperty(globalThis, 'dynGlobal', { get: function(){ return 40 + (function inner(n){ return n ? inner(n - 1) + 1 : 0; })(2); } }); dynGlobal", "global getter invoking compiled helper"),
    Case("function f(){ return this === globalThis; } function g(){ 'use strict'; return this === undefined; } f() + ',' + g()", "bare sloppy vs strict function this"),
    Case("var o = { x: 1, m: function(){ return this.x; } }; var f = o.m; o.m() + ',' + (typeof f()) + ',' + ((0, o.m)() === undefined)", "dotted method preserves receiver while detached and sequence drop it"),
    Case("var o = { x: 1, m: function(){ 'use strict'; return this === undefined; } }; var f = o.m; o.m() + ',' + f() + ',' + (0, o.m)()", "strict method call vs detached and sequence calls"),
    Case("var o = { x: 7, m: function(){ return this.x; } }; ((o.m))() + ',' + o['m']()", "parenthesized and computed member calls preserve receiver"),
    Case("var o = { m: function(a, b, c){ return a + ',' + b + ',' + c; } }; o.m() + '|' + o.m(42) + '|' + o.m(1, 2, 3, 4)", "method calls with missing and extra arguments"),
    Case("String.prototype.sloppyThis = function(){ return typeof this + ':' + (Object.getPrototypeOf(this) === String.prototype) + ':' + this.valueOf(); }; 'hi'.sloppyThis()", "sloppy primitive method call boxes receiver"),
    Case("String.prototype.strictThis = function(){ 'use strict'; return typeof this + ':' + this; }; Number.prototype.strictNum = function(){ 'use strict'; return typeof this + ':' + this; }; 'hi'.strictThis() + '|' + (42).strictNum()", "strict primitive method call keeps unboxed primitive"),
    Case("var o = { x: 42, f: function(){ return () => () => this.x; } }; var a = o.f()(); var o2 = { x: 99, a: a }; a() + ',' + o2.a() + ',' + a.call({x: 77})", "nested arrow keeps lexical this across property call and call()"),
    Case("var o = { x: 1, a: () => this === globalThis }; o.a()", "top-level arrow captures global this even on object property"),
    Case("var o = { x: 10, f: function(a, b){ return this.x + a + b; } }; o.f.call({x: 20}, 3, 4) + ',' + o.f.apply({x: 30}, [1, 2]) + ',' + o.f.bind({x: 40}, 5)(6)", "call apply bind on compiled functions"),
    Case("var log = ''; try { null.m((log += 'arg', 1)); } catch(e) { log + ':' + e.name }", "method call throws on nullish base before evaluating arguments"),
    Case("var log = ''; try { null[(log += 'key', 'm')]((log += ',arg', 1)); } catch(e) { log + ':' + e.name }", "computed method call evaluates key before nullish base error, skipping arguments"),
    Case("var o = { m: 123 }; var log = ''; try { o.m((log += 'arg', 1)); } catch(e) { log + ':' + e.name }", "noncallable method evaluates arguments before TypeError"),
    Case("var o = { x: 5, t: function(s, v){ return this.x + ':' + s[0] + v; } }; o.t`a${2}` + '|' + o['t']`b${3}`", "member and computed tagged templates preserve receiver"),
    Case("var o = { x: 5, t: function(s, v){ return (this === globalThis) + ':' + s[0] + v; } }; (0, o.t)`c${4}`", "sequence tagged template drops receiver"),
    Case("function g(){ return function(){}; } g() === g()", "each function evaluation yields a distinct function object"),
    Case("function F(a, b){ return a + b; } F.length + ',' + F.name + ',' + (typeof F.prototype) + ',' + (F.prototype.constructor === F) + ',' + (F.arguments === null) + ',' + (F.caller === null)", "sloppy function own length name prototype arguments caller"),
    Case("function S(a){ 'use strict'; return a; } var err = ''; try { S.arguments; } catch(e) { err += e.name; } try { S.caller; } catch(e) { err += ',' + e.name; } S.length + ',' + S.name + ',' + S.hasOwnProperty('prototype') + ',' + err", "strict function properties and arguments/caller TypeErrors"),
    Case("var a = (x, y) => x + y; a.length + ',' + a.name + ',' + a.hasOwnProperty('prototype')", "arrow name inference and absence of prototype"),
    Case("function F(a){ return a + 1; } String(F) === F.toString() && F.toString().indexOf('return a + 1') >= 0", "compiled function toString preserves source"),
    Case("function F(x){ this.x = x; gc(); } new F(123).x + ',' + ((function(){ return () => { gc(); return new.target; }; }).call(null)() === undefined)", "gc during constructor keeps this alive"),
    Case("function F(){ return () => { gc(); return new.target === F; }; } new F()()", "gc inside arrow keeps forwarded new.target alive"),
    # Phase 1466: ECMAScript numeric, relational, equality, bitwise,
    # exponentiation, nullish, compound/logical assignment, and BigInt parity.
    Case("\"10\" < \"2\"", "lexicographical string comparison"),
    Case("\"b\" > \"a\"", "string greater than"),
    Case("undefined < 1", "undefined relational conversion"),
    Case("NaN <= NaN", "NaN less equal false"),
    Case("9007199254740993n > 9007199254740992", "exact BigInt vs double greater"),
    Case("10n >= \"10\"", "BigInt vs integer string greater equal"),
    Case("10n <= \"invalid\"", "BigInt vs unparseable string indeterminate"),
    Case("null == undefined", "null loosely equals undefined"),
    Case("null != undefined", "null not-equal undefined false"),
    Case("1 == true", "boolean loose equality"),
    Case("0n == \"\"", "zero BigInt loosely equals empty string"),
    Case("1e21 == 1000000000000000000000n", "BigInt exact equality beside Number"),
    Case("9007199254740993n == 9007199254740992", "BigInt strict beyond double precision"),
    Case("100000000000000000000n + 1n", "exact BigInt addition"),
    Case("\"a\" + 1n", "string plus BigInt"),
    Case("try{1n + 1}catch(e){e.name}", "BigInt plus Number throws TypeError"),
    Case("undefined - 1", "undefined ToNumber arithmetic gives NaN"),
    Case("\"abc\" * 2", "non-numeric string ToNumber gives NaN"),
    Case("try{Symbol(\"s\") - 1}catch(e){e.name}", "Symbol ToNumeric throws TypeError"),
    Case("7n / 3n", "BigInt truncating division"),
    Case("(-7n) % 3n", "BigInt remainder sign"),
    Case("try{1n / 0n}catch(e){e.name}", "BigInt division by zero throws RangeError"),
    Case("-1n", "unary negate BigInt"),
    Case("-0n", "unary negate zero BigInt has no negative zero"),
    Case("try{+1n}catch(e){e.name}", "unary plus rejects BigInt"),
    Case("+\"0x10\"", "unary plus converts hex string"),
    Case("~\"5\" + \",\" + typeof ~5n + \",\" + ~(-1n) + \",\" + ~9007199254740992n", "bitwise not on Number and BigInt"),
    Case("2 ** 3 ** 2", "exponentiation right associativity"),
    Case("1 ** Infinity", "1 ** Infinity is NaN per ECMA-262"),
    Case("(-1) ** Infinity", "-1 ** Infinity is NaN per ECMA-262"),
    Case("1 / ((-0) ** 3)", "negative zero odd power preserves sign"),
    Case("2n ** 65n", "exact BigInt exponentiation"),
    Case("try{2n ** -1n}catch(e){e.name}", "negative BigInt exponent throws RangeError"),
    Case("(-8 >> 1) + \",\" + (-1 >>> 1) + \",\" + (1 << 33) + \",\" + (5 & 3 | 8 ^ 1)", "Number bitwise and shift operators"),
    Case("(1n << 70n) + \",\" + (-8n >> 1n) + \",\" + (5n & 3n | 8n ^ 1n)", "BigInt bitwise and shift operators"),
    Case("try{1n >>> 1n}catch(e){e.name}", "BigInt unsigned right shift throws TypeError"),
    Case("(null ?? 1) + \",\" + (undefined ?? 2) + \",\" + (0 ?? 9) + \",\" + (0n ?? 9n)", "nullish coalescing"),
    Case("var c=0; (0 ?? ++c) + \",\" + (null ?? ++c) + \",\" + c", "nullish coalescing short-circuit"),
    Case("let a=2n; a **= 10n; a &= 255n; a |= 16n; a ^= 3n; a <<= 1n; a >>= 2n; a", "BigInt compound assignments"),
    Case("let o={x:3}; o.x **= 4; o[\"x\"] >>>= 1; o.x", "member and computed compound assignments"),
    Case("let a=0,s=0; let r=(a &&= ++s); r + \",\" + a + \",\" + s", "logical and-assign short-circuit"),
    Case("let a=0,s=0; let r=(a ||= (s=9)); r + \",\" + a + \",\" + s", "logical or-assign writes falsy"),
    Case("let a=0n,s=0; let r=(a ??= ++s); r + \",\" + typeof r + \",\" + s", "nullish assign preserves 0n"),
    Case("let o={},log=''; Object.defineProperty(o,'x',{get:function(){log+='g';return null},set:function(v){log+='s'+v}}); (o.x ??= 5n)+','+typeof o.x+','+log", "dotted nullish assign runs setter only when nullish"),
    Case("let o={a:0},klog=0,k={toString:function(){klog++;return 'a'}}; (o[k] ??= 7)+','+o.a+','+klog", "computed nullish assign skips second key conversion when not nullish"),
    Case("let f=null; f ??= function(){}; let g=null; (g) ??= function(){}; f.name + '|' + g.name", "logical assign function name inference"),
    Case("function up(){let n=9007199254740992n;return function(){return n++}}let g=up();g()+','+g()", "BigInt postfix update in closure upvalue"),
    Case("let x=9007199254740992n; let r=x++; [r,x,typeof r,typeof x].join(',')", "BigInt postfix increment stays exact"),
    Case("let log=''; let a={valueOf:function(){log+='L';return Symbol('s')}}; let b={valueOf:function(){log+='R';return 1}}; try{a-b}catch(e){log+':'+e.name}", "ToNumeric left operand completes before right"),
    Case("let a={tag:9007199254740992n,valueOf:function(){a=null;gc();return this.tag}}; let r=a++; r+','+a+','+typeof a", "BigInt update operand GC-rooted across valueOf"),
    # Phase 1593: for-in, lexical/pattern loops, per-iteration closures,
    # labeled statements, destructuring assignment, strict NFE writes, void,
    # and GC-rooted strict property/index writes.
    Case("var p={a:1,b:2};var c=Object.create(p);Object.defineProperty(c,'a',{value:9,enumerable:false});c.d=3;var s=Symbol('x');c[s]=4;var ks=[];for(var k in c)ks.push(k);ks.join(',')", "for-in own, prototype, non-enumerable shadow, and symbol skipping"),
    Case("var ks=[];for(var k in 'ab')ks.push(k);var a=[];a[2]='z';for(var k in a)ks.push(k);for(var k in null)ks.push(k);for(var k in 42)ks.push(k);ks.join(',')", "for-in strings, sparse arrays, nullish and primitive subjects"),
    Case("var o={},log='';var s={a:1,b:2};for((log+='t',o).x in (log+='s',s)){log+=o.x}log+':'+o.x", "for-in member target evaluation order and final value"),
    Case("var log='',obj={};for((log+='t',obj)[{toString(){log+='K';return 'p'}}] in (log+='s',{a:1})){log+='b'}log+':'+obj.p", "for-in computed target key evaluation order and property store"),
    Case("var ks=[];for(var k in {a:1,b:2,c:3}){gc();if(k==='b')break;ks.push(k)}ks.join(',')", "for-in break with gc"),
    Case("var ks=[];for(var k in {a:1,b:2,c:3}){if(k==='b')continue;ks.push(k)}ks.join(',')", "for-in continue"),
    Case("function f(){for(var k in {a:1,b:2})return k}f()", "for-in return"),
    Case("1;for(var k in {}){k}", "for-in empty subject script completion"),
    Case("for(var k in {a:1,b:2}){k;if(k==='b')break}", "for-in break preserves prior body completion"),
    Case("var log='';outer:for(var k in {a:1,b:2}){for(var v of [{[Symbol.iterator](){return{next(){return{value:1,done:false}},return(){log+='R';return{}}}}}]){for(var z of v){gc();break outer}}}log", "for-in outer label break closes inner for-of iterator"),
    Case("var fns=[];for(let i=0;i<4;i++){fns.push(()=>i);gc()}fns.map(f=>f()).join(',')", "for(let) per-iteration closure cells with gc"),
    Case("var fns=[],get,set;for(let i=0,_=(get=()=>i,set=v=>{i=v});i<3;i++){fns.push(()=>i);if(i===0)set(99)}[get(),fns.map(f=>f()).join(',')].join('|')", "for(let) init closures freeze before iteration 0"),
    Case("var fns=[],t=[],u=[];for(let i=0;(t.push(()=>i),i<3);(u.push(()=>i),i++)){fns.push(()=>i);if(i===1)continue}[t.map(f=>f()).join(','),u.map(f=>f()).join(','),fns.map(f=>f()).join(',')].join('|')", "for(let) test, update, and body closure environments across continue"),
    Case("var fns=[];for(let i=0;i<3;i++){fns.push(()=>i);if(i===1){i=10;continue}}fns.map(f=>f()).join(',')", "for(let) continue closes finishing iteration before update mutates slot"),
    Case("var fns=[],log='';for(let i=0;i<3;i++){try{fns.push(()=>i);if(i===1)continue;if(i===2)break}finally{log+=i}}log+'|'+fns.map(f=>f()).join(',')", "for(let) closures across try-finally continue and break"),
    Case("var fns=[];outer:for(let o=0;o<2;o++){for(let i=0;i<2;i++){fns.push(()=>o+':'+i);if(o===0&&i===1)continue outer;if(o===1&&i===1)break outer}}fns.map(f=>f()).join(',')", "nested for(let) labeled continue and break"),
    Case("var fns=[];for(let [a,b]=[1,10];a<3;a++,b+=10){fns.push(()=>a+':'+b)}fns.map(f=>f()).join(',')", "for(let [a,b]) multi-binding per-iteration closures"),
    Case("var fns=[];for(let x of [{v:1},{v:2},{v:3}]){fns.push(()=>x.v);x={v:9};gc()}fns.map(f=>f()).join(',')", "for-of let per-iteration closures and gc"),
    Case("var fns=[];for(const x of [1,2]){try{x=9}catch(e){fns.push(e.name+':'+x)}}fns.join(',')", "for-of const throws TypeError on write"),
    Case("var x=10;try{for(let x of [x]){}}catch(e){e.name}", "for-of lexical head RHS sees TDZ"),
    Case("var fns=[];for(let k in {a:1,b:2}){fns.push(()=>k);k+='!';gc()}fns.map(f=>f()).join(',')", "for-in let per-iteration closures and gc"),
    Case("var out=[];for(const k in {a:1,b:2}){try{k='z'}catch(e){out.push(e.name+':'+k)}}out.join(',')", "for-in const throws TypeError on write"),
    Case("var x=10;try{for(let x in {a:x}){}}catch(e){e.name}", "for-in lexical head RHS sees TDZ"),
    Case("var fns=[];for(let [a=1,b=()=>a] of [[10],[20]]){fns.push(()=>a+':'+b());a+=100}fns.map(f=>f()).join(',')", "for-of lexical destructuring default closures"),
    Case("var s='';for(var {a,b:[c]=[7]} of [{a:1},{a:2,b:[8]}]){s+=a+':'+c+','}s", "for-of var destructuring pattern"),
    Case("var a,b,s='';for([a,b] in {xy:1,zw:2}){s+=a+b+';'}s", "for-in assignment destructuring target"),
    Case("var o={};for(o['k'] of [10,20]){}o.k", "for-of computed property target"),
    Case("var len,s='';for({length:len} in {ab:1,cde:2}){s+=len+','}s", "for-in object destructuring target"),
    Case("var s='';L1:for(var i=0;i<3;i++){L2:{L3:switch(i){case 0:s+='0';break L3;case 1:s+='1';continue L1;case 2:s+='2';break L1}s+='a'}s+='b'}s", "labeled loop, block, and switch break/continue"),
    Case("var log='';outer:while(true){try{try{break outer}finally{log+='i'}}finally{log+='o'}}log", "labeled break unwinds nested try-finally"),
    Case("function f(){outer:while(true){try{return 1}finally{try{return 2}finally{break outer}}}return 3}f()", "labeled break from nested inlined return finalizer"),
    Case("1;L1:{2;L2:{3;if(true)break L1}}", "labeled block abrupt break UpdateEmpty completion"),
    Case("1;L1:{2;{3;if(true)break L1}}", "nested block abrupt break UpdateEmpty completion"),
    Case("1;L1:{2;L2:while(true){if(true)break L1}}", "labeled loop inside block abrupt break UpdateEmpty completion"),
    Case("1;L1:{2;L2:{try{3;if(true)break L1}finally{4}}}", "try finally settles empty on inner break"),
    Case("1;L1:{2;try{3;L2:{4;if(true)break L1}}finally{5}}", "inner labeled block restores before finally"),
    Case("1;L1:{2;L2:{try{3}finally{4;if(true)break L1}}}", "abrupt break from finally restores outer labeled block"),
    Case("1;outer:for(var i=0;i<2;i++){2;inner:{try{3;if(i===0)continue outer;9}finally{4}}}", "labeled continue through try-finally completion"),
    Case("1;outer:for(var i=0;i<2;i++){2;inner:{try{3}finally{if(i===0)continue outer}}}", "labeled continue from finally completion"),
    Case("var a=0,b=0,c=0;var r=([a,b=10,...c]=[1,undefined,2,3]);[a,b,c.join(':'),r.length].join(',')", "array destructuring assignment return value and rest"),
    Case("var o={},log='';[o[(log+='t', 'x')]=log+='d',(log+='u',o).y]=[undefined,9];log+':'+o.x+':'+o.y", "array destructuring assignment evaluation order"),
    Case("var o={},log='';var it={[Symbol.iterator](){return{next(){log+='n';return{value:1,done:false}},return(){log+='r';return{}}}}};try{[(log+='t',o).x]=it;o.x=0;const c=1;[c]=it}catch(e){log+=':'+e.name}log", "array destructuring assignment IteratorClose on target error"),
    Case("var f;try{[,]=null}catch(e){f=e.name}var fn;([fn=function(){}]=[]);f+':'+fn.name", "array destructuring nullish error and default function name inference"),
    Case("var a=0,b=0,c=0,r=({a,b:c=5,...rest}={a:1,x:2,y:3});[a,c,rest.x,rest.y,r.a].join(',')", "object destructuring assignment defaults and rest"),
    Case("var log='',o={};({[(log+='k1','a')]:o[log+='t1','x']=(log+='d1',10),...(o.rest)}={a:undefined,b:2});log+':'+o.x+':'+JSON.stringify(o.rest)", "object destructuring computed key, target, default, and rest order"),
    Case("var a=0,b=0;[a,{k:b}]=[1,{k:2}];({m:[a,b]}={m:[3,4]});a+','+b", "nested array/object destructuring assignments"),
    Case("var s='';try{({a:s}=null)}catch(e){s=e.name}try{({a:s}=undefined)}catch(e){s+','+e.name}s", "object destructuring null and undefined throw TypeError"),
    Case("var o={};[o.a,{b:o['c']}]=[7,{b:8}];o.a+','+o.c", "destructuring assignment member and computed targets"),
    Case("var o={a:1},log='';Object.defineProperty(o,'x',{get(){gc();return 2},enumerable:true});[o.r]={get a(){gc();return 3},b:4};({a:o.y,...o.z}=o);o.r.a+','+o.y+','+o.z.x", "destructuring assignment keeps targets and objects GC-rooted"),
    Case("(function f(){'use strict';try{f=1}catch(e){return e.name+':'+e.message}})()", "strict NFE plain write throws TypeError"),
    Case("(function f(){'use strict';try{f+=1}catch(e){return e.name}})()", "strict NFE compound write throws TypeError"),
    Case("(function f(){'use strict';try{return f&&=1}catch(e){return e.name}})()", "strict NFE logical-and write throws TypeError"),
    Case("(function f(){'use strict';return [f||=1,f??=1].every(x=>x===f)})()", "strict NFE short-circuiting logical assigns do not throw"),
    Case("(function f(){'use strict';var errs=[];try{f++}catch(e){errs.push(e.name)}try{++f}catch(e){errs.push(e.name)}return errs.join(',')})()", "strict NFE prefix and postfix updates throw TypeError"),
    Case("(function f(){'use strict';var errs=[];try{[f]=[1]}catch(e){errs.push(e.name)}try{({a:f}={a:1})}catch(e){errs.push(e.name)}try{for(f in {a:1}){}}catch(e){errs.push(e.name)}try{for(f of [1]){}}catch(e){errs.push(e.name)}return errs.join(',')})()", "strict NFE destructuring and loop writes throw TypeError"),
    Case("(function f(){'use strict';return(()=>{var e1,e2;try{f=1}catch(e){e1=e.name}try{[f]=[1]}catch(e){e2=e.name}return e1+','+e2})()})()", "captured strict NFE writes throw TypeError"),
    Case("(function f(){'use strict';var f=1;f=2;return f})()+','+(function g(g){'use strict';g=3;return g})(1)+','+(function h(){'use strict';{let h=4;h=5;return h}})()", "shadowed NFE name remains writable in strict mode"),
    Case("var f=function self(){self=1;return typeof self};f()", "sloppy NFE self-write remains a silent no-op"),
    Case("var x=0;[void 0,void(x=5),x,typeof void x].join(',')", "void evaluates operand and returns undefined"),
    Case("try{void(()=>{throw 'boom'})()}catch(e){e}", "void propagates operand exception"),
    Case("var o={};Object.defineProperty(o,'x',{value:1,writable:false});(function(){'use strict';var s='';try{o.x=2}catch(e){s+=e.name+':'+e.message}try{({a:o['x']}={a:2})}catch(e){s+='|'+e.name+':'+e.message}return s})()", "strict readonly property and index writes throw TypeError"),
    Case("var o={set p(v){gc();this._v=v}};o.p={x:42};o[{toString(){gc();return 'q'}}]={y:99};o._v.x+','+o.q.y", "OpSetProperty and OpSetIndex keep RHS value rooted across GC"),
    # Phase 1645: non-simple parameters, parameter/body scopes, and arguments objects.
    Case("((a=1,b=2)=>a+b)()", "arrow default parameters both omitted"),
    Case("((a=1,b=a+2)=>a+b)(10)", "arrow default parameter references prior parameter"),
    Case("((a=1,b=a+2)=>a+b)(undefined,5)", "arrow undefined triggers default while explicit overrides"),
    Case("(function(a=1,b=2){return[a,b].join(',')})(null,false)", "null and falsy arguments do not trigger defaults"),
    Case("try{((a=b,b=1)=>a)()}catch(e){e.name}", "parameter TDZ throws ReferenceError on forward access"),
    Case("try{((a=()=>b,b=(a(),1))=>a())()}catch(e){e.name}", "closure in default sees later parameter TDZ"),
    Case("(function(a=1){return a}).length+':'+(function(a,b=1,c){}).length+':'+(function(a,...r){}).length", "non-simple parameter Function.length stops before first default or rest"),
    Case("(function(a=function(){},b=()=>{}){return a.name+':'+b.name})()", "identifier parameter default infers function name"),
    Case("(function([a=function(){}],{x=()=>{} }){return a.name+':'+x.name})([],{})", "destructured parameter default infers function name"),
    Case("(function(a,...rest){return[a,Array.isArray(rest),rest.join(':')].join('|')})(1,2,3,4)", "rest parameter packs trailing arguments into fresh array"),
    Case("(function(...rest){return rest.length})()", "empty rest parameter produces empty array"),
    Case("(function(a,...[b,c,...d]){return[a,b,c,d.join(':')].join('|')})(1,2,3,4,5)", "rest destructuring array pattern with nested rest"),
    Case("(function(...{length,0:first}){return length+':'+first})(7,8,9)", "rest destructuring object pattern reads length and index"),
    Case("((...args)=>args.join(','))(10,20,30)", "arrow rest parameter packs arguments"),
    Case("(function([a,b=2],{c,d:[e=5]=[]}){return[a,b,c,e].join(',')})([1],{c:3})", "nested array and object destructuring parameters with defaults"),
    Case("var n=0;(function({[n++]:a,[n++]:b}){return[a,b,n].join(',')})([10,20])", "computed property keys in object parameter pattern"),
    Case("var log=[];var it={[Symbol.iterator](){return{i:0,next(){log.push('n');return{value:++this.i,done:false}},return(){log.push('r');return{}}}}};(function([a]){return a+':'+log.join(',')})(it)", "array parameter pattern closes incomplete iterator"),
    Case("try{(function([a]){})(null)}catch(e){e.name}", "array parameter destructuring null throws TypeError"),
    Case("try{(function({a}){})(undefined)}catch(e){e.name}", "object parameter destructuring undefined throws TypeError"),
    Case("(function(a,b=()=>a){a=2;return[a,b()].join(',')})(1)", "body without var shares parameter binding with default closure"),
    Case("(function(a,b=()=>a){var a;a=2;return[a,b()].join(',')})(1)", "body uninitialized var separates from parameter closure per §10.2.11"),
    Case("(function(a,b=()=>a){var a=9;return[a,b()].join(',')})(1)", "body initialized var separates from parameter closure"),
    Case("(function(a,b=()=>a){function a(){return 7}return[a(),b()].join(',')})(1)", "body hoisted function separates from parameter closure"),
    Case("(function(a,b=()=>a){{var a=2}return[a,b()].join(',')})(1)", "block-nested var with parameter expression separates from parameter closure"),
    Case("(function(a,b=()=>a){for(var a of[7]){}return[a,b()].join(',')})(1)", "for-var with parameter expression separates from parameter closure"),
    Case("(function(a,b=()=>a){try{throw 8}catch(e){var a=e}return[a,b()].join(',')})(1)", "catch-var with parameter expression separates from parameter closure"),
    Case("var x=100;(function(a=()=>x){var x=200;return[a(),x].join(',')})()", "default closure skips body var and resolves outer lexical x"),
    Case("(function(a=typeof x){var x=1;return a})()+','+(function(a=typeof y){let y=1;return a})()", "typeof in parameter default sees outer undefined not body declarations"),
    Case("(function(x,a=()=>arguments){var arguments=99;return a()[0]+':'+arguments})(7)", "default closure retains arguments object when body var shadows arguments"),
    Case("(function(x,a=()=>arguments){function arguments(){return 55}return a()[0]+':'+arguments()})(7)", "default closure retains arguments object when body function shadows arguments"),
    Case("(function(){{function arguments(){}}return typeof arguments})(1)+','+(function(arguments){{function arguments(){}}return typeof arguments})(1)", "Annex B block function named arguments installs unless blocked by parameter"),
    Case("(function(a=()=>b,b=()=>c,c=42){return a()()})()", "chained forward default closures initialize in order"),
    Case("(function(a,b=()=>a){function f(){return x}let x=9;return[f(),b()].join(',')})(1)", "body hoisted function reads body let while default closure reads parameter"),
    Case("(function(){return Object.prototype.toString.call(arguments)+':'+Array.isArray(arguments)+':'+(Object.getPrototypeOf(arguments)===Object.prototype)+':'+arguments.length})(1,2)", "arguments object prototype, toString tag, and length"),
    Case("(function(a,b){a=10;arguments[1]=20;return[a,b,arguments[0],arguments[1]].join(',')})(1,2)", "sloppy simple mapped arguments shares cells bidirectionally"),
    Case("(function(a,b){a=10;return[a,b,arguments.length,0 in arguments,1 in arguments].join(',')})(1)", "omitted trailing parameter is not mapped in arguments"),
    Case("(function(a,a){a=9;var r=[arguments[0],arguments[1],a];arguments[0]=5;return r.concat([a,arguments[0],arguments[1]]).join(',')})(1,2)", "sloppy duplicate parameter maps right-most argument index only"),
    Case("(function(a){delete arguments[0];a=9;return[a,0 in arguments,arguments[0]].join(',')})(1)", "delete arguments[0] unmaps slot and preserves parameter"),
    Case("(function(a){Object.defineProperty(arguments,'0',{configurable:false});var r=[delete arguments[0],a,arguments[0]];a=2;r.push(a,arguments[0]);arguments[0]=3;r.push(a,arguments[0]);Object.defineProperty(arguments,'0',{value:4});r.push(a,arguments[0]);return r.join(',')})(1)", "non-configurable mapped arguments keeps mapping and refuses delete"),
    Case("(function(a){Object.defineProperty(arguments,'0',{writable:false});a=9;return[a,arguments[0]].join(',')})(1)", "writable:false unmaps arguments index and snapshots value"),
    Case("(function(a){Object.freeze(arguments);a=9;return[a,arguments[0],Object.isFrozen(arguments)].join(',')})(1)", "freeze on mapped arguments snapshots and rejects writes"),
    Case("(function(a){Object.defineProperty(arguments,'0',{get(){return 99},configurable:true});a=77;return[a,arguments[0]].join(',')})(1)", "accessor redefinition unmaps arguments index"),
    Case("var t=(function(a){return[()=>a,v=>{a=v},arguments]})(1);t[1](42);var r1=t[2][0];t[2][0]=99;r1+':'+t[0]()+':'+t[2][0]", "closure and mapped arguments share live upvalue cell"),
    Case("(function(a){return[...arguments].join(',')})(4,5,6)", "spread iteration over arguments via Symbol.iterator"),
    Case("(function(a){'use strict';a=9;var err='no';try{arguments.callee}catch(e){err=e.name}return[a,arguments[0],err].join(',')})(1)", "strict arguments is unmapped and poisons callee"),
    Case("(function f(a=1){a=9;var err='no';try{arguments.callee}catch(e){err=e.name}return[a,arguments[0],arguments.length,err].join(',')})(2)", "sloppy non-simple arguments is unmapped and poisons callee"),
    Case("({m(a){arguments[0]=9;return[a,arguments[0],typeof arguments.callee].join(',')}}).m(2)", "sloppy concise method keeps arguments unmapped per tree-walker"),
    Case("(function(x){return((a=arguments[0])=>a+':'+x)()})(55)", "arrow default inherits enclosing function arguments object"),
    Case("(function(a){try{return arguments[0]}finally{a=9}})(1)+':'+(function(a){try{return arguments}finally{a=9}})(1)[0]", "return through finally sees mapped mutation only after evaluation"),
    Case("(function arguments(a=1){return arguments[0]+':'+a})(42)", "NFE named arguments keeps self-binding"),
    Case("(function f(arguments=5){return arguments})()+':'+(function g(arguments,a=arguments){return arguments+','+a})(7)", "explicit parameter named arguments shadows arguments object"),
    Case("try{(function f(a=arguments[0],arguments=99){})(undefined,5)}catch(e){e.name}", "parameter TDZ blocks arguments reference when arguments is also a parameter"),
    Case("(function(a=1,...r){try{Object.defineProperty(Array.prototype,'0',{value:99,configurable:true});return a+':'+r.length+':'+arguments.length}finally{delete Array.prototype[0]}})()", "OpGetArg, OpBuildRest, and OpCreateArguments ignore Array.prototype[0]"),
    Case("var arr=[];for(var i=0;i<260;i++)arr.push(i);(function(a,...r){return[a,r.length,r[r.length-1],arguments.length,arguments[259]].join(',')})(...arr)", "spread call over 255 arguments packs OpGetArg, OpBuildRest, and OpCreateArguments"),
    Case("function C(a=new.target,...r){this.ok=(a===C);this.rest=r.join(',')}function Sub(){}var c=new C(undefined,1,2),d=Reflect.construct(C,[undefined,3],Sub);[c.ok,c.rest,d.ok,d instanceof Sub].join('|')", "constructor default new.target and Reflect.construct with non-simple params"),
    Case("[10,20].map((v,...r)=>v+':'+r.length).join('|')+':'+((...a)=>a.join(',')).apply(null,[7,8,9])", "call_compiled native callbacks invoke rest and spread functions"),
    Case("(function f(a=gc(),b=()=>a,x){gc();return a.alive_cells>=0&&b()===a&&arguments.length===3&&arguments[2]===77})(undefined,undefined,77)", "GC during default expression preserves %args, closures, and unmapped arguments"),
    Case("(function(a){gc();a=9;gc();return arguments[0]+':'+a})(1)", "mapped arguments preserves live cell across GC"),
    Case("(function(x){return (0,eval)('1+2')+':'+x})(99)", "indirect eval inside function remains compilable"),
    # Phase 1727: classes, super/[[HomeObject]], and private members.
    # Former SUPER_REFUSES entries:
    Case("class A{m(){delete super.x}} new A().m()", "class method delete super"),
    Case("class A{m(){delete super[null.boom]}} new A().m()", "computed key must not run"),
    Case("class A{static m(){delete super.x}} A.m()", "static method delete super"),
    Case("var o={m(){delete super.x}};o.m()", "object method delete super"),
    # Object literal [[HomeObject]] / super:
    Case("var b={x:10,get y(){return this.v+1},m(k){return this.v+k}};var o={__proto__:b,v:5,m(){return super.x+super.y+super.m(2)}};o.m()", "object literal super read, getter, and method"),
    Case("var o={__proto__:{x:1},m(){return ()=>super.x}};o.m()()", "arrow captures HomeObject for super"),
    Case("var o={__proto__:{set s(v){this.got=v}},m(){super.s=9;return this.got}};o.m()", "super property write invokes prototype setter with receiver"),
    Case("var o={__proto__:{x:5},m(){super.x=99;return [o.x,Object.getPrototypeOf(o).x].join(',')}};o.m()", "super property write defines on receiver without mutating prototype"),
    Case("var b={};Object.defineProperty(b,'r',{value:1,writable:false});var o={__proto__:b,m(){'use strict';try{super.r=2;return 'ok'}catch(e){return e.name}}};o.m()", "strict super write to readonly data property throws TypeError"),
    Case("var b={x:3};var o={__proto__:b,m(){var s='';var k={toString(){s+='k';return 'x'}};var r=(super[k]+=4);return [s,r,o.x,b.x].join(',')}};o.m()", "super computed compound converts key on read and write"),
    Case("var b={x:0};var o={__proto__:b,m(){super.x||=7;super.x&&=9;super.z??=11;return [o.x,o.z].join(',')}};o.m()", "super logical assignments"),
    Case("var b={x:4};var o={__proto__:b,m(){var s='';var k={toString(){s+='k';return 'x'}};var p=super[k]++;return [s,p,o.x,b.x].join(',')}};o.m()", "super postfix update returns old numeric value"),
    Case("var o={__proto__:null,m(){try{return super.x}catch(e){return e.name}}};o.m()", "null super base throws TypeError on read"),
    Case("var o={__proto__:null,m(){var hit=0;try{super[hit++,'x']}catch(e){return hit+':'+e.name}}};o.m()", "null super base evaluates computed key before throwing"),
    Case("var o={__proto__:null,m(){var rhs=0;try{super.x=(rhs++,1)}catch(e){return rhs+':'+e.name}}};o.m()", "null super base evaluates RHS before throwing on simple write"),
    Case("var b1={x:1},b2={x:2},o={__proto__:b1,m(){return super.x}};var r1=o.m();Object.setPrototypeOf(o,b2);r1+':'+o.m()", "super follows dynamic prototype mutation"),
    Case("var sk=Symbol('k');var o={__proto__:{[sk](x){return this.v+x}},v:3,[sk](x){return super[sk](x)*10}};o[sk](4)", "symbol-keyed super method call"),
    Case("var o={__proto__:{x:7},get g(){return super.x},set g(v){super.x=v}};o.g=9;[o.g,o.x].join(',')", "object literal getter and setter with super"),
    # Classes, extends, super(), derived constructor semantics:
    Case("class A{constructor(x){this.x=x}m(){return this.x*2}} new A(7).m()", "basic class declaration constructor and method"),
    Case("class B{constructor(x){this.x=x}m(){return this.x+1}} class D extends B{constructor(x){super(x);this.y=x+10}m(){return super.m()+':'+this.y}} new D(5).m()", "derived class constructor super() and super.m()"),
    Case("class B{constructor(x){this.x=x}} class D extends B{} new D(9).x", "synthesized default derived constructor forwards arguments"),
    Case("class B{constructor(){this.v=1}} class D extends B{constructor(){try{return this.v}catch(e){return {err:e.name}}}} new D().err", "derived constructor this before super throws ReferenceError"),
    Case("class B{constructor(){this.v=1}} class D extends B{constructor(a=this.v){super()}} try{new D()}catch(e){e.name}", "derived constructor default parameter this TDZ throws ReferenceError"),
    Case("class B{constructor(x){this.x=x}} class D extends B{constructor(a=(super(4),this.x+1)){this.a=a}} new D().a", "super() inside derived constructor parameter default binds this"),
    Case("class B{constructor(x){this.x=x}} class D extends B{constructor(){(()=>super(8))()}} new D().x", "arrow calling super() inside derived constructor binds outer this"),
    Case("class B{} class D extends B{constructor(){try{return 42}catch(e){return {}}}} try{new D()}catch(e){e.name}", "derived constructor primitive return throws TypeError in caller"),
    Case("class B{} class D extends B{constructor(){return {custom:1}}} new D().custom", "derived constructor object return without super()"),
    Case("class B{} class D extends B{constructor(){return}} try{new D()}catch(e){e.name}", "derived constructor undefined return without super() throws ReferenceError"),
    Case("class B{constructor(){this.n=(this.n||0)+1}} class D extends B{constructor(){super();try{super()}catch(e){this.err=e.name}}} var d=new D();[d.n,d.err].join(',')", "duplicate super() runs parent constructor then throws ReferenceError"),
    Case("class B{} class D extends B{constructor(){var s=0;try{delete super[s++]}catch(e){return {s:s,e:e.name}}}} var r=new D();r.s+':'+r.e", "delete super[expr] in derived constructor checks this TDZ before expr"),
    Case("class A extends null{constructor(){return {ok:1}}} new A().ok", "class extends null returns explicit object"),
    Case("class A extends null{constructor(){super()}} try{new A()}catch(e){e.name}", "class extends null throws TypeError on super()"),
    Case("try{(class A extends 123{})}catch(e){e.name}", "class extends non-constructor throws TypeError"),
    Case("try{(class A extends (()=>{}) {})}catch(e){e.name}", "class extends arrow throws TypeError"),
    Case("try{(class A extends (function(){}).bind(null) {})}catch(e){e.name}", "class extends bound function missing prototype throws TypeError"),
    Case("class A{} try{A()}catch(e){e.name}", "named class invoked without new throws TypeError"),
    Case("const C=class{}; try{C()}catch(e){e.name+':'+C.name}", "anonymous class expression invoked without new and named C"),
    Case("class A{constructor(){this.nt=new.target}} class B extends A{} [new A().nt===A,new B().nt===B,Reflect.construct(A,[],B).nt===B].join(',')", "new.target and Reflect.construct across class hierarchy"),
    Case("class List extends Array{sum(){return this.reduce((a,b)=>a+b,0)}} var l=new List(1,2,3);[l instanceof List,l instanceof Array,l.length,l.sum(),new List(3).hasOwnProperty(0)].join(',')", "class extends Array preserves length, methods, and holes"),
    Case("class MyErr extends Error{} var e=new MyErr('boom');[e instanceof MyErr,e instanceof Error,e.message].join(',')", "class extends Error"),
    Case("class A{static s(){return 1}} class B{static s(){return 2}} class C extends A{static g(){return super.s()}} var x=C.g();Object.setPrototypeOf(C,B);x+':'+C.g()", "static method super follows dynamic constructor prototype"),
    Case("class A{constructor(a,b){this.s=a+b}} var B=A.bind(null,10);class D extends B{constructor(x){super(x);this.y=1}} var d=new D(5);[d instanceof D,d instanceof A,d.s,d.y].join(',')", "class extends bound constructor"),
    Case("var P=new Proxy(class{constructor(x){this.x=x}},{});class D extends P{y=2} var d=new D(3);d.x+':'+d.y", "class extends Proxy constructor"),
    # Descriptors, TDZ, naming, fields, static blocks:
    Case("class A{m(){} get g(){return 1} set g(v){} static sm(){} static get sg(){return 2} static set sg(v){}} var d1=Object.getOwnPropertyDescriptor(A,'prototype');var d2=Object.getOwnPropertyDescriptor(A.prototype,'constructor');var d3=Object.getOwnPropertyDescriptor(A.prototype,'m');var d4=Object.getOwnPropertyDescriptor(A.prototype,'g');var d5=Object.getOwnPropertyDescriptor(A,'sm');var d6=Object.getOwnPropertyDescriptor(A,'sg');[d1.writable,d1.enumerable,d1.configurable,d2.writable,d2.enumerable,d2.configurable,d3.writable,d3.enumerable,d3.configurable,typeof d4.get,typeof d4.set,d4.enumerable,d4.configurable,d5.writable,d5.enumerable,typeof d6.get,typeof d6.set].join(',')", "class prototype, constructor, method, and accessor descriptors"),
    Case("{var r;try{new A()}catch(e){r=e.name}class A{} r}", "block class declaration TDZ"),
    Case("class C{static m(){try{C=1;return 'ok'}catch(e){return e.name}}} C.m()", "class inner name binding is immutable const"),
    Case("var k=Symbol('tag');var o1={a:class{static name(){}}};var o2={[k]:class{static name(){}}};var o3={[k]:class{static name='f'}};[typeof o1.a.name,o2[k].name,o3[k].name].join(',')", "class SetFunctionName vs static method and static field name"),
    Case("class C{static get [Symbol.toStringTag](){return 'C'}} C.toString().indexOf('class C')===0", "Function.prototype.toString preserves class source"),
    Case("try{(class A{static ['proto'+'type']=1})}catch(e){e.name}", "computed static field named prototype throws TypeError"),
    Case("class B{static sm(){return 10} m(){return 20}} class D extends B{static a=1;static{this.b=this.a+super.sm()}static c=()=>super.sm()+this.b;f=super.m()+1;g=()=>super.m()+this.f} var d=new D();[D.a,D.b,D.c(),d.f,d.g()].join(',')", "static fields, static blocks, instance fields, and super in arrows"),
    Case("class A{f=Object.freeze(this);g=1} try{new A()}catch(e){e.name}", "public field on frozen instance throws TypeError"),
    Case("var traps=[];var P=class{constructor(){return new Proxy({},{defineProperty(t,k,d){traps.push(k);return Reflect.defineProperty(t,k,d)}})}};class D extends P{x=42} new D();traps.join(',')", "public field on Proxy invokes defineProperty trap"),
    Case("var sk=Symbol('fn');class A{[sk]=()=>{};a=function(){}} var a=new A();[a[sk].name,a.a.name].join(',')", "instance field initializers infer computed symbol and static names"),
    Case("class A{x=new.target;static s=new.target} [new A().x,A.s].map(v=>String(v)).join(',')", "new.target is undefined inside instance and static field initializers"),
    # Private members, #in, accessor fields, nested shadowing, GC, cross-engine:
    Case("class A{#x=10;static #s=20;get #y(){return this.#x+1}set #y(v){this.#x=v}#m(d){return this.#y+d}run(){return [this.#m(5),(this.#y=30),this.#x,A.#s,#x in this,#s in A,#x in {}].join(',')}} new A().run()", "private fields, methods, accessors, static private, and #in"),
    Case("class A{#x=1;check(o){try{return o.#x}catch(e){return e.name}}} new A().check({})+':'+new A().check(null)", "private read missing brand or null throws TypeError"),
    Case("class A{#x=1;write(o){try{o.#x=2;return 'ok'}catch(e){return e.name}}} new A().write({})+':'+new A().write(null)", "private write missing brand or null throws TypeError"),
    Case("class A{#m(){} tryWrite(){try{this.#m=1;return 'ok'}catch(e){return e.name}}} new A().tryWrite()", "writing private method throws TypeError"),
    Case("class A{get #g(){return 1} tryWrite(){try{this.#g=2;return 'ok'}catch(e){return e.name}}} new A().tryWrite()", "writing getter-only private accessor throws TypeError"),
    Case("class A{#x=1;inc(){this.#x+=4;return [this.#x++,this.#x,++this.#x].join(',')}} new A().inc()", "private compound assignment and updates"),
    Case("class A{#x=0;log(){this.#x||=5;this.#x&&=8;return this.#x}} new A().log()", "private logical assignments"),
    Case("class A{#x=0;#y=0;destr(){[this.#x,this.#y]=[3,4];({a:this.#x}={a:9});return this.#x+this.#y}} new A().destr()", "array and object destructuring assignment to private members"),
    Case("class A{#x=0;run(){var out=[];for(this.#x of [10,20])out.push(this.#x);return out.join(',')}} new A().run()", "for-of target private member"),
    Case("class A{#x=1;inPrim(){try{return #x in 1}catch(e){return e.name}}} new A().inPrim()", "private #in on primitive throws TypeError"),
    Case("class A{f=Object.freeze(this);#x=7;getX(){return this.#x}} new A().getX()", "private field installs on frozen instance"),
    Case("class Outer{#a=1;#b=2;test(){class Inner{#a=10;read(o){return this.#a+':'+o.#b}}return new Inner().read(this)}} new Outer().test()", "nested class shadows #a and reads outer #b"),
    Case("class A{accessor x=1;static accessor y=2} var a=new A();var r1=a.x+':'+A.y;a.x=5;A.y=9;r1+'|'+a.x+':'+A.y", "auto-accessor class fields desugar to private backing slots"),
    Case("function mk(){return class{#x=1;get(){return this.#x}}} var C1=mk(),C2=mk();var c1=new C1(),c2=new C2();try{c1.get.call(c2)}catch(e){e.name}", "two evaluations of one class expression have distinct private brands"),
    Case("class A{static #s=1;static getS(){return this.#s}} class B extends A{} try{B.getS()}catch(e){e.name}", "subclass does not inherit static private brand"),
    Case("class B{constructor(a){this.a=a}} class D extends B{x=(gc(),this.a+1);constructor(a){super((gc(),a*2))}} var d=new D(6);d.a+':'+d.x", "GC during super() arguments and field initializers"),
    Case("var AstBase=(0,eval)('(class{constructor(x){this.x=x}f=9})');class VmSub extends AstBase{g=3} var s=new VmSub(4);[s.x,s.f,s.g].join(',')", "VM subclass extends AST base class"),
    # Phase 1771: regex literals, dynamic import(), and with statements.
    Case("/abc/gi.source + ':' + /abc/gi.flags", "regex literal source and flags"),
    Case("var a=[];for(var i=0;i<3;i++){var r=/a/g;a.push(r.lastIndex);r.exec('aa')}a.join(',')", "regex literal creates a fresh RegExp per evaluation"),
    Case("'hello123'.match(/(\\w+?)(\\d+)/)[2] + '|' + /(?<grp>\\d+)/.exec('ab42cd').groups.grp", "regex capture and named capture groups"),
    Case("new RegExp(/foo/g, 'i').flags + ':' + /^[a-z]+$/imu.flags.split('').sort().join('')", "RegExp constructor from literal and flags ordering"),
    Case("typeof import('./a.js').then", "dynamic import() returns a Promise"),
    Case("var log=[];try{import({toString(){log.push('spec');return './m.js'}},{get with(){log.push('opts');return {}}})}catch(e){} log.join(',')", "dynamic import() converts specifier via ToString before evaluating options"),
    Case("var log=[];try{import({toString(){log.push('s');throw 'stop'}},{get with(){log.push('o');return {}}})}catch(e){log.push(e)} log.join(',')", "dynamic import() ToString throw skips options"),
    Case("var p2;(function(){p2=import('./a.js',42)})();typeof p2.then", "dynamic import() with invalid options rejects rather than throwing synchronously"),
    Case("var o={spec:'./mod.js'};with(o){typeof import(spec)}", "dynamic import() inside with resolves specifier binding"),
    Case("var a=1,b=2,c=3;var o1={a:10,b:20},o2={b:200};var out=[];with(o1){out.push(a,b,c);with(o2){out.push(a,b,c);b=201;a=11;c=31}out.push(a,b,c)}out.concat([a,b,c,o1.a,o1.b,o2.b]).join(',')", "nested with lookup, mutation, and outer fallback"),
    Case("var proto={p:1,q:2};var obj=Object.create(proto);obj.q=20;var p=99;var out=[];with(obj){out.push(p,q);p=5;out.push(p,proto.p,Object.prototype.hasOwnProperty.call(obj,'p'))}out.concat([p]).join(',')", "with prototype lookup and own-property shadow on write"),
    Case("var out=[];with('hello'){out.push(length,toUpperCase())}with(3.5){out.push(toFixed(2))}with(true){out.push(valueOf())}for(var v of[null,undefined]){try{with(v){out.push('bad')}}catch(e){out.push(e.name)}}out.join(',')", "with ToObject boxing and TypeError on nullish"),
    Case("var find='outer',includes='inc',at='at',arr=[10,20];with(arr){push(30);[find,includes,at,length,join('-')].join(',')}", "Array.prototype[Symbol.unscopables] in with"),
    Case("var log=[];var a='oA',b='oB',c='oC',d='oD';var o={a:'iA',b:'iB',c:'iC',get [Symbol.unscopables](){log.push('u');return {a:1,b:0,c:false}}};var out=[];with(o){out.push(a,b,c,d)}out.concat([log.length]).join(',')", "custom Symbol.unscopables truthy/falsy and miss skip"),
    Case("var log=[];var p=new Proxy({a:1,[Symbol.unscopables]:{a:true}},{has(t,k){log.push(String(k));return k in t}});var a=99;with(p){[a,log.join(',')].join('|')}", "Proxy with has trap and Symbol.unscopables order"),
    Case("var log=[];var p=new Proxy({},{has(t,k){log.push('has:'+String(k));return false},get(t,k){log.push('get:'+String(k));return {}}});var z=7;with(p){[z,log.join(',')].join('|')}", "Proxy with miss does not inspect @@unscopables"),
    Case("var o={tag:'O',m(){'use strict';return this===o?this.tag:'bad'},t(s,v){'use strict';return (this===o)+':'+s[0]+v},'this':9};with(o){[m(),(m)(),(0,m).call(undefined),t`v=${42}`,this!==9].join(',')}", "with passes binding object as this for bare calls and tagged templates"),
    Case("var o={f(x){return this===o?x*2:-1},n:null};with(o){[f?.(21),n?.(1),(0,f)?.(3)].join(',')}", "with optional call preserves WithBaseObject"),
    Case("var log=[],u='oU';var o={get a(){log.push('a');return 1},get u(){log.push('u');return 2},[Symbol.unscopables]:{u:true}};with(o){[typeof a,typeof u,typeof missingXYZ].concat(log).join(',')}", "typeof inside with reads getters, respects unscopables, and suppresses missing"),
    Case("var o={x:1,u:2,[Symbol.unscopables]:{u:true}};Object.defineProperty(o,'nc',{value:3,configurable:false});var x='ox',u='ou';with(o){[delete x,'x' in o,x,delete nc,o.nc,delete u,o.u,delete missingXYZ].join(',')}", "delete inside with and fallback"),
    Case("(function(){var l=3;globalThis.del1771=2;with({}){return [delete l,delete del1771,delete missing1771,typeof del1771].join(',')}})()", "delete inside with falls back to local false and global delete"),
    Case("(function(){var o={x:10,a:1};with(o){var x=20;var y=30;var [a,b]=[100,200]}return [o.x,o.y,typeof x,x,y,o.a,o.b,typeof a,a,b].join(',')})()", "var hoisting and var destructuring inside with"),
    Case("var o={x:10};with(o){let x=99;var r1=x}[r1,o.x].join(',')", "lexical let inside with shadows binding object"),
    Case("let td=1;with({}){try{td}catch(e){e.name}let td=2}", "TDZ let inside with throws ReferenceError"),
    Case("var o={a:77};with(o){try{((a=a)=>a)()}catch(e){e.name}}", "parameter default TDZ inside with"),
    Case("var o={a:77};with(o){try{throw {}}catch({a=a}){'bad'}}", "destructuring catch default TDZ inside with"),
    Case("var o={x:1};with(o){x=(delete o.x,42)}[o.x,typeof x].join(',')", "with assignment resolves target reference before RHS runs"),
    Case("var o={x:1};var f;with(o){f=function(){'use strict';return x=(delete o.x,42)}}try{f()}catch(e){e.name}", "strict assignment throws ReferenceError when with property deleted before PutValue"),
    Case("var o={};Object.defineProperty(o,'ro',{value:1,writable:false});var f;with(o){f=function(){'use strict';ro=2}}try{f()}catch(e){e.name}", "strict assignment throws TypeError on non-writable with property"),
    Case("var o={x:5,f:0,t:1,z:null};with(o){x+=3;[x++,++x,x--,x,f||=7,t&&=9,z??=11,f&&=99,o.x,o.f,o.t,o.z].join(',')}", "compound, logical, and update operators on with bindings"),
    Case("(function(){var y=10;return (function(){with({}){return [y++,++y,y--,y,(y+=3),(y||=99),(y&&=7),y].join(',')}})()})()", "compound, logical, and update operators inside with falling back to upvalue"),
    Case("var o={a:0,b:0,r:0};with(o){[a,b,...r]=[10,20,30,40];({x:a=7,b}={x:undefined,b:8});[o.a,o.b,o.r.join('-')].join(',')}", "array and object destructuring assignment into with bindings"),
    Case("var o={k:0},res=[];with(o){for(k in{a:1,b:2})res.push(o.k);for(k of[3,4])res.push(o.k)}res.join(',')", "for-in and for-of identifier targets inside with"),
    Case("function mk(o){with(o){return ()=>++c}}var box={c:10};var inc=mk(box);[inc(),inc(),box.c].join(',')", "closure outliving with captures with binding"),
    Case("var C;with({baseVal:7}){C=class{v=baseVal;m(){return baseVal+1}}}var c=new C();c.v+','+c.m()", "class field and method inside with capture with object"),
    Case("(function(x){var f;with({x:100}){f=()=>x}return [x,f()].join(',')})(5)", "with closure skips shadowed outer binding and captures with"),
    Case("(function(){var o1={a:1,b:2};with(o1){let a=100;return (function(){with({b:20}){return a+b}})()}})()", "with depth boundary: inner local inside outer with bypasses outer with"),
    Case("(function f(){var o={f:99};with(o){return typeof f+':'+f}})()+'|'+(function f(){var o={f:99};with(o){var g=function f(){return typeof f+':'+(()=>typeof f)()};return g()}})()", "NFE self-name shadows enclosing NFE and outer with scopes"),
    Case("(function(){var o={arguments:55};return (()=>arguments)(1,2)+':'+(()=>{with(o){return arguments}})()})()", "arrow arguments inside with vs outer arguments"),
    Case("(function(){var o={f:99};with(o){{function f(){return 2}}}return typeof f+','+o.f})()", "Annex B block function inside with"),
    Case("5;with({}){}", "script completion: empty with body folds to undefined"),
    Case("5;with({a:3}){a}", "script completion: non-empty with body preserves value"),
    Case("5;with({}){var q1771=1}", "script completion: declaration-only with body yields undefined"),
    Case("5;while(true){9;with({}){break}}", "script completion: break inside with inside while resets completion"),
    Case("5;lbl:{9;with({}){break lbl}}", "script completion: break inside with inside labeled block settles"),
    Case("5;lbl:with({}){9;break lbl}", "script completion: labeled with preserves value on break"),
    Case("(function(){var f;for(var i=0;i<1;i++){var o={x:10};with(o){try{break}finally{f=()=>x}}}return f()})()", "closure capturing with inside try/finally across break"),
    Case("(function(k){var o={x:7};switch(k){case 1:with(o){if(x===7)break}return 0}return 42})(1)", "break out of with inside switch"),
]

# The compiler refuses these. Kept here so the count of what is left has a
# number, and so the day one of them starts working shows up as a failure
# rather than as silence.
REFUSES: list[Case] = [
    # Four `delete super` cases moved to AGREES in Phase 1727 alongside classes,
    # super/[[HomeObject]], and private members.
    # Eight cases left this list on 4 December 2026, when Phase 747 made a
    # duplicate lexical declaration a parse-time SyntaxError. Each named a name
    # twice — `catch([a]){let a=3}` and its six relatives — so the **parser**
    # now refuses it before either path is reached, and both paths answer the
    # same `Identifier 'a' has already been declared`. They are gone rather
    # than rewritten because there is nothing left for this list to say about
    # them: what they were here for (a compiler refusal to one day remove) is
    # no longer a compiler question. Phase 747's suite in `tests/suites/747-*`
    # and the six suites beside it hold the rule on the compiler's side.
    # Forty-three former REFUSES entries moved to AGREES in Phase 936 when blocks,
    # function bodies, for-heads, and destructuring catch parameters predeclared
    # their lexicals in TDZ.
    # One rest spread source case moved to AGREES in Phase 1429.
    Case("var x=1;try{throw [2]}catch([x]){eval(\"x\")}", "direct eval cannot see catch local"),
    Case("var x=1;try{throw {x:2}}catch({x}){eval(\"x\")}", "direct eval cannot see object catch local"),
    # Three catch/finally closure cases moved to AGREES in Phase 1410.
    # Three script try/catch/finally jump cases moved to AGREES in Phase 1369.
    # Eighteen closure and named-function-expression cases moved to AGREE in
    # Phase 1312 when the VM gained upvalue cells.
]


# Phase 747 made these invalid programs early errors rather than compiler
# refusal witnesses. test_bytecode_probe.py checks both paths and Node.
EARLY_ERRORS: list[Case] = [
    Case("try{throw [1]}catch([a]){const a=3;a}", "const same scope"),
    Case("try{throw [1]}catch([a]){{var [...a]=[3];a}}", "var rest redeclaration"),
    Case("try{throw [1]}catch([a]){let [...a]=[3];a}", "rest same catch scope"),
    Case("try{throw [1]}catch([a]){{var [a]=[3];a}}", "var conflict"),
    Case("try{throw [1]}catch([a]){{var a=3;a}}", "nested var redeclaration"),
    Case("try{throw [1,2]}catch([a,a]){a}", "duplicate array catch names"),
    Case("try{throw [1]}catch([a]){let a=3;a}", "catch body lexical redeclaration"),
    Case("try{throw [1]}catch([a]){var a=3;a}", "catch body var redeclaration"),
]


def run_probe(probe: str, source: str) -> dict[str, str]:
    """The two answers: ok/err:<type>:<text>, compile or unprintable."""
    finished = subprocess.run(
        [probe, "-e", source],
        capture_output=True,
        text=True,
        timeout=60,
        check=False,
    )
    answers: dict[str, str] = {}
    # Only LF frames the ASCII protocol. splitlines() would silently split on
    # raw CR, U+0085 or U+2028 before the payload validator could reject them.
    for line in finished.stdout.split("\n"):
        try:
            read = parse_line(line)
        except ValueError as error:
            raise RuntimeError(f"the probe returned a malformed payload: {line!r}") from error
        if read is not None:
            if read[0] in answers:
                raise RuntimeError(f"the probe returned duplicate {read[0]} answers")
            answers[read[0]] = read[1]
    if finished.returncode != 0:
        raise RuntimeError(f"the probe exited {finished.returncode}: {finished.stderr.strip()}")
    if set(answers) != {"ast", "vm"}:
        raise RuntimeError(f"the probe returned incomplete answers: {answers!r}")
    return answers


def is_refusal(answer: str) -> bool:
    """True when the message is the bytecode compiler declining to compile.

    These are the words `BytecodeCompiler` refuses in. Anything else that
    comes out of the VM is a disagreement to be looked at, not a refusal to be
    counted, so the list is explicit rather than a substring guess.
    """
    if not answer.startswith("compile:"):
        return False
    text = answer[len("compile:"):]
    return any(
        marker in text
        for marker in (
            "not supported by the bytecode compiler",
            "in bytecode compiler",
            "via AST interpreter",
            "Function-scoped var",
        )
    )


def is_unprintable(answer: str) -> bool:
    """A failed observation is not evidence of either agreement or refusal."""
    return answer.startswith("unprintable:")


def display_payload(text: str) -> str:
    """Render decoded bytes without control characters or ambiguous escapes."""
    pieces = []
    for byte in text.encode("utf-8", "surrogateescape"):
        if byte == 0x5c:
            pieces.append(r"\\")
        elif byte == 0x0a:
            pieces.append(r"\n")
        elif byte == 0x0d:
            pieces.append(r"\r")
        elif 0x20 <= byte <= 0x7e:
            pieces.append(chr(byte))
        else:
            pieces.append(f"\\x{byte:02X}")
    return "".join(pieces)


def described(answer: str) -> str:
    """Describe a value, runtime throw, compilation error, or failed observation."""
    if is_unprintable(answer):
        return "unprintable " + display_payload(answer[len("unprintable:"):])
    if answer.startswith(("ok:", "err:")):
        status, kind, text = answer.split(":", 2)
        return ("threw " if status == "err" else "") + kind + ": " + display_payload(text)
    if answer.startswith("compile:"):
        return "compile error: " + display_payload(answer[len("compile:"):])
    return "unknown: " + display_payload(answer)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("probe", nargs="?", help="the bytecode_probe binary")
    parser.add_argument("--list", action="store_true", help="print every case and exit")
    parser.add_argument("--dump", action="store_true", help="print every answer, pass or fail")
    parser.add_argument("--self-test", action="store_true", help="check this script's reading only")
    args = parser.parse_args(argv[1:])

    if args.self_test:
        # The reading of the probe's output, on fixed texts. The failure this
        # guards against is a harness that compares nothing and says "ok".
        lines = {
            "ast threw native RangeError: Maximum call stack size exceeded": (
                "ast", "err:native:RangeError: Maximum call stack size exceeded"),
            "vm value number 42": ("vm", "ok:number:42"),
            "ast value number-negative-zero 0": ("ast", "ok:number-negative-zero:0"),
            "vm threw number-negative-zero 0": ("vm", "err:number-negative-zero:0"),
            "vm value number 0": ("vm", "ok:number:0"),
            "ast value bigint 42": ("ast", "ok:bigint:42"),
            "vm threw bigint 9007199254740993": ("vm", "err:bigint:9007199254740993"),
            "ast value string ": ("ast", "ok:string:"),
            "vm value null null": ("vm", "ok:null:null"),
            "vm compile-error Function-scoped var is not supported": (
                "vm", "compile:Function-scoped var is not supported"),
            "vm threw string not supported by the bytecode compiler": (
                "vm", "err:string:not supported by the bytecode compiler"),
            "ast compile-error not supported by the bytecode compiler": None,
            "ast value-unprintable conversion": ("ast", "unprintable:value:conversion"),
            "vm threw-unprintable TypeError: bad": ("vm", "unprintable:threw:TypeError: bad"),
            r"ast value string a\nb": ("ast", "ok:string:a\nb"),
            r"vm threw string a\\nb": ("vm", r"err:string:a\nb"),
            r"vm value string \xC3\xA9\x00": ("vm", "ok:string:é\0"),
            r"ast value string \xFF": ("ast", "ok:string:\udcff"),
            "vm threw string the ast value 99 was wrong": ("vm", "err:string:the ast value 99 was wrong"),
            "nonsense": None,
        }
        for line, expected in lines.items():
            got = parse_line(line)
            if got != expected:
                print(f"self-test: {line!r} read as {got!r}, expected {expected!r}")
                return 1
        for invalid in (r"\q", r"\x00\x2F", r"\x0A", r"\x0a", "é", "\\"):
            try:
                decode_payload(invalid)
            except ValueError:
                continue
            print(f"self-test: invalid payload accepted: {invalid!r}")
            return 1
        if not is_refusal("compile:This form is not supported by the bytecode compiler") or \
           is_refusal("err:string:This form is not supported by the bytecode compiler") or \
           is_refusal("compile:unrelated compilation failure"):
            print("self-test: compiler refusal and runtime throw classification failed")
            return 1
        print(f"verify_bytecode_agreement: self-test ok ({len(lines)} readings and refusal classification)")
        return 0

    if args.list:
        for case in AGREES:
            print(f"agrees  {case.source:60s}  {case.note}")
        for case in REFUSES:
            print(f"refuses {case.source:60s}  {case.note}")
        print(f"\n{len(AGREES)} must agree, {len(REFUSES)} still refused")
        return 0

    probe = args.probe or shutil.which("bytecode_probe")
    if not probe:
        print("verify_bytecode_agreement: no probe binary (pass one, or build it)", file=sys.stderr)
        return 2

    failures = 0
    print(f"agreement: {len(AGREES)} case(s) both paths must answer alike")
    for case in AGREES:
        answers = run_probe(probe, case.source)
        ast, vm = answers.get("ast", "err:no answer"), answers.get("vm", "err:no answer")
        if args.dump:
            print(f"  {case.source:58s} ast={described(ast):24s} vm={described(vm)}")
        if ast != vm or is_unprintable(ast) or is_unprintable(vm):
            failures += 1
            print(f"  FAIL  {case.source}")
            print(f"        the tree-walker answers {described(ast)}")
            print(f"        the bytecode VM answers {described(vm)}")
    print(f"  {len(AGREES) - failures}/{len(AGREES)} agree")

    # The refusals are the work that is left, not a pass. Each line says what is
    # refused; a case that has started agreeing is reported so the list shrinks.
    still_refused = 0
    inconclusive = 0
    fixed: list[Case] = []
    for case in REFUSES:
        answers = run_probe(probe, case.source)
        ast, vm = answers.get("ast", "err:no answer"), answers.get("vm", "err:no answer")
        # A refusal is the *compiler* saying so, which it does in one of a few
        # fixed ways. Matching on "bytecode compiler" alone missed the switch,
        # whose message is "Switch compiled via AST interpreter", and the run
        # then read a refusal as a disagreement. The forms are listed rather
        # than guessed, and a message that is none of them is a disagreement --
        # which is the safe way round.
        if is_unprintable(ast):
            inconclusive += 1
            print(f"  FAIL  {case.source} -- tree-walker completion is {described(ast)}")
            continue
        if is_refusal(vm):
            still_refused += 1
            if args.dump:
                print(f"  refused  {case.source:56s} {described(vm)}")
            continue
        fixed.append(case)
        if ast == vm:
            print(f"  AGREES NOW  {case.source}")
            print(f"        {case.note} was refused and now answers {described(vm)};")
            print(f"        move the case to the agreeing list")
        else:
            print(f"  FAIL  {case.source} -- the VM compiles it and answers {described(vm)},")
            print(f"        where the tree-walker answers {described(ast)}")

    print(f"  {still_refused}/{len(REFUSES)} still refused, {len(fixed)} no longer refused" +
          (f", {inconclusive} inconclusive" if inconclusive else ""))

    if failures or fixed or inconclusive:
        print(f"\nverify_bytecode_agreement: {failures + len(fixed) + inconclusive} failure(s)")
        return 1
    print("\nverify_bytecode_agreement: 0 failure(s)")
    return 0


def decode_payload(text: str) -> str:
    """Read the probe's canonical ASCII byte encoding without losing bytes."""
    data = bytearray()
    i = 0
    while i < len(text):
        c = ord(text[i])
        if 0x20 <= c <= 0x7e and c != 0x5c:
            data.append(c)
            i += 1
            continue
        if c != 0x5c or i + 1 >= len(text):
            raise ValueError("invalid character or truncated escape")
        kind = text[i + 1]
        if kind in ("\\", "n", "r"):
            data.append({"\\": 0x5c, "n": 0x0a, "r": 0x0d}[kind])
            i += 2
        elif kind == "x" and i + 3 < len(text):
            digits = text[i + 2:i + 4]
            if any(c not in "0123456789ABCDEF" for c in digits):
                raise ValueError("invalid hex escape")
            byte = int(digits, 16)
            if byte in (0x0a, 0x0d) or 0x20 <= byte <= 0x7e:
                raise ValueError("noncanonical hex escape")
            data.append(byte)
            i += 4
        else:
            raise ValueError("invalid escape")
    return data.decode("utf-8", "surrogateescape")


def parse_line(line: str) -> tuple[str, str] | None:
    """What `run_probe` makes of one line of the probe's output.

    The form is `<side> <status> <text>`: side first, status always the second
    word. An earlier form put the side second, and a compiler message that
    itself began "vm " was then read as a second answer, so a refusal could be
    counted as an agreement. The status being a fixed second word is what makes
    that impossible rather than unlikely.
    """
    parts = line.split(" ", 2)
    if len(parts) < 2 or parts[0] not in ("ast", "vm"):
        return None
    side, status = parts[0], parts[1]
    if status not in ("value", "threw", "compile-error", "value-unprintable", "threw-unprintable"):
        return None
    if status == "compile-error" and side != "vm":
        return None
    encoded = parts[2] if len(parts) > 2 else ""
    if status in ("value", "threw"):
        kind, separator, payload = encoded.partition(" ")
        allowed = {"undefined", "null", "boolean", "number", "number-negative-zero", "bigint", "string", "object", "function", "symbol"}
        if status == "threw":
            allowed.add("native")
        if not separator or kind not in allowed:
            raise ValueError("missing or unknown completion type")
        text = decode_payload(payload)
        # The special tag retains String(-0) == "0" and is not a second
        # spelling for other numbers; accepting one would hide protocol bugs.
        if kind == "number-negative-zero" and text != "0":
            raise ValueError("negative zero must stringify as 0")
        return (side, ("ok:" if status == "value" else "err:") + kind + ":" + text)
    text = decode_payload(encoded)
    if status == "compile-error" and side == "vm":
        return (side, "compile:" + text)
    if status in ("value-unprintable", "threw-unprintable"):
        return (side, "unprintable:" + status.removesuffix("-unprintable") + ":" + text)
    return None


if __name__ == "__main__":
    sys.exit(main(sys.argv))
