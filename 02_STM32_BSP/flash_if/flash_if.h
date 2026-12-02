/* BSP/Inc/flash_if.h */
#ifndef FLASH_IF_H
#define FLASH_IF_H

#include <stdint.h>
#include <stdbool.h>

bool FlashIf_EraseRange(uint32_t start_addr, uint32_t byte_len);
bool FlashIf_Write(uint32_t dst_addr, const uint8_t *data, uint32_t len);
bool FlashIf_WriteWord(uint32_t dst_addr, uint32_t word);

#endif /* FLASH_IF_H */
