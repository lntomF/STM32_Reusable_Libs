/* Security/Inc/crc32.h */
#ifndef CRC32_H
#define CRC32_H

#include <stdint.h>

void     CRC32_Init(void);
uint32_t CRC32_Update(uint32_t crc, const uint8_t *data, uint32_t len);
uint32_t CRC32_Calc(const uint8_t *data, uint32_t len);

#endif /* CRC32_H */
