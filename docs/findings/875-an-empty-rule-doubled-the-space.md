# Finding 875 — an empty style rule doubled its internal separator

Both Chromium 158 and jsdom 31 serialize an empty CSSStyleRule as `p { }`;
the engine wrote `p {  }`, including after the final declaration was removed.
Each of two paths added its own space on both sides of the empty block.

Phase 875 uses one writer for direct and recursive style-rule reads and adds
the second separator only when the block contains declarations. On the
starting main, the rule-list differential's exact debt falls from 908 to 870;
see [phase 875](../phases/875-empty-style-rule-serialization.md) for reference
measurements, commands, and remaining limitations.
