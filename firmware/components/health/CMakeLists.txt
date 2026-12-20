idf_component_register(
    SRCS "health.c"
    INCLUDE_DIRS "include"
    REQUIRES common esp_driver_gpio esp_timer
)
