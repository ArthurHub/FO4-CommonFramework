#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

// What the scripts attached to a form hold, as values a mod can show or keep: Scripts.h reads them from the game.
namespace f4cf::game
{
    /**
     * What a script object is of, by its handle: a form, an alias of a quest, whose form ID it has, or something else of
     * a form, as an active effect or an item in an inventory.
     */
    struct ScriptOwner
    {
        std::uint32_t formId = 0;
        std::optional<std::uint32_t> aliasId;
        bool part = false;

        bool operator==(const ScriptOwner&) const = default;
    };

    struct ScriptMember;

    /**
     * A script variable's value. An object has its script type, its owner, and the owner's name and plugin, empty where it
     * has none: a form that is gone, or one made as the game runs. A struct has its type ("MyScript#Slot") and its members, an array its size and the first of its
     * elements, as many as the read asked for.
     */
    struct ScriptValue
    {
        enum class Kind : std::uint8_t
        {
            None,
            Object,
            Text,
            Whole,
            Decimal,
            Switch,
            Struct,
            Array,
        };

        Kind kind = Kind::None;
        // a text's text, or an object's or a struct's type
        std::string text;
        std::int32_t whole = 0;
        float decimal = 0.0f;
        bool on = false;
        ScriptOwner owner;
        std::string ownerName;
        std::string ownerPlugin;
        std::vector<ScriptMember> members;
        std::size_t size = 0;
        std::vector<ScriptValue> elements;
    };

    /**
     * A member of a struct, with its name.
     */
    struct ScriptMember
    {
        std::string name;
        ScriptValue value;
    };

    /**
     * A variable of a script: its name, whether it is a property, and its value.
     */
    struct ScriptVariable
    {
        std::string name;
        bool property = false;
        ScriptValue value;
    };

    /**
     * A script attached to a form: its name, the state it is in (empty for none), and its variables and properties, its
     * parent scripts' first, in the order the script declares them.
     */
    struct AttachedScript
    {
        std::string name;
        std::string state;
        std::vector<ScriptVariable> variables;
    };

    std::string_view scriptPropertyOf(std::string_view variable);
    std::optional<ScriptOwner> scriptOwnerOf(std::uint64_t handle);
}
