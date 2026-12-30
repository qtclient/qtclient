#include "worldmapfield.h"
#include "appearances/appearancecategory.h"
#include "worldmap/coordinates.h"
#include "effects/effectstorage.h"
#include "tibia/runtime/appstate.h"

#include "appearances/appearanceinstance.h"
#include "appearances/creatureplaceholderappearanceinstance.h"
#include "creatures/creaturestorage.h"
#include <tibia/appearances/appearancetype.h>
#include "tibia/assets/things.h"
#include "sprites/spritesystem.h"
#include <tibia/worldmap/worldmapstorage.h>
#include <tibia/appearances/appearancetype.h>
#include "clockservice.h"

#include <algorithm>
#include <tibia/schedule/schedule.h>
#include "game/currentgamesession.h"

namespace tibia::worldmap {

int TWorldMapField::stackOrder(const appearances::TAppearanceInstancePtr& entry)
{
    // Bank, clip, bottom and top objects lead the stack in that order, then
    // the creatures, then every other object.
    const TAppearanceType* type = entry ? entry->thingType() : nullptr;
    if (type && type->isGround())
        return 0;
    if (type && type->isGroundBorder())
        return 1;
    if (type && type->isOnBottom())
        return 2;
    if (type && type->isOnTop())
        return 3;
    return entry->creatureId() != 0 ? 4 : 5;
}

int TWorldMapField::insertionIndex(const appearances::TAppearanceInstancePtr& entry) const
{
    // An object goes after the objects that sort before or with it; a common
    // object goes before the other common objects (the newest lies on top).
    const int order = stackOrder(entry);
    int index = 0;
    for (; index < static_cast<int>(m_stack.size()); ++index) {
        const int other = stackOrder(m_stack[index]);
        if (order < other)
            break;
        if (order == 5 && other == 5)
            break;
    }
    return index;
}

uint16_t TWorldMapField::itemClientIdAt(const int stackPos) const
{
    if (const appearances::TAppearanceInstancePtr appearance = appearanceAt(stackPos))
        return appearance->id();
    return 0;
}

appearances::TAppearanceInstancePtr TWorldMapField::appearanceAt(const int stackPos) const
{
    if (stackPos >= 0 && stackPos < static_cast<int>(m_stack.size()))
        return m_stack[stackPos];
    return {};
}

uint32_t TWorldMapField::stackCreatureId(const int stackPos) const
{
    if (stackPos >= 0 && stackPos < static_cast<int>(m_stack.size()))
        return m_stack[stackPos]->creatureId();
    return 0;
}

void TWorldMapField::syncCreatureStackAppearance(const uint32_t creatureId)
{
    if (creatureId == 0)
        return;
    tibia::creatures::TCreatureStorage* storage = tibia::game::currentCreatureStorage();
    if (!storage)
        return;
    const auto row = storage->creatureAt(creatureId);
    if (!row)
        return;
    bool onField = false;
    for (auto& entry : m_stack) {
        if (entry->creatureId() != creatureId)
            continue;
        // qtclient: a creature made again under the same id puts its own
        // placeholder in place of the one left on the field.
        if (row->placeholderAppearance())
            entry = row->placeholderAppearance();
        onField = true;
    }
    if (!onField)
        return;
    objectsChanged();
}

namespace
{
    // A creature taken by a field is placed on a field; a creature leaving a
    // field is no longer placed (the battle list shows placed creatures only).
    void placeCreatureOnField(const appearances::TAppearanceInstancePtr& object)
    {
        if (!object || !object->isCreature())
            return;
        const auto* placeholder = dynamic_cast<const appearances::TCreaturePlaceholderAppearanceInstance*>(object.get());
        if (!placeholder)
            return;
        if (const std::shared_ptr<tibia::creatures::TCreature> creature = placeholder->creature())
            creature->setPlacedOnField(true);
    }

    void removeCreatureFromField(const appearances::TAppearanceInstancePtr& object)
    {
        if (!object || !object->isCreature())
            return;
        const auto* placeholder = dynamic_cast<const appearances::TCreaturePlaceholderAppearanceInstance*>(object.get());
        if (!placeholder)
            return;
        if (const std::shared_ptr<tibia::creatures::TCreature> creature = placeholder->creature())
            creature->setPlacedOnField(false);
    }
}

TWorldMapField::TWorldMapField(const TWorldMapCoordinate& coordinate, const uint8_t stackLimit, QObject* parent)
    : cip::tibia::worldmap::TWorldMapField(parent)
    , m_coordinate(coordinate)
    , m_stackLimit(stackLimit)
{
}

TWorldMapField::~TWorldMapField()
{
    for (const appearances::TAppearanceInstancePtr& entry : m_stack)
        removeCreatureFromField(entry);
}

namespace
{
    TAppearanceType* entryThingType(const appearances::TAppearanceInstancePtr& appearance)
    {
        return appearance ? appearance->thingType() : nullptr;
    }

}

void TWorldMapField::addWalkingCreature(const uint32_t creatureId)
{
    if (!creatureId)
        return;
    // One walking slot per id — duplicate pushes drew the same creature twice
    // when covered-field updates raced a failed remove.
    if (std::ranges::find(m_walkingCreatureIds, creatureId) != m_walkingCreatureIds.end())
        return;
    m_walkingCreatureIds.push_back(creatureId);
}

void TWorldMapField::removeWalkingCreature(const uint32_t creatureId)
{
    if (!creatureId)
        return;
    std::erase(m_walkingCreatureIds, creatureId);
}

const std::vector<appearances::TAppearanceInstancePtr>& TWorldMapField::effectAppearances() const
{
    static const std::vector<appearances::TAppearanceInstancePtr> none;
    const effects::TEffectStorage* effectStorage = tibia::game::currentEffectStorage();
    return effectStorage ? effectStorage->effectsAt(getPosition()) : none;
}

bool TWorldMapField::hasEffect() const
{
    const effects::TEffectStorage* effectStorage = tibia::game::currentEffectStorage();
    return effectStorage && effectStorage->hasEffectsAt(getPosition());
}

void TWorldMapField::effectsChanged()
{
    objectsChanged();
}

void TWorldMapField::setObjects(const std::vector<appearances::TAppearanceInstancePtr>& objects)
{
    for (const appearances::TAppearanceInstancePtr& entry : m_stack)
        removeCreatureFromField(entry);
    m_stack.clear();
    m_drawList.clear();
    // Each object goes to the end of the stack; what does not fit is left out.
    for (const appearances::TAppearanceInstancePtr& object : objects)
        (void)insertObject(object, m_stackLimit);
    // qtclient: the stack flags of an emptied field are reset, too.
    objectsChanged();
}

appearances::TAppearanceInstancePtr TWorldMapField::insertObject(const appearances::TAppearanceInstancePtr& object,
                                                                 const uint8_t stackPosition)
{
    if (stackPosition < m_stack.size())
        m_stack.insert(m_stack.begin() + stackPosition, object);
    else
        m_stack.push_back(object);
    placeCreatureOnField(object);
    // The object pushed past the stack limit drops off the field; a creature
    // among them keeps its placed-on-field flag.
    appearances::TAppearanceInstancePtr dropped;
    if (m_stack.size() > m_stackLimit) {
        dropped = m_stack[m_stackLimit];
        m_stack.resize(m_stackLimit);
    }
    objectsChanged();
    return dropped;
}

appearances::TAppearanceInstancePtr TWorldMapField::addObject(const appearances::TAppearanceInstancePtr& object)
{
    const uint8_t stackPosition = static_cast<uint8_t>(insertionIndex(object));
    if (stackPosition < m_stackLimit)
        return insertObject(object, stackPosition);
    // Sorted past the limit: the field does not take it, yet a creature counts
    // as placed on a field.
    placeCreatureOnField(object);
    return object;
}

appearances::TAppearanceInstancePtr TWorldMapField::removeObject(const uint8_t stackPosition)
{
    appearances::TAppearanceInstancePtr removed;
    if (stackPosition < m_stack.size()) {
        removed = m_stack[stackPosition];
        removeCreatureFromField(removed);
        m_stack.erase(m_stack.begin() + stackPosition);
    }
    objectsChanged();
    return removed;
}

appearances::TAppearanceInstancePtr TWorldMapField::replaceObject(const appearances::TAppearanceInstancePtr& object,
                                                                  const uint8_t stackPosition)
{
    appearances::TAppearanceInstancePtr removed = removeObject(stackPosition);
    (void)insertObject(object, stackPosition);
    return removed;
}

appearances::TAppearanceInstancePtr TWorldMapField::takeCreatureInstance(const int stackPos)
{
    // Only a creature's placeholder is taken off the field.
    const appearances::TAppearanceInstancePtr instance = appearanceAt(stackPos);
    if (!std::dynamic_pointer_cast<appearances::TCreaturePlaceholderAppearanceInstance>(instance))
        return nullptr;
    (void)removeObject(static_cast<uint8_t>(stackPos));
    return instance;
}

void TWorldMapField::updateAnimations(const qint64 nowMs)
{
    for (const appearances::TAppearanceInstancePtr& instance : m_stack)
        instance->updateAnimation(nowMs);
}

void TWorldMapField::rebuildDrawList()
{
    m_drawList.assign(m_stack.begin(), m_stack.end());
    auto first = m_drawList.begin();
    while (first != m_drawList.end()) {
        const TAppearanceType* type = (*first)->thingType();
        if (!type || (!type->isGround() && !type->isGroundBorder() && !type->isOnBottom()))
            break;
        ++first;
    }
    std::reverse(first, m_drawList.end());
}

void TWorldMapField::objectsChanged()
{
    rebuildDrawList();
    updateElevation();
    updateViewFlags();
    updateContents();
    Q_EMIT appearanceInstancesChanged(this);
}

std::vector<TStackCreatureEntry> TWorldMapField::stackCreatureEntries() const
{
    std::vector<TStackCreatureEntry> entries;
    for (int i = 0; i < static_cast<int>(m_stack.size()); ++i) {
        if (m_stack[i]->creatureId() == 0)
            continue;
        entries.push_back({ i, m_stack[i]->creatureId(), m_stack[i] });
    }
    return entries;
}

TWorldMapField::TFieldItemHit TWorldMapField::topUseHit() const
{
    // The first object that forces a use or lies on the ground is used, a
    // liquid pool only gives way to what lies below it.
    int highest = 0;
    for (int i = 0; i < thingCount(); ++i) {
        const TAppearanceType* type = entryThingType(m_stack[i]);
        if (!type || m_stack[i]->creatureId() != 0)
            continue;
        const bool pool = type->isSplash();
        const bool built = type->isGround() || type->isGroundBorder() || type->isOnBottom() || type->isOnTop();
        if (type->isForceUse() || (!built && !pool))
            return { m_stack[i]->id(), i };
        if (!pool)
            highest = i;
    }
    if (m_stack.empty() || m_stack[highest]->creatureId() != 0)
        return {};
    return { m_stack[highest]->id(), highest };
}

std::vector<TWorldMapField::TFieldItemHit> TWorldMapField::itemHits() const
{
    std::vector<TFieldItemHit> out;
    out.reserve(m_stack.size());
    for (int stackPos = 0; stackPos < static_cast<int>(m_stack.size()); ++stackPos) {
        if (m_stack[stackPos]->creatureId() != 0)
            continue;
        const appearances::TAppearanceInstancePtr& appearance = m_stack[stackPos];
        if (!appearance || appearance->category() != appearances::EAppearanceCategory::Object)
            continue;
        out.push_back({ appearance->id(), stackPos });
    }
    return out;
}

int TWorldMapField::movementGroundSpeed() const
{
    for (const auto& entry : m_stack) {
        const TAppearanceType* type = entryThingType(entry);
        if (type && type->isGround())
            return type->getGroundSpeed();
    }
    return 255;
}

bool TWorldMapField::hasBank() const
{
    for (const auto& entry : m_stack) {
        if (const TAppearanceType* type = entryThingType(entry); type && type->isGround())
            return true;
    }
    return false;
}

namespace {

bool anyObject(const std::vector<TWorldMapField::TStackView>& stack, bool (*test)(const TAppearanceType&))
{
    for (const auto& view : stack) {
        if (view.type && test(*view.type))
            return true;
    }
    return false;
}

}

std::vector<TWorldMapField::TStackView> TWorldMapField::stackView() const
{
    std::vector<TStackView> view;
    view.reserve(m_stack.size());
    for (const auto& entry : m_stack)
        view.push_back({ entryThingType(entry), entry->creatureId() });
    return view;
}

std::vector<std::shared_ptr<tibia::creatures::TCreature>> TWorldMapField::creatures() const
{
    // The creatures of the placeholders on the stack that still exist.
    std::vector<std::shared_ptr<tibia::creatures::TCreature>> result;
    for (const auto& entry : m_stack) {
        const auto* placeholder = dynamic_cast<const appearances::TCreaturePlaceholderAppearanceInstance*>(entry.get());
        if (!placeholder)
            continue;
        if (std::shared_ptr<tibia::creatures::TCreature> creature = placeholder->creature())
            result.push_back(std::move(creature));
    }
    return result;
}

bool TWorldMapField::hasBottom() const
{
    return anyObject(stackView(), [](const TAppearanceType& type) { return type.isOnBottom(); });
}

bool TWorldMapField::hasUnsight() const
{
    return anyObject(stackView(), [](const TAppearanceType& type) { return type.blockProjectile(); });
}

bool TWorldMapField::hasDontHide() const
{
    return anyObject(stackView(), [](const TAppearanceType& type) { return type.isDontHide(); });
}

bool TWorldMapField::hasTranslucent() const
{
    return anyObject(stackView(), [](const TAppearanceType& type) { return type.isTranslucent(); });
}

bool TWorldMapField::blocksMovement() const
{
    // An unpassable object blocks, and so does an unpassable creature other
    // than the local player.
    tibia::creatures::TCreatureStorage* storage = tibia::game::currentCreatureStorage();
    for (const auto& entry : m_stack) {
        if (const TAppearanceType* type = entryThingType(entry); type && type->isNotWalkable())
            return true;
        if (entry->creatureId() == 0 || !storage)
            continue;
        if (const auto creature = storage->creatureAt(entry->creatureId());
            creature && !creature->isLocalPlayer() && creature->isUnpassable())
            return true;
    }
    return false;
}

bool TWorldMapField::hasUnpassableObject() const
{
    for (const auto& view : stackView()) {
        if (view.type && view.type->isNotWalkable() && view.creatureId == 0)
            return true;
    }
    return false;
}

std::optional<uint8_t> TWorldMapField::minimapColor() const
{
    for (auto it = m_stack.rbegin(); it != m_stack.rend(); ++it) {
        if (const TAppearanceType* type = entryThingType(*it); type && type->hasMiniMapColor())
            return static_cast<uint8_t>(type->getMinimapColor());
    }
    return std::nullopt;
}

bool TWorldMapField::hasAvoidedObject() const
{
    return anyObject(stackView(), [](const TAppearanceType& type) { return type.isNotPathable(); });
}

bool TWorldMapField::hasAvoidedObjectOrCreature() const
{
    return hasAvoidedObject()
        || std::ranges::any_of(m_stack, [](const auto& entry) { return entry->creatureId() != 0; });
}

void TWorldMapField::updateElevation()
{
    // In draw order every object but a top object stands on the elevation of
    // the objects drawn before it; the stack rises by each object's height up
    // to 24 pixels.
    uint8_t elevation = 0;
    for (const appearances::TAppearanceInstancePtr& appearance : m_drawList) {
        const TAppearanceType* type = entryThingType(appearance);
        if (!type)
            continue;
        if (!type->isOnTop())
            appearance->setElevation(elevation);
        elevation = static_cast<uint8_t>(std::min(24, elevation + type->getElevation()));
    }
    m_objectElevation = elevation;
    // A hangable object hangs on the hook of the last hook object drawn before it.
    uint8_t hook = 0;
    for (const appearances::TAppearanceInstancePtr& appearance : m_drawList) {
        if (const TAppearanceType* type = entryThingType(appearance)) {
            if (type->isHookSouth())
                hook = 1;
            else if (type->isHookEast())
                hook = 2;
        }
        if (const auto hangable = std::dynamic_pointer_cast<appearances::THangableObjectAppearanceInstance>(appearance))
            hangable->setHangSide(hook);
    }
}

void TWorldMapField::updateViewFlags()
{
    // Sight is blocked by an unsight object, or by a bottom object that can
    // neither be moved nor passed.
    m_blocksSight = anyObject(stackView(), [](const TAppearanceType& type) {
        return type.blockProjectile() || (type.isOnBottom() && type.isNotMoveable() && type.isNotWalkable());
    });
    // A bank or an unsight bottom object hides the floor below unless
    // something on the field is translucent.
    const bool covers = anyObject(stackView(), [](const TAppearanceType& type) {
        return type.isGround() || (type.isOnBottom() && type.blockProjectile());
    });
    m_opaque = covers && !hasTranslucent();
}

namespace {

bool isBank(const TAppearanceType* type)
{
    return type && type->isGround();
}
bool isClip(const TAppearanceType* type)
{
    return type && type->isGroundBorder();
}
bool isBottom(const TAppearanceType* type)
{
    return type && type->isOnBottom();
}
bool isTop(const TAppearanceType* type)
{
    return type && type->isOnTop();
}
bool isBankClipOrBottom(const TAppearanceType* type)
{
    return isBank(type) || isClip(type) || isBottom(type);
}
bool isForceUse(const TAppearanceType* type)
{
    return type && type->isForceUse();
}
bool isLiquidPool(const TAppearanceType* type)
{
    return type && type->isSplash();
}
bool isUnmove(const TAppearanceType* type)
{
    return type && type->isNotMoveable();
}
bool isIgnoreLook(const TAppearanceType* type)
{
    return type && type->isIgnoreLook();
}
bool isCorpse(const TAppearanceType* type)
{
    return type && type->isCorpse();
}
bool isContainer(const TAppearanceType* type)
{
    return type && type->isContainer();
}

}

uint16_t TFieldObject::clientId() const
{
    if (appearance)
        return appearance->id();
    if (creatureId) {
        if (tibia::creatures::TCreatureStorage* storage = tibia::game::currentCreatureStorage()) {
            if (const std::shared_ptr<tibia::creatures::TCreature> row = storage->creatureAt(creatureId))
                if (row->outfitAppearance())
                    return row->outfitAppearance()->id();
        }
    }
    return 0;
}

TFieldObject TWorldMapField::fieldObject(const int stackIndex) const
{
    return fieldObject(m_stack[stackIndex]);
}

TFieldObject TWorldMapField::fieldObject(const appearances::TAppearanceInstancePtr& entry) const
{
    TFieldObject object;
    object.stackPosition = stackPositionOf(entry);
    object.creatureId = entry->creatureId();
    object.appearance = entry;
    // qtclient: the actions on a creature read its outfit's instance.
    if (const auto* placeholder = dynamic_cast<const appearances::TCreaturePlaceholderAppearanceInstance*>(entry.get())) {
        const std::shared_ptr<tibia::creatures::TCreature> creature = placeholder->creature();
        object.appearance = creature ? creature->outfitAppearance() : nullptr;
    }
    return object;
}

int TWorldMapField::stackPositionOf(const appearances::TAppearanceInstancePtr& appearance) const
{
    for (int i = 0; i < thingCount() && i < 0xff; ++i) {
        if (m_stack[i] == appearance)
            return i;
    }
    return 0xff;
}

TFieldObject TWorldMapField::moveObject() const
{
    appearances::TAppearanceInstancePtr item;
    appearances::TAppearanceInstancePtr creature;
    for (auto it = m_drawList.rbegin(); it != m_drawList.rend(); ++it) {
        const appearances::TAppearanceInstancePtr& entry = *it;
        const TAppearanceType* type = entryThingType(entry);
        if (isTop(type))
            continue;
        if (isBankClipOrBottom(type))
            break;
        if (entry->creatureId() != 0) {
            if (!creature)
                creature = entry;
            continue;
        }
        if (!isUnmove(type))
            item = entry;
        break;
    }
    if (item)
        return fieldObject(item);
    if (creature)
        return fieldObject(creature);
    return {};
}

TFieldObject TWorldMapField::useObject() const
{
    const int count = thingCount();
    // Only pickable fields are asked, which are never empty.
    if (count == 0)
        return {};
    int index = 0;
    if (count != 1) {
        for (;;) {
            const appearances::TAppearanceInstancePtr& entry = m_stack[index];
            const TAppearanceType* type = entryThingType(entry);
            if (isForceUse(type))
                return fieldObject(index);
            if (!isBankClipOrBottom(type) && !isTop(type) && entry->creatureId() == 0)
                break;
            if (++index >= count - 1)
                break;
        }
        while (index != 0) {
            const appearances::TAppearanceInstancePtr& entry = m_stack[index];
            if (entry->creatureId() == 0 && !isLiquidPool(entryThingType(entry)))
                break;
            --index;
        }
    }
    return fieldObject(index);
}

TFieldObject TWorldMapField::quickLootObject() const
{
    for (auto it = m_drawList.rbegin(); it != m_drawList.rend(); ++it) {
        const TAppearanceType* type = entryThingType(*it);
        if (isCorpse(type) && isContainer(type))
            return fieldObject(*it);
    }
    return {};
}

TFieldObject TWorldMapField::lookObject() const
{
    const int count = thingCount();
    if (count == 0)
        return {};
    int candidate = 0;
    for (int i = 0; i < count; ++i) {
        const TAppearanceType* type = entryThingType(m_stack[i]);
        if (isIgnoreLook(type))
            continue;
        candidate = i;
        if (isBankClipOrBottom(type))
            continue;
        if (!isTop(type) || i + 1 == count)
            break;
    }
    return fieldObject(candidate);
}

TFieldObject TWorldMapField::multiUseObject() const
{
    const int count = thingCount();
    // Only pickable fields are asked, which are never empty.
    if (count == 0)
        return {};
    int index = 0;
    while (index != count - 1) {
        const TAppearanceType* type = entryThingType(m_stack[index]);
        if (isForceUse(type) || !(isBankClipOrBottom(type) || isTop(type)))
            break;
        ++index;
    }
    if (index != 0 && isLiquidPool(entryThingType(m_stack[index])))
        --index;
    return fieldObject(index);
}

TFieldObject TWorldMapField::topCreature() const
{
    appearances::TAppearanceInstancePtr creature;
    for (const appearances::TAppearanceInstancePtr& entry : m_drawList) {
        if (entry->creatureId() != 0)
            creature = entry;
    }
    return creature ? fieldObject(creature) : TFieldObject{};
}

bool TWorldMapField::isWalkable(const bool ignoreCreatures) const
{
    if (m_contents.unpassable || !m_contents.plainBank)
        return false;

    if (!ignoreCreatures && m_contents.creature) {
        tibia::creatures::TCreatureStorage* storage = tibia::game::currentCreatureStorage();
        for (const auto& entry : m_stack) {
            if (entry->creatureId() == 0)
                continue;
            const std::shared_ptr<tibia::creatures::TCreature> row =
                storage ? storage->creatureAt(entry->creatureId()) : nullptr;
            if (!row || row->isPassable())
                continue;
            return false;
        }
    }

    return true;
}

int TWorldMapField::walkState() const
{
    // An unpassable item blocks and an item without a movement animation is
    // unsure. The first creature ends the scan: an unpassable one blocks, or is
    // unsure when it is a player. Otherwise the field is free once a ground
    // item was seen.
    bool ground = false;
    tibia::creatures::TCreatureStorage* storage = tibia::game::currentCreatureStorage();
    for (const auto& entry : m_stack) {
        if (entry->creatureId() != 0) {
            const std::shared_ptr<tibia::creatures::TCreature> row = storage ? storage->creatureAt(entry->creatureId()) : nullptr;
            if (row && !row->isPassable())
                return row->creatureType() != 0 ? 1 : 2;
            return ground ? 0 : 2;
        }
        const TAppearanceType* type = entryThingType(entry);
        if (!type)
            continue;
        if (type->isGround())
            ground = true;
        if (type->isNotWalkable())
            return 1;
        if (type->hasNoMovementAnimation())
            return 2;
    }
    return ground ? 0 : 2;
}

bool TWorldMapField::isHiddenByFloorsAbove(const int firstFloor)
{
    // What moves or shines is always drawn.
    if (m_coordinate.z == 0 || m_coordinate.z == firstFloor || m_contents.creature || !m_walkingCreatureIds.empty())
        return false;
    const auto floor = static_cast<uint16_t>(1u << firstFloor);
    if (!(m_hidingKnown & floor)) {
        TWorldMapStorage* storage = tibia::game::currentWorldMapStorage();
        const std::optional<bool> hidden =
            storage ? storage->hiddenByFloorsAbove(m_coordinate, m_contents.oversized, firstFloor) : std::nullopt;
        // Sprites are still loading: the field is drawn, and asked again next time.
        if (!hidden)
            return false;
        m_hidingKnown |= floor;
        if (*hidden)
            m_hidden |= floor;
    }
    return (m_hidden & floor) != 0 && !hasLight();
}

bool TWorldMapField::isPickable() const
{
    for (const auto& entry : m_stack) {
        const TAppearanceType* type = entryThingType(entry);
        if (type && (type->isGround() || type->isOnBottom()) && !type->isIgnoreLook())
            return true;
    }
    return false;
}

void TWorldMapField::updateContents()
{
    TContents contents;
    const TAppearanceType* lowest = m_stack.empty() ? nullptr : entryThingType(m_stack.front());
    for (const appearances::TAppearanceInstancePtr& entry : m_stack) {
        if (entry->creatureId() != 0) {
            contents.creature = true;
            continue;
        }
        const TAppearanceType* type = entryThingType(entry);
        if (!type)
            continue;
        const bool floorPart = type->isGroundBorder() || (type == lowest && type->isGround());
        contents.plainBank |= floorPart && type->isSingleDimension();
        contents.wideBank |= floorPart && type->getWidth() == 2 && type->getHeight() == 2;
        contents.fullBank |= type->isFullGround();
        contents.top |= type->isOnTop();
        contents.common |= stackOrder(entry) == 5;
        contents.light |= type->hasLight();
        contents.unpassable |= type->isNotWalkable();
        contents.oversized |= !type->isSingleDimension() || type->hasElevation() || type->hasDisplacement();
    }
    m_contents = contents;
}

bool TWorldMapField::hasLight() const
{
    return m_contents.light
        || std::ranges::any_of(effectAppearances(), [](const appearances::TAppearanceInstancePtr& effect) {
               return effect && effect->thingType() && effect->thingType()->hasLight();
           });
}

bool TWorldMapField::isFullyOpaque() const {
    if (m_contents.fullBank)
        return true;

    for (const auto& entry : m_stack) {
        if (entry->creatureId() != 0)
            continue;
        if (const TAppearanceType* type = entryThingType(entry); type && type->isOpaque())
            return true;
    }

    return false;
}

bool TWorldMapField::isLoading() const {
    // A sprite of an object on the field is still being decoded.
    const auto typeIsLoading = [](const TAppearanceType& type) {
        for (const auto& [group, info] : type.frameGroups()) {
            for (const uint32_t id : info.spriteIds()) {
                if (!tibia::sprites::TSpriteSystem::instance().isSpriteReady(id))
                    return true;
            }
        }
        return false;
    };
    for (const auto& entry : m_stack) {
        if (entry->creatureId() != 0)
            continue;
        if (const TAppearanceType* type = entryThingType(entry); type && typeIsLoading(*type))
            return true;
    }

    return false;
}

} // namespace tibia::worldmap
