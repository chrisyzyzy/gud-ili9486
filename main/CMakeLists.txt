idf_component_register(
    SRCS main.c lcd.c screen.c ui.c usb_glue.c gud/gud.c gud/gud_driver.c gud/gud_lz4.c
    INCLUDE_DIRS . gud
    REQUIRES esp_lcd esp_driver_gpio esp_timer esp_hw_support
    PRIV_REQUIRES tinyusb
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error=format -Wno-unused-function)
