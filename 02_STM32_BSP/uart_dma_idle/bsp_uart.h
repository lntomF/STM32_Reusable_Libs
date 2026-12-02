#ifndef BSP_UART_H
#define BSP_UART_H

#include "main.h"
#include <stdint.h>
#include <stdbool.h>

#define BSP_UART_DMA_BUF_SIZE   1024U  /* Circular DMA 硬件接收环大小 */
#define BSP_UART_RB_BUF_SIZE    2048U  /* 软件无锁 RingBuffer 大小（>= 2 倍 DMA 缓冲） */

void     BSP_UART_Init(void);
void     BSP_UART_DeInit(void);
bool     BSP_UART_ReadByte(uint8_t *out_byte);
uint16_t BSP_UART_Read(uint8_t *out_buf, uint16_t max_len);
uint16_t BSP_UART_Available(void);
void     BSP_UART_Send(const uint8_t *data, uint16_t len);
uint32_t BSP_UART_GetDropCount(void);

#endif /* BSP_UART_H */
