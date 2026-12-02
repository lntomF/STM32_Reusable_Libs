#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include "main.h"

#if !defined(STM32F411xE)
    #error "Please define STM32F411xE in Keil Target Options!"
#endif

#define MCU_NAME                "STM32F411CEU6"
#define MCU_FLASH_BASE          0x08000000UL
#define MCU_FLASH_SIZE          (512UL * 1024UL)    /* 512 KB: Sector 0..7 */
#define MCU_SRAM_START          0x20000000UL
#define MCU_SRAM_SIZE           (128UL * 1024UL)    /* 128 KB 连续 SRAM (0x00020000) */
#define MCU_SRAM_END            (MCU_SRAM_START + MCU_SRAM_SIZE) /* 0x20020000UL */

/* 顶端预留 16 字节作为 App->Boot 软复位请求共享邮箱（Ch03 启用，不参与 C 运行时清零） */
#define BOOT_REQ_RAM_ADDR       (MCU_SRAM_END - 16UL)            /* 0x2001FFF0UL */

/* BlackPill STM32F411CEU6 板载引脚（PC13 低电平点亮，PA0 用户按键） */
#ifndef LED_RUN_Pin
    #define LED_RUN_Pin         GPIO_PIN_13
    #define LED_RUN_GPIO_Port   GPIOC
#endif
#define LED_ACTIVE_LEVEL        GPIO_PIN_RESET

#ifndef KEY_BOOT_Pin
    #define KEY_BOOT_Pin        GPIO_PIN_0
    #define KEY_BOOT_GPIO_Port  GPIOA
#endif

static inline void Board_LedSet(uint8_t on)
{
    GPIO_PinState state = on ? LED_ACTIVE_LEVEL
                             : (LED_ACTIVE_LEVEL == GPIO_PIN_RESET ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED_RUN_GPIO_Port, LED_RUN_Pin, state);
}

static inline void Board_LedToggle(void)
{
    HAL_GPIO_TogglePin(LED_RUN_GPIO_Port, LED_RUN_Pin);
}

#endif /* BOARD_CONFIG_H */
