// Phase 682, finding 682: a script's completion is what ECMA-262's
// StatementList says it is — the last statement's own completion, with
// UpdateEmpty where the standard passes it — not the last expression value
// that happened to run. The bytecode VM and the tree-walker are held to the
// same answers, each read from Node before it was written here.
TEST(script_statement_completion) {
    auto same = [](const char* source, const char* expected) {
        TestPage walked;
        TestPage compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };

    // 14.6.2: an `if` arm that evaluated no expression answers `undefined`,
    // where the value before the `if` used to stand.
    same("eval('1;if(false){2}')", "undefined");
    same("eval('1;if(true){}')", "undefined");
    same("eval('1;if(true){;}')", "undefined");
    same("eval('1;if(true){var a=1}')", "undefined");
    same("eval('1;if(true){if(false){2}}')", "undefined");
    same("eval('1;if(true){2}')", "2");
    same("eval('1;if(false){2}else{3}')", "3");

    // 14.7.4: a loop answers with what its body wrote, or `undefined`.
    same("eval('1;while(false){2}')", "undefined");
    same("eval('1;for(;false;){2}')", "undefined");
    same("eval('1;do{}while(false)')", "undefined");
    same("eval('1;do 2;while(false)')", "2");
    same("eval('1;for(let j=0;j<1;j++)2')", "2");
    same("eval('1;for(var i=0;i<1;i++){}')", "undefined");

    // 14.12.11: the case block answers for itself. A clause that wrote nothing
    // is `undefined`, and the switch is not given back the value before it.
    same("eval('1;switch(5){case 1:2}')", "undefined");
    same("eval('1;switch(1){case 1:break}')", "undefined");
    same("eval('1;switch(1){case 1:}')", "undefined");
    same("eval('1;switch(1){}')", "undefined");
    same("eval('1;switch(1){case 1:2}')", "2");
    same("eval('1;switch(1){case 1:2;break;default:3}')", "2");
    same("eval('1;switch(1){case 1:2;default:3}')", "3");

    // 14.15.3: each arm of a `try` satisfies UpdateEmpty on its own, and a
    // finalizer that completes normally does not keep its value.
    same("eval('1;try{}finally{}')", "undefined");
    same("eval('1;try{}finally{2}')", "undefined");
    same("eval('1;try{2}finally{}')", "2");
    same("eval('1;try{2}finally{3}')", "2");
    same("eval('1;try{throw 2}catch(e){}')", "undefined");
    same("eval('1;try{throw 2}catch(e){3}')", "3");
    same("eval('1;try{var c=1}finally{}')", "undefined");

    // A catch arm that never ran contributes nothing: the try answers the
    // completion of its block, which the catch can no longer overwrite.
    same("eval('5;try{}catch(e){2}')", "undefined");
    same("eval('5;try{1}catch(e){2}')", "1");

    // 13.2.2 and 14.13: a block and a label answer with their last statement,
    // an `;` replaces nothing, and a `break` carries the value the statement
    // it left had already written.
    same("eval('1;{ }')", "1");
    same("eval('1;{;}')", "1");
    same("eval('1;{2;}')", "2");
    same("eval('1;{var d=1}')", "1");
    same("eval('1;;')", "1");
    same("eval('1;label: {}')", "1");
    same("eval('1;label: 2')", "2");
    same("eval('1;label:{2; break label}')", "2");
    same("eval('1;label:{2; if(true) break label}')", "undefined");
    same("eval('1;label:{2; {3; break label}}')", "3");
    same("eval('1;label:{2; try{}finally{}}')", "undefined");
    // No clause matched: the switch's empty answer, not the block's 2.
    same("eval('1;label:{2; switch(1){}}')", "undefined");

    // 14.11.2: a `with` answers from its own start too.
    same("eval('1;with({}){}')", "undefined");
    same("eval('1;with({a:1}){2}')", "2");

    // A function body still answers only `return`'s value: the completion slot
    // is the script's, and a call's value is `undefined` without a return.
    same("(function(){1;if(false){2}})()", "undefined");
    same("(function(){1;if(true){2}})()", "undefined");
    same("(function(){1;switch(5){case 1:2}})()", "undefined");
    same("(function(){if(true){return 4}return 5})()", "4");
}
