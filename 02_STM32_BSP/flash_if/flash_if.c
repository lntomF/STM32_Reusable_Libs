/* BSP/Src/flash_if.c */
#include "flash_if.h"
#include "board_config.h"
#include <string.h>

static void FlashIf_ClearErrors(void)
{
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
                           FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
}

/* STM32F411CEU6 512 KB 共 8 个不等长扇区 (Sector 0..7) */
static uint32_t FlashIf_GetSector(uint32_t addr)
{
    if (addr < 0x08004000UL) return FLASH_SECTOR_0; /* 16 KB */
    if (addr < 0x08008000UL) return FLASH_SECTOR_1; /* 16 KB */
    if (addr < 0x0800C000UL) return FLASH_SECTOR_2; /* 16 KB */
    if (addr < 0x08010000UL) return FLASH_SECTOR_3; /* 16 KB */
    if (addr < 0x08020000UL) return FLASH_SECTOR_4; /* 64 KB */
    if (addr < 0x08040000UL) return FLASH_SECTOR_5; /* 128 KB */
    if (addr < 0x08060000UL) return FLASH_SECTOR_6; /* 128 KB */
    return FLASH_SECTOR_7;                          /* 128 KB (0x08060000..0x0807FFFF) */
}

bool FlashIf_EraseRange(uint32_t start_addr, uint32_t byte_len)
{
    if ((byte_len == 0U) || (start_addr < MCU_FLASH_BASE) ||
        ((start_addr + byte_len) > (MCU_FLASH_BASE + MCU_FLASH_SIZE))) {
        return false;
    }

    HAL_FLASH_Unlock();
    FlashIf_ClearErrors();

    FLASH_EraseInitTypeDef erase = {0};
    uint32_t sector_error = 0U;

    uint32_t first_sec = FlashIf_GetSector(start_addr);
    uint32_t last_sec  = FlashIf_GetSector(start_addr + byte_len - 1UL);
    erase.TypeErase    = FLASH_TYPEERASE_SECTORS;
    erase.Banks        = FLASH_BANK_1;
    erase.Sector       = first_sec;
    erase.NbSectors    = (last_sec - first_sec) + 1UL;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3; /* 2.7V~3.6V 支持按 32 位字快速擦写 */

    HAL_StatusTypeDef st = HAL_FLASHEx_Erase(&erase, &sector_error);
    HAL_FLASH_Lock();
    return (st == HAL_OK);
}

bool FlashIf_Write(uint32_t dst_addr, const uint8_t *data, uint32_t len)
{
    if ((data == NULL) || ((dst_addr & 0x3UL) != 0UL)) {
        return false; /* 写入目标地址必须 4 字节对齐 */
    }

    HAL_FLASH_Unlock();
    FlashIf_ClearErrors();

    bool ok = true;
    for (uint32_t off = 0U; off < len; off += 4U) {
        uint32_t word = 0xFFFFFFFFUL; /* 末包不足 4 字节时用 0xFF 填充 */
        uint32_t copy_n = ((len - off) >= 4U) ? 4U : (len - off);
        memcpy(&word, &data[off], copy_n);

        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, dst_addr + off, word) != HAL_OK) {
            ok = false;
            break;
        }
        /* 回读校验确保字写入无误 */
        if (*(volatile uint32_t *)(dst_addr + off) != word) {
            ok = false;
            break;
        }
    }

    HAL_FLASH_Lock();
    return ok;
}

bool FlashIf_WriteWord(uint32_t dst_addr, uint32_t word)
{
    return FlashIf_Write(dst_addr, (const uint8_t *)&word, 4U);
}
