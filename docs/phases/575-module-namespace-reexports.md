# Phase 575: Namespace re-exports in module workers

## What was wrong

The module-worker static source transformer understood `export * from`, which republishes the dependency's named exports, but rejected the different grammar form `export * as ns from`. A module that wanted to expose its dependency's complete namespace under one export could not load. Treating the form as `export *` would also be wrong: the namespace export is one binding, and that namespace includes the dependency's `default` export.

## What changed

The static transform now parses `export * as name from 'specifier'` as a namespace import with a fresh generated local binding and an ordinary exported binding. The existing dependency loader resolves that binding to the dependency's live module namespace, and the export getter carries the same namespace object through further named re-exports. Plain `export *` is unchanged.

The standalone regression exercises the syntax in a module-worker graph, forwards the namespace through another module, and checks namespace identity, live values after mutation, the included `default`, the single exported key on the re-exporting module, and immutable import assignment.

## Verification

`LITEBIRD_SUITE_SHARD=1/3 LITEBIRD_SUITE_CUTS=module_namespace_reexports_are_live,color_parsing ./build/test_suite` passes: 1 of 605 engine suites. Node v22.22.3 prints the matching oracle result: `{"before":1,"after":2,"same":true,"forwardedSame":true,"defaultValue":"source-default","namespaceKeys":"bump,default,value","reexportKeys":"everything","assignment":"TypeError"}`.

## What remains open

This adds no other module-record behavior: cycles, dynamic `import()`, `import.meta`, top-level `await`, full module namespace exotic-object behavior, and module `<script>` support remain outside this phase.
