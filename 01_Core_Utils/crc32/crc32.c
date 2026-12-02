/* Security/Src/crc32.c */
#include "crc32.h"

static uint32_t s_crc_table[256];
static uint8_t  s_crc_ready = 0U;

void CRC32_Init(void)
{
    if (s_crc_ready != 0U) {
        return;
    }
    for (uint32_t i = 0U; i < 256U; i++) {
        uint32_t c = i;
        for (uint8_t k = 0U; k < 8U; k++) {
            c = ((c & 1UL) != 0UL) ? (0xEDB88320UL ^ (c >> 1U)) : (c >> 1U);
        }
        s_crc_table[i] = c;
    }
    s_crc_ready = 1U;
}

uint32_t CRC32_Update(uint32_t crc, const uint8_t *data, uint32_t len)
{
    if (s_crc_ready == 0U) {
        CRC32_Init();
    }
    crc ^= 0xFFFFFFFFUL;
    for (uint32_t i = 0U; i < len; i++) {
        crc = s_crc_table[(crc ^ data[i]) & 0xFFU] ^ (crc >> 8U);
    }
    return crc ^ 0xFFFFFFFFUL;
}

uint32_t CRC32_Calc(const uint8_t *data, uint32_t len)
{
    return CRC32_Update(0UL, data, len);
}
