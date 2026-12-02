#include "ringbuf.h"
#include "cmsis_compiler.h"
#include <stddef.h>

void RB_Init(RingBuffer_t *rb, uint8_t *pool, uint16_t size)
{
    if ((rb == NULL) || (pool == NULL) || (size < 2U)) {
        return;
    }
    rb->buffer = pool;
    rb->size   = size;
    rb->head   = 0U;
    rb->tail   = 0U;
}

void RB_Clear(RingBuffer_t *rb)
{
    if (rb == NULL) {
        return;
    }
    rb->tail = rb->head;
}

bool RB_IsEmpty(const RingBuffer_t *rb)
{
    if (rb == NULL) {
        return true;
    }
    return (rb->head == rb->tail);
}

bool RB_IsFull(const RingBuffer_t *rb)
{
    if (rb == NULL) {
        return true;
    }
    uint16_t next_head = (uint16_t)(rb->head + 1U);
    if (next_head >= rb->size) {
        next_head = 0U;
    }
    return (next_head == rb->tail);
}

uint16_t RB_GetCount(const RingBuffer_t *rb)
{
    if (rb == NULL) {
        return 0U;
    }
    uint16_t h = rb->head;
    uint16_t t = rb->tail;
    return (h >= t) ? (uint16_t)(h - t) : (uint16_t)(rb->size - t + h);
}

bool RB_Write(RingBuffer_t *rb, uint8_t data)
{
    if ((rb == NULL) || (rb->buffer == NULL)) {
        return false;
    }
    uint16_t head = rb->head;
    uint16_t next_head = (uint16_t)(head + 1U);
    if (next_head >= rb->size) {
        next_head = 0U;
    }
    /* 牺牲 1 字节区分空与满：next_head 追上 tail 即满 */
    if (next_head == rb->tail) {
        return false;
    }

    rb->buffer[head] = data; /* 1. 先写数组数据 */
    __DMB();                 /* 2. 内存/编译器屏障：确保数据可见后再发布 head */
    rb->head = next_head;    /* 3. 最后移动写指针 */
    return true;
}

bool RB_Read(RingBuffer_t *rb, uint8_t *data)
{
    if ((rb == NULL) || (rb->buffer == NULL) || (data == NULL)) {
        return false;
    }
    uint16_t tail = rb->tail;
    if (tail == rb->head) {
        return false;        /* 缓冲区为空 */
    }

    *data = rb->buffer[tail];/* 1. 先读出数组数据 */
    __DMB();                 /* 2. 防止编译器重排释放槽位先于读取 */

    uint16_t next_tail = (uint16_t)(tail + 1U);
    if (next_tail >= rb->size) {
        next_tail = 0U;
    }
    rb->tail = next_tail;    /* 3. 最后移动读指针 */
    return true;
}

uint16_t RB_ReadBulk(RingBuffer_t *rb, uint8_t *out, uint16_t max_len)
{
    uint16_t count = 0U;
    if ((out == NULL) || (max_len == 0U)) {
        return 0U;
    }
    while (count < max_len) {
        if (!RB_Read(rb, &out[count])) {
            break;
        }
        count++;
    }
    return count;
}
