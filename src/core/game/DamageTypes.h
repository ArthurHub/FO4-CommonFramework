#pragma once

#include <optional>

#include "DamageKinds.h"

// The game's damage types (RE::BGSDamageType), which a Hit (Hits.h), a weapon's damage and an armor's resistance are listed
// by. Any thread: it reads records alone.
namespace f4cf::game
{
    std::optional<DamageKind> getDamageKind(const RE::TESForm& type, const RE::TESForm* weapon = nullptr);

    // Internal: the kind by a type's resistance, for the unit tests, which have no game
    std::optional<DamageKind> damageKindOfResistance(const RE::ActorValueInfo* resistance, const RE::ActorValue& values);
}
