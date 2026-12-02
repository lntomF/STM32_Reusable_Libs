/* App/Inc/boot_meta.h */
#ifndef BOOT_META_H
#define BOOT_META_H

#include <stdint.h>
#include <stdbool.h>

#define BOOT_META_MAGIC     0x424D4554UL /* "BMET" */

typedef struct __attribute__((packed)) {
    uint32_t magic;       /* 0x00: "BMET"（写入时最后落盘，保证半写状态不被误认） */
    uint32_t seq;         /* 0x04: 每次变更严格 +1 的单调序号 */
    uint32_t active_slot; /* 0x08: 当前激活启动槽 SLOT_A(0) 或 SLOT_B(1) */
    uint32_t crc32;       /* 0x0C: 对前 12 字节 (magic..active_slot) 计算 CRC32 */
} boot_meta_t;

bool BootMeta_Load(boot_meta_t *out_meta);
bool BootMeta_Save(uint32_t active_slot);

#endif /* BOOT_META_H */