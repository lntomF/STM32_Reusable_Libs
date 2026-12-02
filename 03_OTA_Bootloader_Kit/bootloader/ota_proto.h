/* App/Inc/ota_proto.h */
#ifndef OTA_PROTO_H
#define OTA_PROTO_H

#include <stdint.h>
#include <stdbool.h>

#define PROTO_SOF0              0xAAU
#define PROTO_SOF1              0x55U
#define PROTO_MAX_PAYLOAD       520U /* 4B offset + 512B data */
#define PROTO_BYTE_TIMEOUT_MS   200U /* 残缺帧超时复位时间 */

typedef enum {
    CMD_HELLO  = 0x01U,
    CMD_BEGIN  = 0x02U,
    CMD_DATA   = 0x03U,
    CMD_END    = 0x04U,
    CMD_REBOOT = 0x05U,
    CMD_STATUS = 0x06U, /* Ch05 使用 */
    CMD_ACK    = 0x81U,
    CMD_NACK   = 0x82U,
} proto_cmd_t;

typedef enum {
    ERR_OK               = 0x00U,
    ERR_BAD_CRC          = 0x01U,
    ERR_BAD_HEADER       = 0x02U,
    ERR_FLASH_ERASE      = 0x03U,
    ERR_FLASH_WRITE      = 0x04U,
    ERR_OFFSET_MISMATCH  = 0x05U,
    ERR_BAD_STATE        = 0x06U,
    ERR_IMAGE_CRC        = 0x07U,
    ERR_WRONG_SLOT       = 0x08U, /* Ch04 使用 */
} proto_err_t;

typedef struct {
    uint8_t  cmd;
    uint8_t  seq;
    uint16_t len;
    uint8_t  payload[PROTO_MAX_PAYLOAD];
} proto_frame_t;

void OTA_Init(void);
void OTA_Poll(void);
bool OTA_IsStayRequested(void);

#endif /* OTA_PROTO_H */
