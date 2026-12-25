#include "PlayerTravel.h"

#include "GameUtils.h"
#include "Places.h"
#include "PlayerNodes.h"

namespace
{
    /**
     * Queues the player's move: PlayerCharacter::queuedTargetLoc, every field filled as the game's own moves fill it
     * (PlayerCharacter::ReturnToLastKnownGoodPosition, CenterOnCell: Fallout4VR.exe 0xF09BEF, 0xF03A4C). `world` for an
     * exterior, `interior` for an interior, the other null.
     */
    void queueMove(RE::PlayerCharacter& player, RE::TESWorldSpace* world, RE::TESObjectCELL* interior, const RE::NiPoint3& position, const float heading)
    {
        auto& target = player.queuedTargetLoc;
        target.world = world;
        target.interior = interior;
        target.transitionTel = nullptr;
        target.location = position;
        target.angle = RE::NiPoint3(0.0f, 0.0f, heading);
        target.walkThroughDoor = nullptr;
        target.arrivalFunc = nullptr;
        target.arrivalFuncData = nullptr;
        target.furnitureRef = {};
        target.fastTravelMarker = {};
        target.fastTravelDist = 0.0f;
        target.resetWeather = true;
        target.allowAutoSave = true;
        target.preventLoadMenu = false;
        target.skyTransition = false;
        target.isValid = true;
    }
}

namespace f4cf::game
{
    /**
     * What keeps the player from being moved now, none where a move works: no game loaded, a game menu that takes the
     * input, while which the game drops a queued move, or the player in furniture, from which the move loads without end.
     * Workshop mode is no reason: a move ends it. Every move here checks this itself; ask it for the reason.
     */
    std::optional<PlayerMoveBlock> getPlayerMoveBlock()
    {
        const auto player = getLoadedPlayer();
        if (!player) {
            return PlayerMoveBlock::NoGame;
        }
        if (isGameMenuTakingInput()) {
            return PlayerMoveBlock::GameMenu;
        }
        if (player->currentProcess && player->currentProcess->GetOccupiedFurniture()) {
            return PlayerMoveBlock::Furniture;
        }
        return std::nullopt;
    }

    /**
     * Whether a form is a place movePlayerTo() takes: a worldspace, or an interior cell. Not an exterior cell, whose
     * positions are its worldspace's.
     */
    bool isPlayerDestination(const RE::TESForm& form)
    {
        if (const auto cell = form.As<RE::TESObjectCELL>()) {
            return cell->IsInterior();
        }
        return form.As<RE::TESWorldSpace>() != nullptr;
    }

    /**
     * Moves the player to a position in a worldspace or an interior cell, facing `heading` (radians, 0 north). The game
     * moves on a later frame, through a loading screen where the place is not loaded, and may autosave: until then
     * player->queuedTargetLoc.isValid is true. False, and nothing moves, where getPlayerMoveBlock() has a reason or the
     * form is no such place.
     */
    bool movePlayerTo(RE::TESForm& place, const RE::NiPoint3& position, const float heading)
    {
        if (getPlayerMoveBlock() || !isPlayerDestination(place)) {
            return false;
        }
        queueMove(*getPlayer(), place.As<RE::TESWorldSpace>(), place.As<RE::TESObjectCELL>(), position, heading);
        return true;
    }

    /**
     * Moves the player to a reference anywhere in the game, onto its position and facing as it does, as the console's
     * moveto; a persistent one is found while its cell is not loaded too. The move is made as movePlayerTo() a place makes
     * it. False where getPlayerMoveBlock() has a reason or the reference is in no cell.
     */
    bool movePlayerTo(const RE::TESObjectREFR& reference)
    {
        const auto cell = getReferenceCell(reference);
        if (!cell || getPlayerMoveBlock()) {
            return false;
        }
        queueMove(*getPlayer(), getWorldspace(*cell), cell->IsInterior() ? cell : nullptr, reference.data.location, reference.data.angle.z);
        return true;
    }

    /**
     * Moves the player into a cell with no position known, as the console's coc: to its COC marker, else to one of its doors. The
     * game moves on a later frame. False where getPlayerMoveBlock() has a reason or the game finds no place in the cell.
     */
    bool movePlayerToCell(RE::TESObjectCELL& cell)
    {
        return !getPlayerMoveBlock() && getPlayer()->CenterOnCell(nullptr, &cell);
    }

    /**
     * Moves the player to a grid square of a worldspace, 4096 units a side and 0, 0 at its center, as the console's cow:
     * to the cell's COC marker, else a spot of it on the ground. The cell is read from the plugins where it is not loaded.
     * The game moves on a later frame. False where getPlayerMoveBlock() has a reason or no plugin has a cell there.
     */
    bool movePlayerToSquare(RE::TESWorldSpace& world, const std::int32_t x, const std::int32_t y)
    {
        const auto tes = RE::TES::GetSingleton();
        if (!tes || getPlayerMoveBlock()) {
            return false;
        }
        // as cow has it (Fallout4VR.exe 0x5099E0), without the empty cell it makes where the plugins have none
        tes->CancelMasterFileLoads();
        auto cell = world.GetCellFromKey((static_cast<std::uint32_t>(x) << 16) | (static_cast<std::uint32_t>(y) & 0xFFFF));
        if (!cell) {
            cell = world.LoadCell(x, y);
        }
        tes->ResumeMasterFileLoads();
        return cell && getPlayer()->CenterOnCell(nullptr, cell);
    }

    /**
     * Moves a reference, an actor from anywhere too, to a position in the cell the player is in, facing `heading`
     * (radians), as Papyrus ObjectReference.MoveTo: an actor stops what it does and warps there. False where no game is
     * loaded or the player is in no cell.
     */
    bool moveToPlayer(RE::TESObjectREFR& reference, const RE::NiPoint3& position, const float heading)
    {
        const auto player = getLoadedPlayer();
        const auto cell = player ? player->GetParentCell() : nullptr;
        if (!cell) {
            return false;
        }
        auto target = player->GetHandle();
        reference.MoveTo(target, cell, getWorldspace(*cell), position, RE::NiPoint3(0.0f, 0.0f, heading));
        return true;
    }
}
