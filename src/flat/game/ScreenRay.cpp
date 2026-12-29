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
     * WorldPtToScreenPt3 takes a point behind too, as if it were as far ahead, so its side is checked here.
     */
    std::optional<ScreenPixel> getScreenPixel(const RE::NiPoint3& position)
    {
        const auto camera = RE::Main::WorldRootCamera();
        const auto screen = render::screenSize();
        if (!camera) {
            return std::nullopt;
        }
        // how far ahead of the camera the point is: the matrix's fourth row
        const auto& ahead = camera->GetWorldToCam()[3];
        if (ahead[0] * position.x + ahead[1] * position.y + ahead[2] * position.z + ahead[3] <= 0.0f) {
            return std::nullopt;
        }
        float x = 0.0f;
        float y = 0.0f;
        float depth = 0.0f;
        if (!camera->WorldPtToScreenPt3(position, x, y, depth)) {
            return std::nullopt;
        }
        return ScreenPixel{ .x = x * static_cast<float>(screen.width), .y = (1.0f - y) * static_cast<float>(screen.height) };
    }
}
