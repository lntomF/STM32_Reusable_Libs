#ifndef RINGBUF_H
#define RINGBUF_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint8_t           *buffer;  /* 外部静态内存池指针 */
    uint16_t           size;    /* 缓冲区总字节数（可用容量为 size - 1） */
    volatile uint16_t  head;    /* 写指针：仅生产者（ISR）修改 */
    volatile uint16_t  tail;    /* 读指针：仅消费者（main）修改 */
} RingBuffer_t;

void     RB_Init(RingBuffer_t *rb, uint8_t *pool, uint16_t size);
void     RB_Clear(RingBuffer_t *rb);
bool     RB_IsEmpty(const RingBuffer_t *rb);
bool     RB_IsFull(const RingBuffer_t *rb);
uint16_t RB_GetCount(const RingBuffer_t *rb);
bool     RB_Write(RingBuffer_t *rb, uint8_t data);
bool     RB_Read(RingBuffer_t *rb, uint8_t *data);
uint16_t RB_ReadBulk(RingBuffer_t *rb, uint8_t *out, uint16_t max_len);

#endif /* RINGBUF_H */

