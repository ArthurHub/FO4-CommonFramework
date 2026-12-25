#include "ScriptValues.h"

namespace f4cf::game
{
    /**
     * The property a script's variable holds: "Count" for "::Count_var", as the Papyrus compiler names the variable
     * behind an auto property. Empty for a variable of the script's own.
     */
    std::string_view scriptPropertyOf(std::string_view variable)
    {
        constexpr std::string_view BEFORE = "::";
        constexpr std::string_view AFTER = "_var";
        if (variable.size() <= BEFORE.size() + AFTER.size() || !variable.starts_with(BEFORE) || !variable.ends_with(AFTER)) {
            return {};
        }
        variable.remove_prefix(BEFORE.size());
        variable.remove_suffix(AFTER.size());
        return variable;
    }

    /**
     * What a script object is of, by the handle the game's policy makes: the form ID in the low 32 bits, and above them
     * 0xFFFF for the form itself, an alias's ID for an alias of the quest, or, with a bit from the 48th on, a part of the
     * form. None for the handle of no object.
     */
    std::optional<ScriptOwner> scriptOwnerOf(const std::uint64_t handle)
    {
        constexpr std::uint64_t FORM_ITSELF = 0xFFFF;
        const auto formId = static_cast<std::uint32_t>(handle);
        const auto above = handle >> 32;
        if (formId == 0) {
            return std::nullopt;
        }
        if (above == FORM_ITSELF) {
            return ScriptOwner{ .formId = formId };
        }
        if (above < FORM_ITSELF) {
            return ScriptOwner{ .formId = formId, .aliasId = static_cast<std::uint32_t>(above) };
        }
        return ScriptOwner{ .formId = formId, .part = true };
    }
}
