#include "DataPaths.h"

#include <algorithm>
#include <cctype>

namespace
{
    std::string lowered(const std::string_view text)
    {
        std::string lower(text);
        std::ranges::transform(lower, lower.begin(), [](const unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return lower;
    }
}

namespace f4cf::game
{
    /**
     * A path as a record or a mesh names a file, from the Data folder: `folder` ("Meshes", "Textures") before it unless it
     * has it, backslashes between, and what an author's tool left before the Data folder cut. Empty for an empty path.
     */
    std::string dataPath(const std::string_view folder, const std::string_view path)
    {
        std::string file(path);
        std::ranges::replace(file, '/', '\\');
        file.erase(0, (std::min)(file.find_first_not_of('\\'), file.size()));
        constexpr std::string_view DATA = "data\\";
        const auto lower = lowered(file);
        if (const auto inside = lower.rfind("\\data\\"); inside != std::string::npos) {
            file.erase(0, inside + 1 + DATA.size());
        } else if (lower.starts_with(DATA)) {
            file.erase(0, DATA.size());
        }
        if (file.empty() || lowered(file).starts_with(lowered(folder) + "\\")) {
            return file;
        }
        return std::string(folder) + "\\" + file;
    }
}
