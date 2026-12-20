idf_component_register(
    SRCS "processing.c" "processing_core.c"
    INCLUDE_DIRS "include"
    REQUIRES common esp_timer
)
