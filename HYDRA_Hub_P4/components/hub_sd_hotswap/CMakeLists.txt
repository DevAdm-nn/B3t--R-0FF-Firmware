idf_component_register(SRCS "hub_sd_hotswap.c"
                    INCLUDE_DIRS "include"
                    REQUIRES driver fatfs sdmmc esp_vfs_fat)
