/* App/Src/boot_meta.c */
#include "boot_meta.h"
#include "flash_map.h"
#include "flash_if.h"
#include "crc32.h"
#include <string.h>

static bool BootMeta_IsBankValid(uint32_t bank_addr, boot_meta_t *out)
{
    boot_meta_t tmp;
    memcpy(&tmp, (const void *)bank_addr, sizeof(boot_meta_t));

    if (tmp.magic != BOOT_META_MAGIC) {
        return false;
    }
    if (tmp.active_slot >= SLOT_COUNT) {
        return false;
    }
    if (tmp.seq == 0xFFFFFFFFUL) {
        return false;
    }
    uint32_t calc = CRC32_Calc((const uint8_t *)&tmp, sizeof(boot_meta_t) - 4U);
    if (calc != tmp.crc32) {
        return false;
    }
    if (out != NULL) {
        *out = tmp;
    }
    return true;
}

/* 返回当前最新有效页索引（0=Bank0, 1=Bank1, -1=全空/首次出厂） */
static int BootMeta_FindNewestBank(boot_meta_t *out_meta)
{
    boot_meta_t m0, m1;
    bool v0 = BootMeta_IsBankValid(BOOT_META_BANK0_ADDR, &m0);
    bool v1 = BootMeta_IsBankValid(BOOT_META_BANK1_ADDR, &m1);

    if (v0 && v1) {
        if (m1.seq >= m0.seq) {
            if (out_meta != NULL) *out_meta = m1;
            return 1;
        } else {
            if (out_meta != NULL) *out_meta = m0;
            return 0;
        }
    } else if (v0) {
        if (out_meta != NULL) *out_meta = m0;
        return 0;
    } else if (v1) {
        if (out_meta != NULL) *out_meta = m1;
        return 1;
    }
    return -1;
}

bool BootMeta_Load(boot_meta_t *out_meta)
{
    if (out_meta == NULL) {
        return false;
    }
    int bank = BootMeta_FindNewestBank(out_meta);
    if (bank < 0) {
        /* 首次出厂双区全空：返回默认指向 SLOT_A，待首次写入落盘 */
        out_meta->magic       = BOOT_META_MAGIC;
        out_meta->seq         = 0U;
        out_meta->active_slot = SLOT_A;
        out_meta->crc32       = 0U;
        return false;
    }
    return true;
}

bool BootMeta_Save(uint32_t active_slot)
{
    if (active_slot >= SLOT_COUNT) {
        return false;
    }

    boot_meta_t cur;
    int cur_bank = BootMeta_FindNewestBank(&cur);
    uint32_t next_seq = (cur_bank < 0) ? 1UL : (cur.seq + 1UL);

    /* 严格“写另一区”：若当前有效在 Bank0 则擦写 Bank1；否则擦写 Bank0 */
    uint32_t dst_addr = (cur_bank == 0) ? BOOT_META_BANK1_ADDR : BOOT_META_BANK0_ADDR;
    uint32_t dst_size = (cur_bank == 0) ? BOOT_META_BANK1_SIZE : BOOT_META_BANK0_SIZE;

    boot_meta_t next_meta;
    next_meta.magic       = BOOT_META_MAGIC;
    next_meta.seq         = next_seq;
    next_meta.active_slot = active_slot;
    next_meta.crc32       = CRC32_Calc((const uint8_t *)&next_meta, sizeof(boot_meta_t) - 4U);

    /* 1. 只擦除未激活备份页（此刻原有效页毫发无损） */
    if (!FlashIf_EraseRange(dst_addr, dst_size)) {
        return false;
    }

    /* 2. 先写 offset +4 到末尾（seq, active_slot, crc32），保留 magic 为 0xFFFFFFFF */
    if (!FlashIf_Write(dst_addr + 4UL, ((const uint8_t *)&next_meta) + 4U,
                       sizeof(boot_meta_t) - 4U)) {
        return false;
    }

    /* 3. 最后一步写入 magic 字完成原子生效点 */
    if (!FlashIf_WriteWord(dst_addr, next_meta.magic)) {
        return false;
    }

    /* 4. 读回校验 */
    return BootMeta_IsBankValid(dst_addr, NULL);
}