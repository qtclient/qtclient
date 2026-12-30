#pragma once

namespace tibia::container {

/// The slots of the inventory window, as the server numbers them.
enum EInventorySlot : int {
    HeadSlot = 1,
    NeckSlot = 2,
    BackpackSlot = 3,
    TorsoSlot = 4,
    RightHandSlot = 5,
    LeftHandSlot = 6,
    LegsSlot = 7,
    FeetSlot = 8,
    FingerSlot = 9,
    ExtraSlot = 10,
    PurseSlot = 11,
    /// The server's messages can name slots up to 14.
    InventorySlotCount = 15,
};

}
