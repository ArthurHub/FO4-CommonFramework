#pragma once

#include "UIElement.h"

namespace f4cf::vrui
{
    struct UIUtils
    {
        static RE::NiNode* getPrimaryWandAttachNode();
        static RE::NiNode* getOffhandWandAttachNode();
        static RE::NiNode* getHMDAttachNode();
        static RE::NiNode* getHMDWorldAttachNode();
        static bool isLeftHandedMode();
        static void triggerInteractionHeptic(bool primaryHand);
        static RE::NiNode* findNode(RE::NiNode* node, const char* nodeName);
    };

    bool isUsableTransform(const RE::NiTransform& transform);
}
