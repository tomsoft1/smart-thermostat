"""Keep the precompiled Core 3.3.8 NimBLE host buffers in external RAM."""
Import("env")
env.Append(LINKFLAGS=["-Wl,--wrap=bt_osi_mem_calloc", "-Wl,--wrap=bt_osi_mem_malloc"])
