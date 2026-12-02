/* App/Inc/fw_image.h */
#ifndef FW_IMAGE_H
#define FW_IMAGE_H

#include "flash_map.h"
#include <stdint.h>
#include <stdbool.h>

#define FW_HEADER_MAGIC     0x46574844UL /* "FWHD" */
#define FW_HEADER_VERSION   1UL
#define FW_COMMIT_VALID     0x434F4D54UL /* "COMT"：仅在 CRC32 复算全部通过后最后写入 */

typedef struct __attribute__((packed)) {
    uint32_t magic;        /* 0x00: 固定魔数 "FWHD" */
    uint32_t header_ver;   /* 0x04: 包头格式版本 = 1 */
    uint32_t version;      /* 0x08: (major<<16)|(minor<<8)|patch */
    uint32_t link_addr;    /* 0x0C: App 向量表链接基址（如 0x08020200） */
    uint32_t image_size;   /* 0x10: 纯 App .bin 字节数 */
    uint32_t image_crc32;  /* 0x14: 纯 App .bin IEEE CRC32 */
    uint32_t target_slot;  /* 0x18: 目标槽位编号（单槽=0，Ch04 A=0 / B=1） */
    uint32_t header_crc32; /* 0x1C: 前 28 字节 (0x00..0x1B) 的 CRC32 */
    uint32_t commit_flag;  /* 0x20: .pkg 中为 0xFFFFFFFF，写完复算后落盘 FW_COMMIT_VALID */
    uint8_t  reserved[FW_HEADER_SIZE - 36U]; /* 补齐至 512 字节 */
} fw_header_t;

bool Boot_ValidateHeaderOnly(const fw_header_t *hdr, uint32_t expected_slot,
                             uint32_t expected_link_addr, uint32_t max_img_size);
bool Boot_ValidateSlot(uint32_t slot_base, uint32_t slot_size, uint32_t expected_slot);
bool Boot_JumpToApp(uint32_t app_vector_addr);

#endif /* FW_IMAGE_H */