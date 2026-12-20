idf_component_register(
    SRCS "alarm.c" "alarm_logic.c"
    INCLUDE_DIRS "include"
    REQUIRES common esp_driver_gpio
)
