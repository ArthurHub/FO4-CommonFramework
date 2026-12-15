#include "KeyboardPlace.h"

#include <imgui.h>

namespace f4cf::imgui
{
    namespace
    {
        /**
         * The field told in the last ImGui frame to have the keyboard below its canvas: the field that was edited
         * then, in its context. One field is edited at a time, so one is kept.
         */
        class KeyboardBelowFields
        {
        public:
            static KeyboardBelowFields& get()
            {
                static KeyboardBelowFields instance;
                return instance;
            }

            void set(const ImGuiID field)
            {
                _context = ImGui::GetCurrentContext();
                _field = field;
                _frame = ImGui::GetFrameCount();
            }

            bool has(const ImGuiID field) const
            {
                return field != 0 && field == _field && _context == ImGui::GetCurrentContext() && _frame == ImGui::GetFrameCount();
            }

        private:
            KeyboardBelowFields() = default;

            const ImGuiContext* _context = nullptr;
            ImGuiID _field = 0;
            int _frame = -1;
        };
    }

    /**
     * Tells the framework's VR keyboard that the last item, an `ImGui::InputText` just called, has it open below its
     * canvas, clear of it, where it opens over the canvas's bottom edge by default: for a field at the canvas's foot
     * whose canvas shows what is typed. Called after the field in every frame it is drawn. A place the player moved the
     * keyboard to still wins. Nothing on flat, which has no keyboard of its own.
     */
    void setItemKeyboardBelow()
    {
        if (ImGui::IsItemActive()) {
            KeyboardBelowFields::get().set(ImGui::GetItemID());
        }
    }

    namespace internal
    {
        /**
         * Whether a field has the keyboard below its canvas, as told in the ImGui frame last built: not for a field
         * not told so in that frame. Read between frames, before the next one begins.
         */
        bool keyboardBelowOf(const std::uint32_t field)
        {
            return KeyboardBelowFields::get().has(field);
        }
    }
}
