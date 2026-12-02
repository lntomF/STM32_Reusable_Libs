#include "bsp_uart.h"
#include "usart.h"
#include "ringbuf.h"

static uint8_t      s_dma_rx_buf[BSP_UART_DMA_BUF_SIZE];
static uint8_t      s_rb_pool[BSP_UART_RB_BUF_SIZE];
static RingBuffer_t s_uart_rx_rb;

static volatile uint16_t s_dma_old_pos = 0U;
static volatile uint32_t s_rx_drop_cnt = 0U;

static void BSP_UART_StartRxDma(void)
{
    s_dma_old_pos = 0U;
    if (HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_dma_rx_buf, BSP_UART_DMA_BUF_SIZE) == HAL_OK) {
        if (huart1.hdmarx != NULL) {
            /* 关闭 DMA 半传输中断（HT），仅由 TC（满圈）和 IDLE（空闲）触发搬运 */
            __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
        }
    }
}

void BSP_UART_Init(void)
{
    RB_Init(&s_uart_rx_rb, s_rb_pool, BSP_UART_RB_BUF_SIZE);
    s_rx_drop_cnt = 0U;
    BSP_UART_StartRxDma();
}

void BSP_UART_DeInit(void)
{
    HAL_UART_AbortReceive(&huart1);
    HAL_UART_DeInit(&huart1);
    RB_Clear(&s_uart_rx_rb);
    s_dma_old_pos = 0U;
}

bool BSP_UART_ReadByte(uint8_t *out_byte)
{
    return RB_Read(&s_uart_rx_rb, out_byte);
}

uint16_t BSP_UART_Read(uint8_t *out_buf, uint16_t max_len)
{
    return RB_ReadBulk(&s_uart_rx_rb, out_buf, max_len);
}

uint16_t BSP_UART_Available(void)
{
    return RB_GetCount(&s_uart_rx_rb);
}

void BSP_UART_Send(const uint8_t *data, uint16_t len)
{
    if ((data != NULL) && (len > 0U)) {
        HAL_UART_Transmit(&huart1, (uint8_t *)data, len, 200U);
    }
}

uint32_t BSP_UART_GetDropCount(void)
{
    return s_rx_drop_cnt;
}

/* HAL 接收事件回调：覆盖 IDLE 空闲中断与 DMA 全满 TC 中断 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance != USART1) {
        return;
    }

    uint16_t old_pos = s_dma_old_pos;

    if (Size > old_pos) {
        /* 情况 1：线性连续增长，拷贝 [old_pos, Size) */
        for (uint16_t i = old_pos; i < Size; i++) {
            if (!RB_Write(&s_uart_rx_rb, s_dma_rx_buf[i])) {
                s_rx_drop_cnt++;
            }
        }
    } else if (Size < old_pos) {
        /* 情况 2：DMA 越过缓冲区末尾卷绕回头部，必须分两段拷贝 */
        /* 第一段：[old_pos, BSP_UART_DMA_BUF_SIZE) */
        for (uint16_t i = old_pos; i < BSP_UART_DMA_BUF_SIZE; i++) {
            if (!RB_Write(&s_uart_rx_rb, s_dma_rx_buf[i])) {
                s_rx_drop_cnt++;
            }
        }
        /* 第二段：[0, Size) */
        for (uint16_t i = 0U; i < Size; i++) {
            if (!RB_Write(&s_uart_rx_rb, s_dma_rx_buf[i])) {
                s_rx_drop_cnt++;
            }
        }
    }
    /* 注意：若 Size == old_pos 不做任何拷贝，杜绝旧代码 else 分支误拷贝整块脏数据 */

    /* 当 Size 恰等于缓冲区总长（TC 满触发）时，DMA 下次从 0 开始写，old_pos 必须归零 */
    s_dma_old_pos = (Size >= BSP_UART_DMA_BUF_SIZE) ? 0U : Size;
}

/* 串口异常（如高波特率过载 ORE / 帧错误 FE）自恢复：必须先停 DMA 清指针再重启 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance != USART1) {
        return;
    }
    HAL_UART_AbortReceive(huart);
    __HAL_UART_CLEAR_OREFLAG(huart);
    RB_Clear(&s_uart_rx_rb);
    BSP_UART_StartRxDma();
}
