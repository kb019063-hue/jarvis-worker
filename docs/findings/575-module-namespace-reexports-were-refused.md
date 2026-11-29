# Finding 575: Namespace re-exports were refused

## What was wrong

`WorkerModuleLoader` rejected `export * as ns from './mod.js'` even though it already supported both namespace imports and named re-exports. The unsupported form is not equivalent to `export *`: it creates one export whose value is the dependency's namespace object, including its `default` binding.

## What changed

The transform records the declaration as a generated namespace import and exports that local binding under the requested name. The existing live export getter preserves the same namespace object through a subsequent named re-export. The `export *` path remains unchanged.

## Verification

The regression `module_namespace_reexports_are_live` passes in `tests/suites/575-module-namespace-reexports.cpp`. It checks both namespace identity and a changed exported `let` value after a call through the re-exported namespace, as well as `default`, own export keys, and import immutability.

## What remains open

This fix does not implement cycles, dynamic imports, `import.meta`, top-level `await`, the complete exotic semantics of module namespace objects, or module scripts.
