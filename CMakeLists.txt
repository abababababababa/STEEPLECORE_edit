if(CONFIG_SHIELD_STEEPLING)
  zephyr_library()
  zephyr_library_sources(src/steepling_zeroshift.c)
endif()
