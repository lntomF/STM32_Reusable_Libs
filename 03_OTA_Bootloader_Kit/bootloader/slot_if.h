/* App/Inc/slot_if.h */
#ifndef SLOT_IF_H
#define SLOT_IF_H

#include "flash_map.h"
#include <stdint.h>
#include <stdbool.h>

uint32_t Slot_GetBaseAddr(uint32_t slot_id);
uint32_t Slot_GetVectorAddr(uint32_t slot_id);
uint32_t Slot_GetTotalSize(uint32_t slot_id);
uint32_t Slot_GetMaxImageSize(uint32_t slot_id);
uint32_t Slot_GetOtherSlot(uint32_t slot_id);
bool     Slot_Validate(uint32_t slot_id);

#endif /* SLOT_IF_H */