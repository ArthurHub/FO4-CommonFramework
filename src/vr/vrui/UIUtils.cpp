#include "UIUtils.h"

#include <cmath>

#include "core/ModBase.h"
#include "core/game/PlayerNodes.h"
#include "vr/game/VRPlayerNodes.h"
#include "vr/input/VRControllersHaptic.h"

namespace f4cf::vrui
{
    /**
     * Get node of the primary hand wand to attach UI to.
     */
    RE::NiNode* UIUtils::getPrimaryWandAttachNode()
    {
        return game::getVRPlayerNodes()->primaryUIAttachNode;
    }

    /**
     * Get node of the offhand wand to attach UI to.
     */
    RE::NiNode* UIUtils::getOffhandWandAttachNode()
    {
        return game::getVRPlayerNodes()->secondaryUIOffsetNode;
    }

    /**
     * Get node of the HMD to attach UI to.
     */
    RE::NiNode* UIUtils::getHMDAttachNode()
    {
        return RE::NiNodeUtils::FindNode(game::getVRPlayerNodes()->uprightHmdNode, "world_HMD_info.nif");
    }

    /**
     * Get the node of the HMD that a UI staying in the world is attached to: UprightHmdNode, which no HUD mod
     * scales or hides, unlike the HUD's info node under it.
     */
    RE::NiNode* UIUtils::getHMDWorldAttachNode()
    {
        return game::getVRPlayerNodes()->uprightHmdNode;
    }

    /**
     * Whether a UI can be placed in, and drawn at, the given transform: all of it finite, and a scale that is not
     * 0 or close to it. A node a mod scaled to 0 fails it; the UI under it would draw nothing, and its inverse,
     * which a root's base is made with, is a division by 0.
     */
    bool isUsableTransform(const RE::NiTransform& transform)
    {
        constexpr float MIN_USABLE_SCALE = 0.0001f;
        // the rows have a fourth, padding column, which is not read
        for (int row = 0; row < 3; row++) {
            for (int column = 0; column < 3; column++) {
                if (!std::isfinite(transform.rotate.entry[row][column])) {
                    return false;
                }
            }
        }
        return std::isfinite(transform.translate.x) && std::isfinite(transform.translate.y) && std::isfinite(transform.translate.z) && std::isfinite(transform.scale) &&
               transform.scale > MIN_USABLE_SCALE;
    }

    /**
     * Is the game played left-handed.
     */
    bool UIUtils::isLeftHandedMode()
    {
        return RE::VRSettings::IsLeftHandedMode();
    }

    /**
     * Trigger haptic on the hand that pressed, to indicate interaction with the VR UI.
     */
    void UIUtils::triggerInteractionHeptic(const bool primaryHand)
    {
        input::haptics().trigger(primaryHand ? input::Hand::Primary : input::Hand::Offhand, input::HapticPattern::Click);
    }

    /**
     * Find node by name in the given subtree of the given root node.
     */
    RE::NiNode* UIUtils::findNode(RE::NiNode* node, const char* nodeName)
    {
        return RE::NiNodeUtils::FindNode(node, nodeName);
    }
}
