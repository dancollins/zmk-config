# Per-key RGB for the Sofle's SK6812 Mini-E chain, in place of ZMK's rgb_ug.
# Sources join ZMK's `app` target, like ZMK's own RGB code.

if(CONFIG_SOFLE_GLOW)
  target_sources(app PRIVATE
    src/glow.c
    src/behavior_glow.c
  )
endif()
