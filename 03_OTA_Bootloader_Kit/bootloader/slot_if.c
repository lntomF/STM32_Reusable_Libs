/* App/Src/slot_if.c */
#include "slot_if.h"
#include "fw_image.h"

uint32_t Slot_GetBaseAddr(uint32_t slot_id)
{
    return (slot_id == SLOT_B) ? SLOT_B_BASE_ADDR : SLOT_A_BASE_ADDR;
}

uint32_t Slot_GetVectorAddr(uint32_t slot_id)
{
    return Slot_GetBaseAddr(slot_id) + FW_HEADER_SIZE;
}

uint32_t Slot_GetTotalSize(uint32_t slot_id)
{
    return (slot_id == SLOT_B) ? SLOT_B_SIZE : SLOT_A_SIZE;
}

uint32_t Slot_GetMaxImageSize(uint32_t slot_id)
{
    return Slot_GetTotalSize(slot_id) - FW_HEADER_SIZE;
}

uint32_t Slot_GetOtherSlot(uint32_t slot_id)
{
    return (slot_id == SLOT_A) ? SLOT_B : SLOT_A;
}

bool Slot_Validate(uint32_t slot_id)
{
    if (slot_id >= SLOT_COUNT) {
        return false;
    }
    return Boot_ValidateSlot(Slot_GetBaseAddr(slot_id), Slot_GetTotalSize(slot_id), slot_id);
}