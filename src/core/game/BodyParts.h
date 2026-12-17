#pragma once

#include <cstdint>
#include <string>

// An actor's body parts, by the limb a Hit names (Hits.h), as VATS shows them. Game thread only.
namespace f4cf::game
{
    const RE::BGSBodyPart* getBodyPart(const RE::Actor& actor, std::int32_t limb);
    std::string getBodyPartName(const RE::Actor& actor, std::int32_t limb);
}
