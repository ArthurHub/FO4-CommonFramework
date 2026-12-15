#include "TextInputs.h"

#include <format>

#include <imgui_stdlib.h>

#include "Frames.h"
#include "Text.h"

namespace
{
    using namespace f4cf::imgui::controls;

    // the name of the ImGui field of a text input, under the text input's id
    constexpr const char* FIELD_ID = "##textField";

    /**
     * What ImGui's field hands the callback of a text input: what it takes, and its caller's keys.
     */
    struct FieldData
    {
        const TextOptions* options = nullptr;
        const TextKeys* keys = nullptr;
    };

    /**
     * What ImGui's field asks of a text input as it is typed. One that takes a number keeps only the characters of
     * one: the digits, a point where it takes decimals and a minus where it takes a negative; it returns 1 for one it
     * drops. Tab, Up and Down go to the caller's `keys`, whose text replaces the field's, the caret at its end. A text
     * with a most of characters is cut after its last character that fits, as it is edited, so neither a key nor a
     * paste takes it past its most.
     */
    int fieldCallback(ImGuiInputTextCallbackData* data)
    {
        const auto& field = *static_cast<const FieldData*>(data->UserData);
        const auto* options = field.options;
        if (data->EventFlag == ImGuiInputTextFlags_CallbackCompletion || data->EventFlag == ImGuiInputTextFlags_CallbackHistory) {
            const bool ctrl = ImGui::GetIO().KeyCtrl;
            const bool up = data->EventKey == ImGuiKey_UpArrow;
            const auto key = data->EventFlag == ImGuiInputTextFlags_CallbackCompletion ? TextKey::Tab
                             : up                                                      ? (ctrl ? TextKey::CtrlUp : TextKey::Up)
                                                                                       : (ctrl ? TextKey::CtrlDown : TextKey::Down);
            if (const auto text = (*field.keys)(key, std::string_view(data->Buf, static_cast<std::size_t>(data->BufTextLen)))) {
                data->DeleteChars(0, data->BufTextLen);
                data->InsertChars(0, text->data(), text->data() + text->size());
                data->CursorPos = data->SelectionStart = data->SelectionEnd = data->BufTextLen;
            }
            return 0;
        }
        if (data->EventFlag == ImGuiInputTextFlags_CallbackCharFilter) {
            const auto c = data->EventChar;
            const auto& number = *options->number;
            const bool kept = (c >= '0' && c <= '9') || (c == '-' && number.takesNegative()) || (c == '.' && number.decimals);
            return kept ? 0 : 1;
        }
        int length = 0;
        for (int place = 0; place < data->BufTextLen; ++place) {
            // a byte that starts a character of UTF-8
            if ((static_cast<unsigned char>(data->Buf[place]) & 0xC0) != 0x80 && ++length > options->maxLength) {
                data->DeleteChars(place, data->BufTextLen - place);
                break;
            }
        }
        return 0;
    }

    /**
     * The count of a text's characters of its most, as `12 / 32`.
     */
    std::string countText(const int length, const int most)
    {
        return std::format("{} / {}", length, most);
    }
}

namespace f4cf::imgui::controls
{
    /**
     * The room between the box of a text input and its text: the theme's space4.
     */
    float textInputPadding()
    {
        return get().theme().space4;
    }

    /**
     * Edits a text input in a box: a press starts the edit, and ImGui's field takes it from the next frame, with the
     * caret at the end of the text or all of it selected, which the framework shows its keyboard for. Called in every frame while it is
     * edited, also while its box is scrolled out of sight, else the edit ends as the frame does, with nothing written.
     * A framed one draws a control's frame with an accent outline under the field, and the count of a most of
     * characters at the right of its box.
     * The edit ends as ImGui leaves the field: on the keyboard's Done, Enter, or a press beside it, with its text then
     * written where it is another than it started with. A physical keyboard's Escape and Back write nothing; a live
     * one has written each change as it was typed, and keeps it on Escape, which gives ImGui's field back its start.
     * The pulse is for the press that starts it.
     */
    TextEdit textEdit(const ImGuiID id, const ImRect& box, const bool pressed, const std::string_view text, const TextOptions& options, const TextLook& look, const TextKeys& keys)
    {
        TextEdit edit;
        auto& state = get().text();
        ImGui::PushOverrideID(id);
        const ImGuiID field = ImGui::GetID(FIELD_ID);
        ImGui::PopID();
        if (state.edited != id || state.end) {
            if (pressed) {
                state = { .edited = id, .field = field, .startText = std::string(text), .text = std::string(text), .seen = true };
                ImGui::ActivateItemByID(field);
                edit.pulse = true;
            }
            return edit;
        }
        state.seen = true;

        const auto& theme = get().theme();
        const auto& colors = get().colors();
        if (look.framed) {
            drawFrame(box);
            drawOutline(box.Min, box.Max, colors.accent);
        }

        // the count of a text with a most of characters is at the right of the box, where the field ends: the field has
        // the room of the widest count
        float countWidth = 0.0f;
        if (look.framed && options.maxLength > 0) {
            ImGui::PushFont(nullptr, theme.detailFontSize);
            countWidth = textWidth(countText(options.maxLength, options.maxLength)) + look.padding;
            ImGui::PopFont();
        }

        // the field is an item at the box, and the cursor is put back after it, so what follows is placed as before
        const auto cursor = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(box.Min);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_Text, colors.accent);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(look.padding, (box.GetHeight() - ImGui::GetFontSize()) * 0.5f));
        ImGui::SetNextItemWidth(box.GetWidth() - countWidth);
        ImGuiInputTextFlags flags = ImGuiInputTextFlags_None;
        if (options.number) {
            flags |= ImGuiInputTextFlags_CallbackCharFilter;
        }
        if (options.maxLength > 0) {
            flags |= ImGuiInputTextFlags_CallbackEdit;
        }
        if (keys) {
            flags |= ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory;
        }
        FieldData fieldData{ .options = &options, .keys = &keys };
        ImGui::PushOverrideID(id);
        const bool changed = ImGui::InputText(FIELD_ID, &state.text, flags, flags != ImGuiInputTextFlags_None ? fieldCallback : nullptr, &fieldData);
        if (options.number) {
            setItemNumberField(*options.number);
        }
        if (options.keyboardBelow) {
            setItemKeyboardBelow();
        }
        ImGui::PopID();
        const bool activated = ImGui::IsItemActivated();
        const bool active = ImGui::IsItemActive();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
        if (look.framed && options.maxLength > 0) {
            ImGui::PushFont(nullptr, theme.detailFontSize);
            drawTextIn(box, countText(utf8Length(state.text), options.maxLength), colors.muted, 1.0f, look.padding);
            ImGui::PopFont();
        }
        // not with SetCursorScreenPos: ImGui takes a cursor that is set and followed by no item, as after the last row of
        // a page, for one that grows the page past its items, which is an error
        ImGui::GetCurrentWindow()->DC.CursorPos = cursor;

        if (activated) {
            if (auto* fieldState = ImGui::GetInputTextState(field)) {
                fieldState->SetSelection(options.selectAll ? 0 : fieldState->TextLen, fieldState->TextLen);
            }
        }
        if (active) {
            state.active = true;
            if (options.live && changed) {
                edit.write = state.text;
            }
            return edit;
        }

        // left, or never taken by ImGui: then nothing was typed
        const bool wasActive = state.active;
        const bool escaped = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
        auto ended = std::move(state.text);
        const auto startText = std::move(state.startText);
        state = {};
        if (!wasActive || escaped) {
            return edit;
        }
        if (options.live ? changed : ended != startText) {
            edit.write = std::move(ended);
        }
        return edit;
    }

    /**
     * A press in a box of the current window or a child of it while a text input is edited, taken from the field so its
     * edit goes on and the VR keyboard stays open: ImGui's field leaves on any click outside it, so the click is hidden
     * from it, which works only before the field is drawn in the frame. The press is taken as the trigger is pulled. The
     * box is no ImGui item: an item there, a child's scrollbar too, would take the active id from the field, so a box
     * over a child window is taken before the child begins. Returns false while no text input is edited.
     */
    bool pressBesideTextEdit(const ImRect& box)
    {
        const auto& state = get().text();
        auto& io = ImGui::GetIO();
        if (state.edited == 0 || state.end || !io.MouseClicked[ImGuiMouseButton_Left]) {
            return false;
        }
        // the field is the active item, which blocks the window's hover without the flag
        constexpr ImGuiHoveredFlags HOVER = ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem;
        if (!ImGui::IsWindowHovered(HOVER) || !ImGui::IsMouseHoveringRect(box.Min, box.Max)) {
            return false;
        }
        io.MouseClicked[ImGuiMouseButton_Left] = false;
        io.MouseClickedCount[ImGuiMouseButton_Left] = 0;
        return true;
    }

    /**
     * Replaces the text of the text input that is edited, with the caret at its end, as if it had been typed, as an
     * offer taken from a list; its edit goes on. Nothing where another text input, or none, is edited.
     */
    void replaceEditedText(const ImGuiID id, const std::string_view text)
    {
        auto& state = get().text();
        if (state.edited != id || state.end) {
            return;
        }
        state.text = text;
        if (auto* field = ImGui::GetInputTextState(state.field)) {
            field->ReloadUserBufAndMoveToEnd();
        }
    }

    /**
     * A text input that is not edited, in its box: a control's frame in its tone, and its text at the left in the
     * tone's color, which ends in an ellipsis where it is longer than the box.
     */
    void drawTextInput(const ImRect& box, const std::string_view text, const Tone tone)
    {
        drawFrame(box, tone);
        drawTextIn(box, text, get().tone(tone).color, 0.0f, textInputPadding());
    }
}
