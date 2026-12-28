# Three of a function's scope: the inner of two block functions of one name does not reach the function, a block function named `arguments` does not replace the object, and a default parameter's closure does not see what the body assigns

Found by the landing session on 8 December 2026 on the page that tried #958
(a function declared in a block is hoisted; Fulmar) after it was merged: 76
programs, each as a function body and evaluated as a script, in Chromium
158, on `main` before #958 (`161a6a2`) and after (`0870c98`). 118 of 152
answers were Chromium's before and 149 after, none lost. These three were
wrong before and are wrong now.

| the program | here | Chromium 158 |
| :--- | :--- | :--- |
| `(function () { { function f() { return 1; } { function f() { return 2; } } } return f(); })()` | `1` | `2` |
| `(function () { { function arguments() {} } return typeof arguments; })(1)` | `"object"` | `"function"` |
| `(function (a, b = () => a) { a = 2; return [a, b()]; })(1)` | `[2,1]` | `[2,2]` |

The first two are of the same rule as #958's: a function declared in a
block is also a `var` of the function around it, and here the inner of two
of one name, and one named `arguments`, are not. The third is of a
parameter with a default: the closure in the default and the body share the
parameter `a` when the body declares no `var a` of its own, and here the
closure keeps the argument's first value.

Phase 988 took all three: an enclosing block's function no longer blocks a
nested install (only a lexical does, and the inner block's install runs
later), `arguments` is blocked only by a *parameter* of that name, and the
body's variable environment chains to the parameters instead of copying
them — so the row's programs answer `2`, `"function"` and `[2,2]`, as
Chromium and Node do
([phase](../phases/988-what-a-block-installs-and-what-a-default-closure-sees.md),
[finding](../findings/988-the-inner-block-installed-nothing-the-arguments-object-kept-its-name-and-a-default-closure-copied.md)).

**Still open:** nothing.
