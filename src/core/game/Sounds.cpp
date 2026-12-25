#include "Sounds.h"

namespace
{
    // the usage flag the game and other mods play a sound of the world with; what the others do is not known
    constexpr std::uint32_t WORLD_SOUND = 0x10;
}

namespace f4cf::game
{
    /**
     * Plays a sound where a reference is, following its 3D, by the sound's own category, volume and falloff. None where the
     * engine has nothing to play for it, as for a sound whose conditions or file are missing. The handle stops it (stopSound);
     * one let go goes on to its end, and a looping sound then for good.
     */
    std::optional<RE::BSSoundHandle> playSound(const RE::BGSSoundDescriptorForm& sound, RE::TESObjectREFR& source)
    {
        const auto audio = RE::BSAudioManager::GetSingleton();
        RE::BSSoundHandle handle;
        if (!audio || !audio->GetSoundHandle(handle, &sound, 0.0f, WORLD_SOUND) || !handle.IsValid()) {
            return std::nullopt;
        }
        handle.SetPosition(source.GetPosition());
        if (const auto node = source.Get3D()) {
            handle.SetObjectToFollow(node);
        }
        if (!handle.Play()) {
            handle.Release();
            return std::nullopt;
        }
        return handle;
    }

    /**
     * Stops a sound and gives it back to the engine; nothing for one that ended or an empty handle.
     */
    void stopSound(RE::BSSoundHandle& handle)
    {
        if (handle.IsValid()) {
            handle.Stop();
            handle.Release();
        }
        handle = {};
    }
}
