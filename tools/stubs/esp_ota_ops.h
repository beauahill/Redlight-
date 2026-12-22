#pragma once
#include <stdint.h>
#define ESP_IMAGE_HEADER_MAGIC 0xE9
#define ESP_APP_DESC_MAGIC_WORD 0xABCD5432
#define CONFIG_IDF_FIRMWARE_CHIP_ID 0x000D
struct esp_partition_t {};
inline const esp_partition_t *esp_ota_get_next_update_partition(void *) { static esp_partition_t p; return &p; }
