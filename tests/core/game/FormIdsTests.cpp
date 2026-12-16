#include <catch2/catch_test_macros.hpp>

#include "core/game/FormIds.h"

using namespace f4cf::game;

TEST_CASE("FormIds: a full plugin's form is an 8-bit index and a 24-bit local ID")
{
    CHECK(pluginIndexOf(0x0001F66B) == 0);
    CHECK(pluginIndexOf(0x07ABCDEF) == 0x07);
    CHECK(pluginIndexOf(0xFD000800) == 0xFD);
    CHECK(localFormId(0x07ABCDEF) == 0xABCDEF);
    CHECK_FALSE(isLightFormId(0x07ABCDEF));
    CHECK_FALSE(isRuntimeFormId(0xFD000800));
}

TEST_CASE("FormIds: a light plugin's form is a 12-bit index and a 12-bit local ID")
{
    CHECK(isLightFormId(0xFE000800));
    CHECK_FALSE(isRuntimeFormId(0xFEFFFFFF));
    CHECK(pluginIndexOf(0xFE000800) == 0);
    CHECK(pluginIndexOf(0xFE12A801) == 0x12A);
    CHECK(pluginIndexOf(0xFEFFFFFF) == 0xFFF);
    CHECK(localFormId(0xFE12A801) == 0x801);
}

TEST_CASE("FormIds: FF is the game's own")
{
    CHECK(isRuntimeFormId(0xFF000000));
    CHECK(isRuntimeFormId(0xFF00ABCD));
    CHECK_FALSE(isLightFormId(0xFF00ABCD));
}

TEST_CASE("FormIds: an ID put together again is the same")
{
    for (const std::uint32_t formId : { 0x00000014u, 0x07ABCDEFu, 0xFDFFFFFFu }) {
        CHECK(fullFormId(pluginIndexOf(formId), localFormId(formId)) == formId);
    }
    for (const std::uint32_t formId : { 0xFE000800u, 0xFE12A801u, 0xFEFFFFFFu }) {
        CHECK(lightFormId(pluginIndexOf(formId), localFormId(formId)) == formId);
    }
}

TEST_CASE("FormIds: a local ID given with its plugin's index on it is still the plugin's")
{
    CHECK(fullFormId(0x07, 0x02ABCDEF) == 0x07ABCDEF);
    CHECK(lightFormId(0x12A, 0x05000801) == 0xFE12A801);
}
