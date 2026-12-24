#include "Places.h"

#include <cmath>
#include <unordered_set>

#include "Forms.h"
#include "PlayerNodes.h"

namespace f4cf::game
{
    /**
     * The worldspace of an exterior cell, null for an interior. An interior cell's `worldSpace` member is no pointer: it
     * shares its memory with a file offset.
     */
    RE::TESWorldSpace* getWorldspace(const RE::TESObjectCELL& cell)
    {
        return cell.IsInterior() ? nullptr : cell.worldSpace;
    }

    /**
     * The cell a reference is in, also while that cell is not loaded: a persistent reference then has no parent cell, and
     * this is the one it is saved in, which in an exterior is the worldspace's persistent cell. Null for one in no cell.
     */
    RE::TESObjectCELL* getReferenceCell(const RE::TESObjectREFR& reference)
    {
        const auto cell = reference.GetParentCell();
        return cell ? cell : reference.GetSaveParentCell();
    }

    /**
     * A cell's name as the game shows it, in UTF-8; for an exterior cell with none, as most are, its worldspace's. Empty
     * for an interior with no name.
     */
    std::string getCellName(const RE::TESObjectCELL& cell)
    {
        auto name = getFormName(cell);
        if (const auto world = name.empty() ? getWorldspace(cell) : nullptr) {
            return getFormName(*world);
        }
        return name;
    }

    /**
     * What the place a reference is at is called, the player's for "where am I", in UTF-8: its location's name
     * ("Sanctuary Hills"), else its cell's, else its worldspace's ("Commonwealth"). Empty where none has a name, as in a
     * test cell.
     */
    std::string getPlaceName(const RE::TESObjectREFR& reference)
    {
        if (const auto location = reference.GetCurrentLocation()) {
            if (auto name = getFormName(*location); !name.empty()) {
                return name;
            }
        }
        const auto cell = getReferenceCell(reference);
        return cell ? getCellName(*cell) : std::string();
    }

    /**
     * The loaded cells whose references may be near the player, from the engine's own grid of them: an interior's own cell alone; in an exterior the loaded
     * grid, 25 cells at uGridsToLoad 5, and the worldspace's persistent cell, which holds its persistent references
     * wherever they stand. One of those in a loaded cell is in both cells' lists. Empty while the player is in no cell.
     */
    std::vector<RE::TESObjectCELL*> getCellsAroundPlayer()
    {
        std::vector<RE::TESObjectCELL*> cells;
        const auto player = getPlayer();
        const auto cell = player ? player->GetParentCell() : nullptr;
        if (!cell) {
            return cells;
        }
        if (cell->IsInterior()) {
            cells.push_back(cell);
        } else if (const auto world = getWorldspace(*cell)) {
            const auto tes = RE::TES::GetSingleton();
            const auto grid = tes ? tes->gridCells : nullptr;
            for (std::uint32_t x = 0; grid && x < static_cast<std::uint32_t>(grid->dimension); ++x) {
                for (std::uint32_t y = 0; y < static_cast<std::uint32_t>(grid->dimension); ++y) {
                    if (const auto loaded = grid->GetCell(x, y); loaded && loaded->IsAttached()) {
                        cells.push_back(loaded);
                    }
                }
            }
            if (world->persistentCell) {
                cells.push_back(world->persistentCell);
            }
        }
        return cells;
    }

    /**
     * Every reference within `radius` game units of a point near the player, each once and in no order, over
     * getCellsAroundPlayer(), read under each cell's lock. All but the player: disabled and deleted ones too, so check what
     * you use. An exterior walks some 38,000 references in half a millisecond: a few times a second, not each frame.
     */
    std::vector<NearbyReference> findReferencesNear(const RE::NiPoint3& origin, const float radius)
    {
        std::vector<NearbyReference> found;
        const auto player = getPlayer();
        const float radiusSq = radius * radius;
        // a persistent reference of a loaded cell is in that cell's list and in the persistent cell's too
        std::unordered_set<const RE::TESObjectREFR*> seen;
        for (const auto cell : getCellsAroundPlayer()) {
            cell->CellRefLockEnter();
            for (const auto& reference : cell->references) {
                if (!reference || reference.get() == player) {
                    continue;
                }
                const auto& at = reference->data.location;
                const float dx = at.x - origin.x;
                const float dy = at.y - origin.y;
                const float dz = at.z - origin.z;
                const float distanceSq = dx * dx + dy * dy + dz * dz;
                if (distanceSq <= radiusSq && seen.insert(reference.get()).second) {
                    found.push_back({ .reference = reference, .distance = std::sqrt(distanceSq) });
                }
            }
            cell->CellRefLockLeave();
        }
        return found;
    }
}
