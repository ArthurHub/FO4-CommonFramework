#pragma once

// Sounds of the load order played by the engine from code. Game thread only.
namespace f4cf::game
{
    std::optional<RE::BSSoundHandle> playSound(const RE::BGSSoundDescriptorForm& sound, RE::TESObjectREFR& source);
    void stopSound(RE::BSSoundHandle& handle);
}
