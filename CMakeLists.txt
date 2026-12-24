idf_component_register(
  SRCS "src/Tenbyo.cpp" "src/TenbyoEntry.cpp" "src/TenbyoQR.cpp" "src/TenbyoShell.cpp"
  INCLUDE_DIRS "src"
  REQUIRES esp_driver_gpio esp_driver_i2c)
