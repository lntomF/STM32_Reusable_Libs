/* App/Src/boot_jump.c */
#include "fw_image.h"
#include "crc32.h"
#include "bsp_uart.h"
#include "flash_if.h"

typedef void (*pFunction)(void);

bool Boot_ValidateHeaderOnly(const fw_header_t *hdr, uint32_t expected_slot,
                             uint32_t expected_link_addr, uint32_t max_img_size)
{
    if (hdr == NULL) {
        return false;
    }
    if ((hdr->magic != FW_HEADER_MAGIC) || (hdr->header_ver != FW_HEADER_VERSION)) {
        return false;
    }
    if (CRC32_Calc((const uint8_t *)hdr, 28U) != hdr->header_crc32) {
        return false;
    }
    if ((hdr->image_size == 0U) || (hdr->image_size > max_img_size)) {
        return false;
    }
    if ((hdr->target_slot != expected_slot) || (hdr->link_addr != expected_link_addr)) {
        return false;
    }
    return true;
}

bool Boot_ValidateSlot(uint32_t slot_base, uint32_t slot_size, uint32_t expected_slot)
{
    const fw_header_t *hdr = (const fw_header_t *)slot_base;
    uint32_t vector_addr = slot_base + FW_HEADER_SIZE;
    uint32_t max_img_size = slot_size - FW_HEADER_SIZE;

    if (!Boot_ValidateHeaderOnly(hdr, expected_slot, vector_addr, max_img_size)) {
        return false;
    }
    if (hdr->commit_flag != FW_COMMIT_VALID) {
        return false; /* 未完成提交（如中途掉电残留半成品） */
    }

    /* 复算 Flash 中整个 App 镜像的 CRC32 */
    uint32_t calc_crc = CRC32_Calc((const uint8_t *)vector_addr, hdr->image_size);
    if (calc_crc != hdr->image_crc32) {
        return false;
    }

    /* 核对向量表前两项：MSP 落入合法 128KB SRAM 且 8 字节对齐，Reset_Handler 带 Thumb 位且在镜像范围内 */
    uint32_t app_msp   = *(volatile uint32_t *)vector_addr;
    uint32_t app_reset = *(volatile uint32_t *)(vector_addr + 4UL);
    if (!BOOT_IS_VALID_MSP(app_msp)) {
        return false;
    }
    if ((app_reset < vector_addr) || (app_reset >= (vector_addr + hdr->image_size)) ||
        ((app_reset & 1UL) == 0UL)) {
        return false;
    }
    return true;
}

bool Boot_JumpToApp(uint32_t app_vector_addr)
{
    uint32_t app_msp   = *(volatile uint32_t *)app_vector_addr;
    uint32_t app_reset = *(volatile uint32_t *)(app_vector_addr + 4UL);

    if (!BOOT_IS_VALID_MSP(app_msp) || ((app_reset & 1UL) == 0UL)) {
        return false;
    }

    /* 1. 关闭全局中断，禁止跳转过程被打断 */
    __disable_irq();

    /* 2. 反初始化 Boot 使用过的外设、DMA 与时钟树（恢复 HSI，避免 App 重配 PLL 失败） */
    BSP_UART_DeInit();
    HAL_RCC_DeInit();

    /* 3. 彻底关闭 SysTick 定时器 */
    SysTick->CTRL = 0UL;
    SysTick->LOAD = 0UL;
    SysTick->VAL  = 0UL;

    /* 4. 清除 NVIC 所有已使能与挂起的中断标志 */
    for (uint32_t i = 0U; i < 8U; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFUL;
        NVIC->ICPR[i] = 0xFFFFFFFFUL;
    }

    /* 5. 重定向中断向量表并设置主栈指针 MSP */
    SCB->VTOR = app_vector_addr;
    __DSB();
    __ISB();

    __set_MSP(app_msp);
    __set_CONTROL(0UL); /* 确保使用 MSP 且处于特权线程模式 */
    __ISB();

    /* 6. 跳转至 App Reset_Handler（由 App main() 开头自行 __enable_irq()） */
    pFunction jump_fn = (pFunction)app_reset;
    jump_fn();

    return true; /* 正常永不返回 */
}