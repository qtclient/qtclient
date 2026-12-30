#pragma once

#include "worldmap/coordinates.h"

#include <cip_gen.h>

#include "appearances/appearanceinstance.h"
#include "appearances/appearancetypefwd.h"

#include <memory>
#include <optional>
#include <vector>

namespace tibia {
namespace creatures {
class TCreature;
}
}

namespace tibia {
namespace worldmap {

/// A creature's stack row: its placeholder on the field stack and the creature's id.
struct TStackCreatureEntry
{
    int stackIndex = -1;
    uint32_t creatureId = 0;
    appearances::TAppearanceInstancePtr appearance;
};

/// An object of a field and its stack position (CipSoft: appearance + stackpos + creatureId).
/// For a creature the appearance is the creature's outfit instance, not its placeholder.
struct TFieldObject
{
    int stackPosition = -1;
    uint32_t creatureId = 0;
    appearances::TAppearanceInstancePtr appearance;

    explicit operator bool() const { return stackPosition >= 0; }

    uint16_t clientId() const;
};

/// A field of the stored map: its objects in stack order (a creature is its
/// placeholder), at most the stack limit of them, and their draw list.
class TWorldMapField final : public cip::tibia::worldmap::TWorldMapField
{
    Q_OBJECT
public:
    /// A field at `coordinate` holding at most `stackLimit` objects (the
    /// storage gives 10).
    TWorldMapField(const TWorldMapCoordinate& coordinate, uint8_t stackLimit, QObject* parent = nullptr);
    /// The creatures still on the field leave it: they are no longer placed on a field.
    ~TWorldMapField() override;

    const TWorldMapCoordinate& coordinate() const { return m_coordinate; }

    const TWorldMapCoordinate& getPosition() const { return m_coordinate; }
    const TWorldMapCoordinate& position() const { return m_coordinate; }
    /// The most objects the field holds.
    uint8_t stackLimit() const { return m_stackLimit; }

    void addWalkingCreature(uint32_t creatureId);
    void removeWalkingCreature(uint32_t creatureId);

    /// The effect storage changed the effects on this field.
    void effectsChanged();
    /// The objects leave the field and `objects` take their place, in order;
    /// those past the stack limit are left out.
    void setObjects(const std::vector<appearances::TAppearanceInstancePtr>& objects);
    /// Puts `object` at `stackPosition` (at the end when past it); a creature
    /// is placed on a field. Returns the object pushed past the stack limit,
    /// which is no longer on the field, or null.
    appearances::TAppearanceInstancePtr insertObject(const appearances::TAppearanceInstancePtr& object,
                                                     uint8_t stackPosition);
    /// Puts `object` where its kind sorts on the stack. Returns the object
    /// pushed past the stack limit, or `object` itself when it sorts past the
    /// limit and is not taken.
    appearances::TAppearanceInstancePtr addObject(const appearances::TAppearanceInstancePtr& object);
    /// Takes the object at `stackPosition` off the field (a creature is no
    /// longer placed on a field); null when the position is past the stack.
    appearances::TAppearanceInstancePtr removeObject(uint8_t stackPosition);
    /// The object at `stackPosition` leaves and `object` takes its place.
    /// Returns the object that left.
    appearances::TAppearanceInstancePtr replaceObject(const appearances::TAppearanceInstancePtr& object,
                                                      uint8_t stackPosition);

    /// The objects in draw order: the leading bank, clip and bottom objects
    /// in stack order, then the rest of the stack from its end.
    const std::vector<appearances::TAppearanceInstancePtr>& drawList() const { return m_drawList; }
    /// The object a drag from this field moves: top-down, top objects passed
    /// over, the first object that is no creature unless it cannot be moved,
    /// else the creature drawn highest above it. Bank, clip and bottom objects
    /// end the search.
    TFieldObject moveObject() const;
    /// The object a use on this field uses: the first object to force a use
    /// among the bank, clip, bottom, top objects and creatures leading the
    /// stack, else the object after them, stepping back over creatures and
    /// liquid pools; the bank when nothing else is left.
    TFieldObject useObject() const;
    /// The corpse with contents drawn highest.
    TFieldObject quickLootObject() const;
    /// The object a look looks at: the last of the leading bank, clip, bottom
    /// and top objects (a top object only when something follows it), objects
    /// with ignore look skipped; the bottom of the stack by default.
    TFieldObject lookObject() const;
    /// The object a use with targets: the first object to force a use or past
    /// the leading bank, clip, bottom and top objects (at most the last one),
    /// or the one before a liquid pool.
    TFieldObject multiUseObject() const;
    /// The creature drawn on top: the last creature of the draw list.
    TFieldObject topCreature() const;
    /// Stack position of an object, 0xff when it is not on this field.
    int stackPositionOf(const appearances::TAppearanceInstancePtr& appearance) const;
    /// The mouse can pick this field: it has a bank or bottom object without
    /// ignore look.
    bool isPickable() const;

    const std::vector<uint32_t>& walkingCreatureIds() const { return m_walkingCreatureIds; }
    /// CipSoft field stack: the objects' instances and the creatures' placeholders.
    const std::vector<appearances::TAppearanceInstancePtr>& appearances() const { return m_stack; }
    appearances::TAppearanceInstancePtr appearanceAt(int stackPos) const;
    uint16_t itemClientIdAt(int stackPos) const;
    uint32_t stackCreatureId(int stackPos) const;
    /// Takes the creature instance at `stackPos` off the field; null when
    /// none is there.
    appearances::TAppearanceInstancePtr takeCreatureInstance(int stackPos);
    /// Advances every instance's animation to `nowMs` (CIP v45).
    void updateAnimations(qint64 nowMs);
    /// The creature changed its look: its placeholder stays on the stack; the
    /// field recomputes its flags from the new outfit and redraws.
    void syncCreatureStackAppearance(uint32_t creatureId);
    /// The graphical effects on this field, from the effect storage.
    const std::vector<appearances::TAppearanceInstancePtr>& effectAppearances() const;
    std::vector<TStackCreatureEntry> stackCreatureEntries() const;

    /// Non-creature stack rows as CIP appearance/typeId hits (no ItemPtr keep-alive).
    struct TFieldItemHit
    {
        uint16_t typeId = 0;
        int stackPos = -1;
        bool ok() const { return typeId != 0 && stackPos >= 0; }
    };
    std::vector<TFieldItemHit> itemHits() const;
    /// Top use target as typeId + stackPos (CIP use / rope / ladder; no ThingPtr).
    TFieldItemHit topUseHit() const;
    /// Speed of the first ground item in the stack, 255 without one.
    int movementGroundSpeed() const;
    /// A bank object lies here.
    bool hasBank() const;
    /// The creatures on the field, in stack order.
    std::vector<std::shared_ptr<tibia::creatures::TCreature>> creatures() const;
    /// An object of the field is a bottom object.
    bool hasBottom() const;
    /// An object of the field blocks sight (unsight).
    bool hasUnsight() const;
    /// An object of the field is never hidden.
    bool hasDontHide() const;
    /// An object of the field is translucent.
    bool hasTranslucent() const;
    /// An unpassable object or another unpassable creature stands here.
    bool blocksMovement() const;
    /// An object that is no creature cannot be passed.
    bool hasUnpassableObject() const;
    /// The field hides the floor below it (updated with the stack).
    bool isOpaque() const { return m_opaque; }
    /// Height of the stacked objects in pixels, at most 24 (updated with the stack).
    uint8_t objectElevation() const { return m_objectElevation; }
    /// The field blocks sight (updated with the stack).
    bool blocksSight() const { return m_blocksSight; }
    /// The automap colour of the highest object that has one; none without one.
    /// qtclient: the colour is the automap palette index qtclient's types carry.
    std::optional<uint8_t> minimapColor() const;
    /// An object the path finder avoids lies here.
    bool hasAvoidedObject() const;
    /// The path finder keeps off the field: an object to avoid lies on it, or
    /// else a creature stands on it.
    bool hasAvoidedObjectOrCreature() const;
    /// A type and creature id per stack position (flag scans).
    struct TStackView
    {
        const TAppearanceType* type = nullptr;
        uint32_t creatureId = 0;
    };
    std::vector<TStackView> stackView() const;
    int thingCount() const { return static_cast<int>(m_stack.size()); }

    bool isWalkable(bool ignoreCreatures = false) const;
    /// Whether the field can be stepped onto, from its stack in order: 0 free,
    /// 1 blocked, 2 unsure.
    int walkState() const;
    bool isFullyOpaque() const;
    bool isEmpty() const { return m_stack.empty(); }
    bool isDrawable() { return !isEmpty() || !m_walkingCreatureIds.empty() || hasEffect(); }
    /// The floors from `firstFloor` up to the one above leave nothing of the
    /// field to see. The answer is kept until forgetHiding().
    bool isHiddenByFloorsAbove(int firstFloor);
    void forgetHiding() { m_hidingKnown = m_hidden = 0; }
    bool isLoading() const;

    bool hasEffect() const;
    /// The bank or a clip fills two by two fields.
    bool hasWideBank() const { return m_contents.wideBank; }
    bool hasCreatures() const { return m_contents.creature; }
    bool hasTopItem() const { return m_contents.top; }
    bool hasCommonItem() const { return m_contents.common; }
    /// An object or an effect on the field shines.
    bool hasLight() const;

    /// Light from the floors below does not come through.
    bool canShade() const { return isFullyOpaque() || m_contents.plainBank || m_contents.wideBank; }
    void notifyAppearanceInstancesChanged() { Q_EMIT appearanceInstancesChanged(this); }

Q_SIGNALS:
    void appearanceInstancesChanged(const TWorldMapField* field);

private:
    /// The stack entry at `stackIndex` as an object, at its stack position.
    TFieldObject fieldObject(int stackIndex) const;
    /// A stack entry as an object, at its stack position.
    TFieldObject fieldObject(const appearances::TAppearanceInstancePtr& entry) const;
    /// Copies the stack into the draw list: the leading bank, clip and bottom
    /// objects keep their order, the rest is reversed.
    void rebuildDrawList();
    /// The stack changed: draw list, elevations, view flags and
    /// contents follow it, then the change is announced.
    void objectsChanged();
    /// Where an object sorts on the stack: 0 bank, 1 clip, 2 bottom, 3 top,
    /// 4 creature, 5 any other object.
    static int stackOrder(const appearances::TAppearanceInstancePtr& entry);
    /// The stack position an object without one takes.
    int insertionIndex(const appearances::TAppearanceInstancePtr& entry) const;
    /// Sets each object's elevation and the hangables' hook side from the stack.
    void updateElevation();
    /// Recomputes isOpaque and blocksSight from the stack.
    void updateViewFlags();
    /// Recomputes m_contents from the stack.
    void updateContents();

    /// What lies on the field (updated with the stack).
    struct TContents
    {
        /// The bank at the bottom of the stack, or a clip, fills one field.
        bool plainBank = false;
        /// The bank at the bottom of the stack, or a clip, fills two by two fields.
        bool wideBank = false;
        bool fullBank = false;
        bool top = false;
        bool common = false;
        bool creature = false;
        bool light = false;
        bool unpassable = false;
        /// An object reaches past its field.
        bool oversized = false;
    };

    std::vector<uint32_t> m_walkingCreatureIds;
    /// The field's objects in stack order; a creature is its placeholder.
    std::vector<appearances::TAppearanceInstancePtr> m_stack;
    /// The objects in draw order (rebuilt with the stack).
    std::vector<appearances::TAppearanceInstancePtr> m_drawList;

    TContents m_contents;
    /// Per first floor: isHiddenByFloorsAbove was asked, and its answer.
    uint16_t m_hidingKnown{ 0 };
    uint16_t m_hidden{ 0 };

    TWorldMapCoordinate m_coordinate;
    uint8_t m_stackLimit{ 10 };
    bool m_opaque{ false };
    uint8_t m_objectElevation{ 0 };
    bool m_blocksSight{ false };
};

}
}
