# Portrait status screen for the Sofle's 128x32 SSD1306 OLED.
# Sources are added to ZMK's `app` target, the same way ZMK's own display
# widgets are, so they see ZMK's headers and LVGL.

if(CONFIG_SOFLE_PORTRAIT_OLED)
  target_sources(app PRIVATE
    src/custom_status_screen.c
    src/glyphs.c
    src/portrait.c
  )

  if(NOT CONFIG_ZMK_SPLIT OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    target_sources(app PRIVATE src/central_status.c)
  else()
    target_sources(app PRIVATE src/peripheral_status.c)
  endif()
endif()
