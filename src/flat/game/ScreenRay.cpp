#include "ScreenRay.h"

#include <cmath>

#include "flat/render/ScreenSize.h"

namespace f4cf::game
{
    /**
     * Flat: the line of sight through a pixel of the screen, from the camera the world is drawn with. None before there is
     * a camera and a window. Game thread only.
     */
    std::optional<Ray> getScreenRay(const ScreenPixel& pixel)
    {
        const auto camera = RE::Main::WorldRootCamera();
        const auto screen = render::screenSize();
        if (!camera || screen.width <= 0 || screen.height <= 0) {
            return std::nullopt;
        }
        // the frustum's sides are those of the view plane one unit ahead, which ViewPointToRay takes its point on
        const auto& frustum = camera->GetViewFrustum();
        const float x = std::lerp(frustum.left, frustum.right, pixel.x / static_cast<float>(screen.width));
        const float y = std::lerp(frustum.top, frustum.bottom, pixel.y / static_cast<float>(screen.height));
        Ray ray;
        camera->ViewPointToRay(x, y, ray.origin, ray.direction);
        return ray;
    }

    /**
     * Flat: where a point of the world is on the screen, beside it too; none for one behind the camera. Game thread only.
     */
    std::optional<ScreenPixel> getScreenPixel(const RE::NiPoint3& position)
    {
        const auto camera = RE::Main::WorldRootCamera();
        const auto screen = render::screenSize();
        float x = 0.0f;
        float y = 0.0f;
        float depth = 0.0f;
        if (!camera || !camera->WorldPtToScreenPt3(position, x, y, depth)) {
            return std::nullopt;
        }
        return ScreenPixel{ .x = x * static_cast<float>(screen.width), .y = (1.0f - y) * static_cast<float>(screen.height) };
    }
}
