Single functions of f4_decomp, each as one `// @f4 <address>` part of its file, changed by hand for this port. `tools/fix.py` compiles them and they win over the big build's.
Most correct something that does not matter on x64 but does on ARM (a result declared void that a caller uses, an address passed as a small type) or that clang refuses.

`1401ef4e0`, `140208cc0`, `1401fbf00` and `1401f49d0` ask `f4_place_in_red` (`src/f4_place.c`): placing in red in settlements.
