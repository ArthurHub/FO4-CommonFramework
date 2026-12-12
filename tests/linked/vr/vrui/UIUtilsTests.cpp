#include <catch2/catch_test_macros.hpp>

#include <limits>

#include "core/common/MatrixUtils.h"
#include "vr/vrui/UIUtils.h"

using namespace f4cf;
using vrui::isUsableTransform;

namespace
{
    /**
     * A transform a UI can be placed at: a place, a turn and a scale of 1.
     */
    RE::NiTransform usableTransform()
    {
        return common::MatrixUtils::getTransform(10.0f, -20.0f, 30.0f, 0.0f, 0.0f, 45.0f);
    }
}

TEST_CASE("UIUtils: a finite transform with a scale is usable")
{
    RE::NiTransform transform = usableTransform();
    CHECK(isUsableTransform(transform));

    transform.scale = 0.5f;
    CHECK(isUsableTransform(transform));
}

TEST_CASE("UIUtils: a transform scaled to 0, or below it, is not usable")
{
    RE::NiTransform transform = usableTransform();
    transform.scale = 0.0f;
    CHECK_FALSE(isUsableTransform(transform));

    transform.scale = 0.00001f;
    CHECK_FALSE(isUsableTransform(transform));

    transform.scale = -1.0f;
    CHECK_FALSE(isUsableTransform(transform));
}

TEST_CASE("UIUtils: a transform with a value that is not finite is not usable")
{
    constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();
    constexpr float INFINITY_VALUE = std::numeric_limits<float>::infinity();

    RE::NiTransform transform = usableTransform();
    transform.translate.y = NOT_A_NUMBER;
    CHECK_FALSE(isUsableTransform(transform));

    transform = usableTransform();
    transform.rotate.entry[2][1] = INFINITY_VALUE;
    CHECK_FALSE(isUsableTransform(transform));

    transform = usableTransform();
    transform.scale = INFINITY_VALUE;
    CHECK_FALSE(isUsableTransform(transform));
}

TEST_CASE("UIUtils: the padding column of a transform's rotation is not read")
{
    RE::NiTransform transform = usableTransform();
    transform.rotate.entry[0][3] = std::numeric_limits<float>::quiet_NaN();
    CHECK(isUsableTransform(transform));
}
