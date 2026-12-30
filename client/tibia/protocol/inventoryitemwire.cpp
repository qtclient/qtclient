#include "protocol/inventoryitemwire.h"

#include "protocol/mapwire.h"

#include <tibia/assets/things.h>
#include <appearances/appearancetypefwd.h>
#include "appearances/outfitlook.h"
#include "worldmap/coordinates.h"
#include "container/containerciptypes.h"
#include "game/currentgamesession.h"
#include "game/gamesessionbase.h"
#include "game/mapsession.h"
#include "game/objectreference.h"

#include <protocol.pb.h>

namespace tibia::protocol {

using namespace ::tibia::protobuf::protocol;

namespace {

// Container flag bits: each set bit is followed by one u32, in bit order.
constexpr uint8_t ContainerLootFlags = 0x01;
constexpr uint8_t ContainerAmmoTotal = 0x02;
constexpr uint8_t ContainerObtainFlags = 0x08;

void writeColors(ClassicWriter& w, const OutfitColor& colors)
{
    w.u8(uint8_t(colors.head()));
    w.u8(uint8_t(colors.body()));
    w.u8(uint8_t(colors.legs()));
    w.u8(uint8_t(colors.feet()));
}

}

bool readInventoryItem(ClassicReader& r, AppearanceInstance* out, int presetItemId)
{
    if (!out)
        return false;

    out->Clear();

    uint16_t id = static_cast<uint16_t>(presetItemId);
    if (presetItemId == 0 && !r.u16(id))
        return false;
    out->set_id(id);
    return readObjectExtraData(r, out);
}

void writeInventoryItem(ClassicWriter& w, const AppearanceInstance& item)
{
    const uint16_t id = static_cast<uint16_t>(item.id());
    w.u16(id);

    const auto& special = tibia::appearances::TAppearancesManager::instance().specialAppearancesForProtocolParsing();
    if (special.isCumulative(id)) {
        w.u8(uint8_t(item.GetExtension(CumulativeObject::cumulative_object).count()));
    } else if (special.isLiquid(id)) {
        w.u8(uint8_t(item.GetExtension(LiquidObject::liquid_object).liquid()));
    } else if (special.isContainer(id)) {
        const ContainerObject& container = item.GetExtension(ContainerObject::container_object);
        const uint8_t flags = uint8_t(container.flags());
        w.u8(flags);
        if (flags & ContainerLootFlags)
            w.u32(container.loot_flags());
        if (flags & ContainerAmmoTotal)
            w.u32(container.ammo_total());
        if (flags & ContainerObtainFlags)
            w.u32(container.obtain_flags());
    } else if (special.isShowOffSocket(id)) {
        const ShowOffSocketObject& socket = item.GetExtension(ShowOffSocketObject::show_off_socket_object);
        const uint16_t lookType = static_cast<uint16_t>(socket.outfit().look_type());
        w.u16(lookType);
        if (lookType != 0) {
            writeColors(w, socket.outfit().colors());
            w.u8(uint8_t(socket.outfit().addons()));
        } else {
            w.u16(uint16_t(socket.outfit().object_type()));
        }
        const uint16_t mount = static_cast<uint16_t>(socket.mount().look_type());
        w.u16(mount);
        if (mount != 0)
            writeColors(w, socket.mount().colors());
        w.u8(uint8_t(socket.direction()));
        w.u8(socket.visible() ? 1 : 0);
    } else if (special.isUpgradeable(id)) {
        w.u8(uint8_t(item.GetExtension(UpgradeableObject::upgradeable_object).tier()));
    } else if (special.isWearOut(id)) {
        const WearoutObject& wearout = item.GetExtension(WearoutObject::wearout_object);
        w.u32(wearout.charges());
        w.u8(wearout.brand_new() ? 1 : 0);
    } else if (special.isExpireStop(id) || special.isExpire(id)) {
        const ExpireObject& expire = item.GetExtension(ExpireObject::expire_object);
        w.u32(expire.duration());
        w.u8(expire.brand_new() ? 1 : 0);
    } else if (special.isDecoKit(id)) {
        w.u16(uint16_t(item.GetExtension(DecoItemKitObject::deco_item_kit_object).deco_item_id()));
    }
}

} // namespace tibia::protocol
