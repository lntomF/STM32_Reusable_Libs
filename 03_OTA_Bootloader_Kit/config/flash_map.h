#ifndef FLASH_MAP_H
#define FLASH_MAP_H

#include "board_config.h"

#define FW_HEADER_SIZE          0x00000200UL /* 512B */
#define BOOT_REQ_MAGIC          0xB00754AAUL

#define SLOT_A                  0U
#define SLOT_B                  1U
#define SLOT_COUNT              2U

#if !defined(STM32F411xE)
    #error "This project targets STM32F411CEU6 (STM32F411xE)!"
#endif

/* STM32F411CEU6 512 KB Flash (Sector 0..7) 统一零迁移双槽布局 */
#define BOOT_FLASH_ADDR         0x08000000UL
#define BOOT_FLASH_SIZE         0x00008000UL /* Sector 0..1: 32 KB */

#define BOOT_META_BANK0_ADDR    0x08008000UL
#define BOOT_META_BANK0_SIZE    0x00004000UL /* Sector 2: 16 KB */
#define BOOT_META_BANK1_ADDR    0x0800C000UL
#define BOOT_META_BANK1_SIZE    0x00004000UL /* Sector 3: 16 KB */

#define BOOT_EXT_ADDR           0x08010000UL
#define BOOT_EXT_SIZE           0x00010000UL /* Sector 4: 64 KB (Ch09-15 Boot 扩展) */

#define SLOT_A_BASE_ADDR        0x08020000UL
#define SLOT_A_SIZE             0x00020000UL /* Sector 5: 128 KB (代码上限 0x1FE00) */
#define SLOT_B_BASE_ADDR        0x08040000UL
#define SLOT_B_SIZE             0x00020000UL /* Sector 6: 128 KB (代码上限 0x1FE00) */

#define RESERVE_BASE_ADDR       0x08060000UL
#define RESERVE_SIZE            0x00020000UL /* Sector 7: 128 KB (Reserved/Scratch/Backup) */

#define BOOT_IS_VALID_MSP(msp)  (((msp) >= MCU_SRAM_START) && \
                                 ((msp) <= MCU_SRAM_END)   && \
                                 (((msp) & 0x7UL) == 0UL))

#if defined(APP_BUILD_SLOT_B)
    #define APP_VECTOR_ADDR     (SLOT_B_BASE_ADDR + FW_HEADER_SIZE)
    #define APP_CURRENT_SLOT    SLOT_B
#else
    #define APP_VECTOR_ADDR     (SLOT_A_BASE_ADDR + FW_HEADER_SIZE)
    #define APP_CURRENT_SLOT    SLOT_A
#endif

#endif /* FLASH_MAP_H */