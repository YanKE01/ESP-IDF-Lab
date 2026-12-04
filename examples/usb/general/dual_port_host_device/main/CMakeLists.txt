idf_component_register(SRCS "dual_port_main.c" "fs_host.c" "hs_device.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_driver_gpio)
