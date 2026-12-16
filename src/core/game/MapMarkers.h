#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The map markers of the load order, and showing one on the map. Game thread only: a marker is a reference, which the game
// changes as it runs, not a record an index can read on a worker. Of one marker at hand, RE::TESObjectREFR::GetMapMarkerData()
// has the flags now.
namespace f4cf::game
{
    /**
     * A map marker as getMapMarkers() found it: its reference, where it stands and which way it faces are there, and its name
     * and flags as they were then. A save loaded brings its own flags, so read the markers again after one.
     */
    struct MapMarker
    {
        RE::NiPointer<RE::TESObjectREFR> reference; // never null
        RE::TESWorldSpace* worldspace = nullptr; // never null
        std::string name; // in UTF-8, empty where it has none
        bool shown = false; // on the map: discovered
        bool fastTravel = false; // a fast travel target: visited
        bool hidden = false; // the game keeps it off the map
    };

    /**
     * What revealMapMarker() did.
     */
    enum class MapMarkerReveal : std::uint8_t
    {
        Revealed,
        AlreadyRevealed, // it was as asked
        Hidden, // left as it is: the game keeps it off the map
        NotMarker, // the reference is no map marker
    };

    std::vector<MapMarker> getMapMarkers();
    MapMarkerReveal revealMapMarker(RE::TESObjectREFR& marker, bool fastTravel);
}
