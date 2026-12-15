#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "core/imgui/ImGuiFonts.h"
#include "core/imgui/KeyboardPlace.h"
#include "core/imgui/NumberField.h"
#include "core/imgui/controls/Text.h"
#include "core/imgui/controls/TextInputs.h"

using namespace f4cf;
using namespace f4cf::imgui::controls;

namespace
{
    constexpr float FONT_SIZE = 21.0f;

    const ImRect BOX(ImVec2(100.0f, 100.0f), ImVec2(492.0f, 148.0f));

    /**
     * An ImGui context with the canvas font and no renderer, whose frames draw one text input in a window over the
     * display, with the controls' frame around them, and what the text input gave in each frame.
     */
    struct TestContext
    {
        explicit TestContext(TextOptions options = {}, TextKeys keys = {})
            : options(options),
              keys(std::move(keys))
        {
            ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.ConfigInputTrickleEventQueue = false;
            io.DisplaySize = ImVec2(800.0f, 600.0f);
            io.DeltaTime = 1.0f / 90.0f;
            io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
            imgui::internal::loadCanvasFont(FONT_SIZE);
            get().applyImGuiStyle();
            get().text() = {};
        }

        ~TestContext()
        {
            get().text() = {};
            ImGui::DestroyContext();
        }

        /**
         * A frame that draws the text input, pressed or not, and keeps what it writes as the text, or one that does not;
         * before it, the box beside it whose press keeps its edit, where the test has one, which puts in its text.
         */
        void frame(const bool pressed = false, const bool drawn = true)
        {
            ImGui::NewFrame();
            get().beginFrame(ImGui::GetIO().DeltaTime);
            ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
            ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
            ImGui::Begin("Test", nullptr, ImGuiWindowFlags_NoDecoration);
            id = ImGui::GetID("input");
            if (beside && pressBesideTextEdit(*beside)) {
                ++besidePresses;
                if (replaceWith) {
                    replaceEditedText(id, *replaceWith);
                }
            }
            if (drawn) {
                const auto edit = textEdit(id, BOX, pressed, text, options, {}, keys);
                pulse = edit.pulse;
                if (edit.write) {
                    text = *edit.write;
                    writes.push_back(*edit.write);
                }
            }
            ImGui::End();
            get().endFrame();
            ImGui::EndFrame();
        }

        /**
         * A press that starts the edit, and the frame ImGui's field takes it in.
         */
        void start()
        {
            frame(true);
            frame();
        }

        void type(const char* characters)
        {
            ImGui::GetIO().AddInputCharactersUTF8(characters);
            frame();
        }

        void pressKey(const ImGuiKey key)
        {
            for (const bool down : { true, false }) {
                ImGui::GetIO().AddKeyEvent(key, down);
                frame();
            }
        }

        /**
         * A click at a point of the display: a frame with the button down, and one with it up.
         */
        void click(const ImVec2 at)
        {
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(at.x, at.y);
            for (const bool down : { true, false }) {
                io.AddMouseButtonEvent(ImGuiMouseButton_Left, down);
                frame();
            }
        }

        TextOptions options;
        TextKeys keys;
        ImGuiID id = 0;
        std::string text = "old";
        std::vector<std::string> writes;
        bool pulse = false;
        std::optional<ImRect> beside;
        std::optional<std::string> replaceWith;
        int besidePresses = 0;
    };

    // a box under the text input's, as a list of offers beside a field
    const ImRect BESIDE(ImVec2(100.0f, 300.0f), ImVec2(492.0f, 348.0f));
}

TEST_CASE("Controls text inputs: a press starts the edit with its pulse, and the text is written as Enter leaves the field")
{
    TestContext context;
    context.frame(true);
    CHECK(context.pulse);
    CHECK(get().isTextEdited(context.id));
    context.frame();
    CHECK(ImGui::GetActiveID() != 0);
    context.type(" and new");
    CHECK(context.writes.empty());
    context.pressKey(ImGuiKey_Enter);
    CHECK(context.writes == std::vector<std::string>{ "old and new" });
    CHECK_FALSE(get().isTextEdited(context.id));
}

TEST_CASE("Controls text inputs: a field left with the text it started with, or by Escape, writes nothing")
{
    TestContext context;
    context.start();
    context.pressKey(ImGuiKey_Enter);
    context.start();
    context.type("typed");
    context.pressKey(ImGuiKey_Escape);
    CHECK(context.writes.empty());
    CHECK(context.text == "old");
    CHECK_FALSE(get().isTextEdited(context.id));
}

TEST_CASE("Controls text inputs: a live one writes each change as it is typed, and keeps it through Escape")
{
    TestContext context({ .live = true });
    context.start();
    context.type("e");
    context.type("r");
    CHECK(context.writes == std::vector<std::string>{ "olde", "older" });
    context.pressKey(ImGuiKey_Escape);
    CHECK(context.writes.size() == 2);
    CHECK(context.text == "older");
    CHECK_FALSE(get().isTextEdited(context.id));
}

TEST_CASE("Controls text inputs: one that takes a number keeps only its characters, a minus where its range has a negative")
{
    const auto typed = [](const imgui::NumberField number) {
        TestContext context({ .number = number });
        context.text.clear();
        context.start();
        context.type("-1a2.5");
        context.pressKey(ImGuiKey_Enter);
        return context.text;
    };
    CHECK(typed({ .decimals = false }) == "-125");
    CHECK(typed({}) == "-12.5");
    CHECK(typed({ .min = -10.0, .max = 10.0 }) == "-12.5");
    CHECK(typed({ .min = 0.0, .max = 10.0 }) == "12.5");
}

TEST_CASE("Controls text inputs: one that takes a number tells the keyboard while it is edited, and a text tells nothing")
{
    TestContext context({ .number = imgui::NumberField{ .decimals = false, .min = 0.0, .max = 100.0 } });
    context.start();
    const auto told = imgui::internal::numberFieldOf(ImGui::GetActiveID());
    REQUIRE(told.has_value());
    CHECK_FALSE(told->decimals);
    CHECK_FALSE(told->takesNegative());
    context.type("5");
    context.pressKey(ImGuiKey_Enter);
    CHECK_FALSE(get().isTextEdited(context.id));
    CHECK_FALSE(imgui::internal::numberFieldOf(ImGui::GetActiveID()).has_value());

    // the same field edited as a text, in a later frame
    context.options = {};
    context.start();
    CHECK(ImGui::GetActiveID() != 0);
    CHECK_FALSE(imgui::internal::numberFieldOf(ImGui::GetActiveID()).has_value());
}

TEST_CASE("Controls text inputs: one with the keyboard below its canvas tells the keyboard while it is edited, and only then")
{
    TestContext context({ .keyboardBelow = true });
    context.start();
    CHECK(imgui::internal::keyboardBelowOf(ImGui::GetActiveID()));
    context.type("a");
    context.pressKey(ImGuiKey_Enter);
    CHECK_FALSE(get().isTextEdited(context.id));
    CHECK_FALSE(imgui::internal::keyboardBelowOf(ImGui::GetActiveID()));

    // the same field edited without it, in a later frame
    context.options = {};
    context.start();
    CHECK(ImGui::GetActiveID() != 0);
    CHECK_FALSE(imgui::internal::keyboardBelowOf(ImGui::GetActiveID()));
}

TEST_CASE("Controls text inputs: a most of characters cuts what is typed past it, counted in characters of UTF-8")
{
    TestContext context({ .maxLength = 5 });
    context.start();
    // three characters of two bytes each, escaped as the source is read in the system's code page
    context.type("\xC3\xA9\xC3\xA8\xC3\xA0");
    context.pressKey(ImGuiKey_Enter);
    CHECK(context.text == "old\xC3\xA9\xC3\xA8");
    CHECK(utf8Length(context.text) == 5);
}

TEST_CASE("Controls text inputs: Back ends the edit with nothing written, as the next frame begins")
{
    TestContext context;
    context.start();
    context.type("typed");
    CHECK(get().back());
    CHECK_FALSE(get().isTextEdited(context.id));
    CHECK_FALSE(get().back());
    context.frame();
    CHECK(ImGui::GetActiveID() == 0);
    CHECK(context.writes.empty());
    CHECK(context.text == "old");
}

TEST_CASE("Controls text inputs: a reset keeps the edit, and a frame that does not draw the field ends it")
{
    TestContext context;
    context.start();
    get().reset();
    context.frame();
    CHECK(get().isTextEdited(context.id));
    context.type("typed");
    context.frame(false, false);
    CHECK_FALSE(get().isTextEdited(context.id));
    context.frame();
    CHECK(context.writes.empty());
}

TEST_CASE("Controls text inputs: a press in a box beside the field keeps its edit, and a press elsewhere ends it")
{
    TestContext context({ .live = true });
    context.beside = BESIDE;
    context.click(BESIDE.GetCenter());
    CHECK(context.besidePresses == 0);

    context.start();
    context.type("er");
    context.click(BESIDE.GetCenter());
    CHECK(context.besidePresses == 1);
    CHECK(get().isTextEdited(context.id));
    CHECK(ImGui::GetActiveID() != 0);
    context.type("s");
    CHECK(context.text == "olders");

    context.click(ImVec2(600.0f, 500.0f));
    CHECK(context.besidePresses == 1);
    CHECK_FALSE(get().isTextEdited(context.id));
}

TEST_CASE("Controls text inputs: the edited text replaced, with the caret at its end, as if typed")
{
    TestContext context({ .live = true });
    context.beside = BESIDE;
    context.replaceWith = "ToggleGodMode ";
    context.start();
    context.type("tg");
    context.click(BESIDE.GetCenter());
    CHECK(get().isTextEdited(context.id));
    context.type("1");
    CHECK(context.text == "ToggleGodMode 1");
    context.pressKey(ImGuiKey_Enter);
    CHECK(context.text == "ToggleGodMode 1");
    CHECK_FALSE(get().isTextEdited(context.id));
}

TEST_CASE("Controls text inputs: Tab, Up and Down go to the caller's keys, whose text replaces the field's, and Tab leaves it edited")
{
    std::vector<TextKey> keys;
    TestContext context({ .live = true }, [&keys](const TextKey key, const std::string_view text) -> std::optional<std::string> {
        keys.push_back(key);
        if (key == TextKey::Tab) {
            return std::string(text) + "Tabbed ";
        }
        if (key == TextKey::Up) {
            return std::string("recalled");
        }
        return std::nullopt;
    });
    context.start();
    context.pressKey(ImGuiKey_Tab);
    CHECK(get().isTextEdited(context.id));
    CHECK(context.text == "oldTabbed ");
    context.type("x");
    CHECK(context.text == "oldTabbed x");

    context.pressKey(ImGuiKey_UpArrow);
    CHECK(context.text == "recalled");
    context.pressKey(ImGuiKey_DownArrow);
    CHECK(context.text == "recalled");

    auto& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl, true);
    context.pressKey(ImGuiKey_UpArrow);
    context.pressKey(ImGuiKey_DownArrow);
    io.AddKeyEvent(ImGuiMod_Ctrl, false);
    context.frame();
    CHECK(keys == std::vector<TextKey>{ TextKey::Tab, TextKey::Up, TextKey::Down, TextKey::CtrlUp, TextKey::CtrlDown });
    CHECK(get().isTextEdited(context.id));
}
