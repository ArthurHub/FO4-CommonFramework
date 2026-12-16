#include "MapMarkers.h"

#include "GameText.h"

namespace
{
    using Flag = RE::MapMarkerData::Flag;

    // the change flag that has the save keep a marker's flags, as the console's tmm and AddToMap set it after they change
    // them (Fallout4VR.exe 0x500BF3, 0x4E3333): the reference's game-only extra data, where its marker is
    constexpr std::uint32_t CHANGE_MAP_MARKER_FLAGS = RE::CHANGE_TYPE::kRefrExtraGameOnly;
}

namespace f4cf::game
{
    /**
     * Every map marker of the load order, in no order, wherever the player is: the references with map marker data in each
     * worldspace's persistent cell, read under the cell's lock, as the game's own list of them is read
     * (TESObjectCELL::AddMapMarkersToList). Disabled, hidden and unnamed ones too. Empty before the game's data is loaded.
     * It walks every persistent reference of every worldspace: keep the list rather than read it each frame.
     */
    std::vector<MapMarker> getMapMarkers()
    {
        std::vector<MapMarker> markers;
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return markers;
        }
        for (const auto world : dataHandler->GetFormArray<RE::TESWorldSpace>()) {
            const auto cell = world ? world->persistentCell : nullptr;
            if (!cell) {
                continue;
            }
            cell->CellRefLockEnter();
            for (const auto& reference : cell->references) {
                const auto data = reference ? reference->GetMapMarkerData() : nullptr;
                if (!data) {
                    continue;
                }
                const auto name = data->fullName.c_str();
                markers.push_back({ .reference = reference,
                    .worldspace = world,
                    .name = name ? gameTextToUtf8(name) : std::string(),
                    .shown = data->flags.all(Flag::kVisible),
                    .fastTravel = data->flags.all(Flag::kCanTravelTo),
                    .hidden = data->flags.all(Flag::kHidden) });
            }
            cell->CellRefLockLeave();
        }
        return markers;
    }

    /**
     * Shows a map marker on the map, and with `fastTravel` makes it a fast travel target too, as the console's tmm does with
     * every marker: the flags set, the change marked for the save to keep, and the map told. No discovery's message or
     * experience. One the game hides is left, as tmm leaves it.
     */
    MapMarkerReveal revealMapMarker(RE::TESObjectREFR& marker, const bool fastTravel)
    {
        const auto data = marker.GetMapMarkerData();
        if (!data) {
            return MapMarkerReveal::NotMarker;
        }
        if (data->flags.all(Flag::kHidden)) {
            return MapMarkerReveal::Hidden;
        }
        if (data->flags.all(Flag::kVisible) && (data->flags.all(Flag::kCanTravelTo) || !fastTravel)) {
            return MapMarkerReveal::AlreadyRevealed;
        }
        data->flags.set(Flag::kVisible);
        if (fastTravel) {
            data->flags.set(Flag::kCanTravelTo);
        }
        marker.AddChange(CHANGE_MAP_MARKER_FLAGS);
        auto handle = marker.GetHandle();
        RE::TravelMarkerStateChange::NotifyOfChange(handle, data, 0, true);
        return MapMarkerReveal::Revealed;
    }
}
