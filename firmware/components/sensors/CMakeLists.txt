idf_component_register(
    SRCS "sensors.c" "dht11.c"
    INCLUDE_DIRS "include"
    REQUIRES common esp_driver_gpio esp_adc esp_timer
)
