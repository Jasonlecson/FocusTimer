idf_component_register(
    SRCS "sys_init.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES
        esp_timer
        nvs_flash
        sdspi
        max98357
        st7305_2p9
        lvgl_user
        lvgl
        pinmap
        spi_shared_lock
        pcf85263a
        nvs_storage
        aw96103
        stcc4
        imu
        aw32001
        battery
)
