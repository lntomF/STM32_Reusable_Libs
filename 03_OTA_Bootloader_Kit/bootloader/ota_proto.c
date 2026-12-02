/* App/Src/ota_proto.c */
#include "ota_proto.h"
#include "fw_image.h"
#include "slot_if.h"
#include "boot_meta.h"
#include "flash_if.h"
#include "crc32.h"
#include "bsp_uart.h"
#include <string.h>

typedef enum {
    PARSE_SOF0 = 0,
    PARSE_SOF1,
    PARSE_CMD,
    PARSE_SEQ,
    PARSE_LEN_L,
    PARSE_LEN_H,
    PARSE_PAYLOAD,
    PARSE_CRC
} parse_state_t;

typedef enum {
    OTA_IDLE = 0,
    OTA_RECEIVING,
    OTA_COMMITTED
} ota_state_t;

static parse_state_t s_parse_state = PARSE_SOF0;
static proto_frame_t s_rx_frame;
static uint16_t      s_rx_idx = 0U;
static uint32_t      s_rx_crc = 0U;
static uint32_t      s_last_byte_tick = 0U;

static ota_state_t   s_ota_state = OTA_IDLE;
static fw_header_t   s_pending_hdr;
static uint32_t      s_rx_offset = 0U;
static uint32_t      s_target_slot = SLOT_A;
static bool          s_stay_in_boot = false;

static uint32_t OTA_GetTargetSlot(void)
{
    boot_meta_t meta;
    bool has_meta = BootMeta_Load(&meta);
    if (!has_meta && !Slot_Validate(SLOT_A)) {
        return SLOT_A;
    }
    /* 始终向“非当前激活槽”写入，绝不擦除当前正在工作的槽位 */
    return Slot_GetOtherSlot(meta.active_slot);
}

static void Proto_SendReply(uint8_t reply_cmd, uint8_t seq, uint8_t orig_cmd,
                            uint8_t err_code, uint32_t detail)
{
    uint8_t tx[16];
    tx[0] = PROTO_SOF0;
    tx[1] = PROTO_SOF1;
    tx[2] = reply_cmd;
    tx[3] = seq;
    tx[4] = 6U; /* payload len = 6 */
    tx[5] = 0U;
    tx[6] = orig_cmd;
    tx[7] = err_code;
    memcpy(&tx[8], &detail, 4U);

    uint32_t crc = CRC32_Calc(&tx[2], 10U); /* 覆盖 CMD..PAYLOAD */
    memcpy(&tx[12], &crc, 4U);
    BSP_UART_Send(tx, 16U);
}

static void OTA_HandleFrame(const proto_frame_t *f)
{
    switch (f->cmd) {
    case CMD_HELLO: {
        boot_meta_t meta;
        BootMeta_Load(&meta);
        uint32_t target_slot = OTA_GetTargetSlot();
        uint32_t detail = (meta.active_slot & 0xFFUL) | ((target_slot & 0xFFUL) << 8U);
        s_stay_in_boot = true;
        s_ota_state = OTA_IDLE;
        Proto_SendReply(CMD_ACK, f->seq, f->cmd, ERR_OK, detail);
        break;
    }

    case CMD_BEGIN: {
        s_stay_in_boot = true;
        if (f->len < 36U) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_BAD_HEADER, 0U);
            break;
        }
        memset(&s_pending_hdr, 0xFF, sizeof(s_pending_hdr));
        memcpy(&s_pending_hdr, f->payload, 36U);
        s_pending_hdr.commit_flag = 0xFFFFFFFFUL;

        uint32_t target_slot = OTA_GetTargetSlot();
        uint32_t expect_link = Slot_GetVectorAddr(target_slot);
        uint32_t max_img     = Slot_GetMaxImageSize(target_slot);

        if (!Boot_ValidateHeaderOnly(&s_pending_hdr, target_slot, expect_link, max_img)) {
            uint8_t err = ((s_pending_hdr.magic == FW_HEADER_MAGIC) &&
                           (s_pending_hdr.header_ver == FW_HEADER_VERSION) &&
                           ((s_pending_hdr.target_slot != target_slot) ||
                            (s_pending_hdr.link_addr != expect_link)))
                          ? ERR_WRONG_SLOT : ERR_BAD_HEADER;
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, err, expect_link);
            break;
        }
        if (!FlashIf_EraseRange(Slot_GetBaseAddr(target_slot), FW_HEADER_SIZE + s_pending_hdr.image_size)) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_FLASH_ERASE, 0U);
            break;
        }
        s_target_slot = target_slot;
        s_rx_offset = 0U;
        s_ota_state = OTA_RECEIVING;
        Proto_SendReply(CMD_ACK, f->seq, f->cmd, ERR_OK, s_target_slot);
        break;
    }

    case CMD_DATA: {
        if (s_ota_state != OTA_RECEIVING) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_BAD_STATE, s_rx_offset);
            break;
        }
        if (f->len <= 4U) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_BAD_HEADER, s_rx_offset);
            break;
        }
        uint32_t offset = 0U;
        memcpy(&offset, f->payload, 4U);
        uint32_t data_len = (uint32_t)(f->len - 4U);

        if (offset < s_rx_offset) {
            /* 上一包 ACK 丢失导致的幂等重传：严禁重复烧写同一 Flash 地址 */
            Proto_SendReply(CMD_ACK, f->seq, f->cmd, ERR_OK, s_rx_offset);
            break;
        }
        if ((offset > s_rx_offset) || ((offset + data_len) > s_pending_hdr.image_size)) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_OFFSET_MISMATCH, s_rx_offset);
            break;
        }
        if (!FlashIf_Write(Slot_GetVectorAddr(s_target_slot) + offset, &f->payload[4], data_len)) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_FLASH_WRITE, s_rx_offset);
            break;
        }
        s_rx_offset += data_len;
        Proto_SendReply(CMD_ACK, f->seq, f->cmd, ERR_OK, s_rx_offset);
        break;
    }

    case CMD_END: {
        if ((s_ota_state != OTA_RECEIVING) || (s_rx_offset != s_pending_hdr.image_size)) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_BAD_STATE, s_rx_offset);
            break;
        }
        uint32_t slot_base   = Slot_GetBaseAddr(s_target_slot);
        uint32_t vector_addr = Slot_GetVectorAddr(s_target_slot);
        uint32_t flash_crc   = CRC32_Calc((const uint8_t *)vector_addr, s_pending_hdr.image_size);
        if (flash_crc != s_pending_hdr.image_crc32) {
            s_ota_state = OTA_IDLE;
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_IMAGE_CRC, flash_crc);
            break;
        }
        /* 先写入 fw_header_t 前 32 字节（此时 commit_flag 仍为 0xFFFFFFFF） */
        if (!FlashIf_Write(slot_base, (const uint8_t *)&s_pending_hdr, 32U)) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_FLASH_WRITE, 0U);
            break;
        }
        /* 最后一步原子写入 commit_flag（offset +0x20）完成镜像提交 */
        if (!FlashIf_WriteWord(slot_base + 32U, FW_COMMIT_VALID)) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_FLASH_WRITE, 0U);
            break;
        }
        /* 原子切换乒乓启动日志中的激活槽 */
        if (!BootMeta_Save(s_target_slot)) {
            Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_FLASH_WRITE, 1U);
            break;
        }
        s_ota_state = OTA_COMMITTED;
        Proto_SendReply(CMD_ACK, f->seq, f->cmd, ERR_OK, s_pending_hdr.version);
        break;
    }

    case CMD_REBOOT:
        Proto_SendReply(CMD_ACK, f->seq, f->cmd, ERR_OK, 0U);
        HAL_Delay(20U);
        NVIC_SystemReset();
        break;

    default:
        Proto_SendReply(CMD_NACK, f->seq, f->cmd, ERR_BAD_STATE, 0U);
        break;
    }
}

void OTA_Init(void)
{
    CRC32_Init();
    s_parse_state  = PARSE_SOF0;
    s_ota_state    = OTA_IDLE;
    s_stay_in_boot = false;
}

bool OTA_IsStayRequested(void)
{
    return s_stay_in_boot;
}

void OTA_Poll(void)
{
    uint8_t byte;
    uint32_t now = HAL_GetTick();

    /* 残缺帧超时复位：防止上位机发一半断流导致状态机永久卡死 */
    if ((s_parse_state != PARSE_SOF0) &&
        ((uint32_t)(now - s_last_byte_tick) >= PROTO_BYTE_TIMEOUT_MS)) {
        s_parse_state = PARSE_SOF0;
    }

    while (BSP_UART_ReadByte(&byte)) {
        s_last_byte_tick = HAL_GetTick();
        switch (s_parse_state) {
        case PARSE_SOF0:
            if (byte == PROTO_SOF0) s_parse_state = PARSE_SOF1;
            break;
        case PARSE_SOF1:
            s_parse_state = (byte == PROTO_SOF1) ? PARSE_CMD :
                            ((byte == PROTO_SOF0) ? PARSE_SOF1 : PARSE_SOF0);
            break;
        case PARSE_CMD:
            s_rx_frame.cmd = byte;
            s_parse_state = PARSE_SEQ;
            break;
        case PARSE_SEQ:
            s_rx_frame.seq = byte;
            s_parse_state = PARSE_LEN_L;
            break;
        case PARSE_LEN_L:
            s_rx_frame.len = byte;
            s_parse_state = PARSE_LEN_H;
            break;
        case PARSE_LEN_H:
            s_rx_frame.len |= (uint16_t)((uint16_t)byte << 8U);
            if (s_rx_frame.len > PROTO_MAX_PAYLOAD) {
                s_parse_state = PARSE_SOF0;
            } else {
                s_rx_idx = 0U;
                s_parse_state = (s_rx_frame.len == 0U) ? PARSE_CRC : PARSE_PAYLOAD;
            }
            break;
        case PARSE_PAYLOAD:
            s_rx_frame.payload[s_rx_idx++] = byte;
            if (s_rx_idx >= s_rx_frame.len) {
                s_rx_idx = 0U;
                s_parse_state = PARSE_CRC;
            }
            break;
        case PARSE_CRC:
            ((uint8_t *)&s_rx_crc)[s_rx_idx++] = byte;
            if (s_rx_idx >= 4U) {
                uint8_t hdr[4] = {
                    s_rx_frame.cmd, s_rx_frame.seq,
                    (uint8_t)(s_rx_frame.len & 0xFFU),
                    (uint8_t)(s_rx_frame.len >> 8U)
                };
                uint32_t calc = CRC32_Update(0UL, hdr, 4U);
                calc = CRC32_Update(calc, s_rx_frame.payload, s_rx_frame.len);
                if (calc == s_rx_crc) {
                    OTA_HandleFrame(&s_rx_frame);
                } else {
                    Proto_SendReply(CMD_NACK, s_rx_frame.seq, s_rx_frame.cmd, ERR_BAD_CRC, calc);
                }
                s_parse_state = PARSE_SOF0;
            }
            break;
        default:
            s_parse_state = PARSE_SOF0;
            break;
        }
    }
}