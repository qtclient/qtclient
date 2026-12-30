#include "input/keyboardinputtogameactionconverter.h"

#include "input/playermovementinputinterpreter.h"


#include <utility>

namespace tibia::input {

TKeyboardInputToGameActionConverter::TKeyboardInputToGameActionConverter(
    std::shared_ptr<const TPlayerMovementInputInterpreter> pPlayerMovementInputInterpreter)
    : cip::tibia::input::TKeyboardInputToGameActionConverter(nullptr)
    , m_pPlayerMovementInputInterpreter(std::move(pPlayerMovementInputInterpreter))
    , m_pMovementIntent(std::make_shared<TMovementIntentStop>())
{
}

TKeyboardInputToGameActionConverter::~TKeyboardInputToGameActionConverter() = default;

TMovementIntentPtr TKeyboardInputToGameActionConverter::updateMovementIntent()
{
    using creatures::EMovementDirection;
    using creatures::ECreatureLookDirection;
    const TPlayerMovementInputInterpreter& input = *m_pPlayerMovementInputInterpreter;
    auto walk = EMovementDirection::None;
    if (input.walksNorth())
        walk = EMovementDirection::North;
    else if (input.walksSouth())
        walk = EMovementDirection::South;
    else if (input.walksWest())
        walk = EMovementDirection::West;
    else if (input.walksEast())
        walk = EMovementDirection::East;
    else if (input.walksNorthWest())
        walk = EMovementDirection::NorthWest;
    else if (input.walksNorthEast())
        walk = EMovementDirection::NorthEast;
    else if (input.walksSouthWest())
        walk = EMovementDirection::SouthWest;
    else if (input.walksSouthEast())
        walk = EMovementDirection::SouthEast;
    if (walk != EMovementDirection::None) {
        m_pMovementIntent = std::make_shared<TMovementIntentDirection>(walk);
        return m_pMovementIntent;
    }
    if (input.rotatesNorth())
        m_pMovementIntent = std::make_shared<TMovementIntentRotate>(static_cast<int>(ECreatureLookDirection::North));
    else if (input.rotatesEast())
        m_pMovementIntent = std::make_shared<TMovementIntentRotate>(static_cast<int>(ECreatureLookDirection::East));
    else if (input.rotatesWest())
        m_pMovementIntent = std::make_shared<TMovementIntentRotate>(static_cast<int>(ECreatureLookDirection::West));
    else if (input.rotatesSouth())
        m_pMovementIntent = std::make_shared<TMovementIntentRotate>(static_cast<int>(ECreatureLookDirection::South));
    else
        m_pMovementIntent = std::make_shared<TMovementIntentStop>();
    return m_pMovementIntent;
}

TMovementIntentPtr TKeyboardInputToGameActionConverter::changedMovementIntent()
{
    const TMovementIntentPtr previous = movementIntent();
    TMovementIntentPtr intent = updateMovementIntent();
    if (*previous == *intent)
        return nullptr;
    return intent;
}

}
