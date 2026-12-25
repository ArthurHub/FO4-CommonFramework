#include "Scripts.h"

#include "Forms.h"
#include "GameText.h"

namespace
{
    using f4cf::game::AttachedScript;
    using f4cf::game::ScriptMember;
    using f4cf::game::ScriptOwner;
    using f4cf::game::ScriptValue;
    using ObjectPtr = RE::BSTSmartPointer<RE::BSScript::Object>;

    std::string textOf(const char* text)
    {
        return text ? f4cf::game::gameTextToUtf8(text) : std::string{};
    }

    std::string ownerPlugin(const ScriptOwner& owner)
    {
        const auto plugin = f4cf::game::findPluginOf(owner.formId);
        return plugin ? textOf(plugin->filename) : std::string{};
    }

    /**
     * The name of what a script object is of: a quest's alias's, a reference's as the player sees it, else the form's own
     * or its editor ID, where the game keeps one. Empty for a form that is gone.
     */
    std::string ownerName(const ScriptOwner& owner)
    {
        const auto form = RE::TESForm::GetFormByID(owner.formId);
        if (!form) {
            return {};
        }
        if (owner.aliasId) {
            if (const auto quest = form->As<RE::TESQuest>()) {
                const RE::BSAutoReadLock lock{ quest->aliasAccessLock };
                for (const auto alias : quest->aliases) {
                    if (alias && alias->aliasID == *owner.aliasId) {
                        return textOf(alias->aliasName.c_str());
                    }
                }
            }
            return {};
        }
        if (const auto reference = form->As<RE::TESObjectREFR>()) {
            return textOf(reference->GetDisplayFullName());
        }
        auto name = f4cf::game::getFormName(*form);
        return name.empty() ? textOf(form->GetFormEditorID()) : name;
    }

    ScriptValue readValue(const RE::BSScript::Variable& variable, std::size_t mostElements, bool nested);

    /**
     * A struct's type and its members, those of a struct in a struct left out. The members are copied under the
     * struct's lock, by their index in its type's map of names.
     */
    ScriptValue readStruct(const RE::BSScript::Variable& variable, const std::size_t mostElements, const bool nested)
    {
        ScriptValue value{ .kind = ScriptValue::Kind::Struct };
        const auto object = RE::BSScript::get<RE::BSScript::Struct>(variable);
        const auto type = object ? object->type.get() : nullptr;
        if (!type) {
            return { .kind = ScriptValue::Kind::None };
        }
        value.text = textOf(type->name.c_str());
        value.size = type->variables.size();
        if (nested || !object->constructed) {
            return value;
        }
        std::vector<std::string> names(type->variables.size());
        for (const auto& [name, index] : type->varNameIndexMap) {
            if (index < names.size()) {
                names[index] = textOf(name.c_str());
            }
        }
        std::vector<RE::BSScript::Variable> members;
        {
            const RE::BSAutoLock lock{ object->structLock };
            members.assign(object->variables, object->variables + names.size());
        }
        for (std::size_t index = 0; index < members.size(); ++index) {
            value.members.push_back(ScriptMember{ .name = std::move(names[index]), .value = readValue(members[index], mostElements, true) });
        }
        return value;
    }

    /**
     * An array's size and its first elements, copied under its lock.
     */
    ScriptValue readArray(const RE::BSScript::Variable& variable, const std::size_t mostElements, const bool nested)
    {
        const auto array = RE::BSScript::get<RE::BSScript::Array>(variable);
        if (!array) {
            return { .kind = ScriptValue::Kind::None };
        }
        ScriptValue value{ .kind = ScriptValue::Kind::Array };
        std::vector<RE::BSScript::Variable> elements;
        {
            const RE::BSAutoLock lock{ array->elementsLock };
            value.size = array->elements.size();
            const auto count = (std::min)(value.size, mostElements);
            for (std::uint32_t index = 0; index < count; ++index) {
                elements.push_back(array->elements[index]);
            }
        }
        for (const auto& element : elements) {
            value.elements.push_back(readValue(element, mostElements, nested));
        }
        return value;
    }

    /**
     * A variable's value. `nested` is one within a struct, whose own struct is read by its type alone.
     */
    ScriptValue readValue(const RE::BSScript::Variable& variable, const std::size_t mostElements, const bool nested)
    {
        using RE::BSScript::get;
        using Raw = RE::BSScript::TypeInfo::RawType;
        const auto type = variable.GetType();
        if (type.IsArray()) {
            return readArray(variable, mostElements, nested);
        }
        switch (type.GetRawType()) {
        case Raw::kObject: {
            const auto object = get<RE::BSScript::Object>(variable);
            const auto objectType = object ? object->GetTypeInfo() : nullptr;
            const auto owner = objectType ? f4cf::game::scriptOwnerOf(object->GetHandle()) : std::nullopt;
            if (!owner) {
                return {};
            }
            return { .kind = ScriptValue::Kind::Object,
                .text = textOf(objectType->GetName()),
                .owner = *owner,
                .ownerName = ownerName(*owner),
                .ownerPlugin = ownerPlugin(*owner) };
        }
        case Raw::kString:
            return { .kind = ScriptValue::Kind::Text, .text = textOf(get<RE::BSFixedString>(variable).c_str()) };
        case Raw::kInt:
            return { .kind = ScriptValue::Kind::Whole, .whole = get<std::int32_t>(variable) };
        case Raw::kFloat:
            return { .kind = ScriptValue::Kind::Decimal, .decimal = get<float>(variable) };
        case Raw::kBool:
            return { .kind = ScriptValue::Kind::Switch, .on = get<bool>(variable) };
        case Raw::kVar: {
            const auto inner = get<RE::BSScript::Variable>(variable);
            return inner ? readValue(*inner, mostElements, nested) : ScriptValue{};
        }
        case Raw::kStruct:
            return readStruct(variable, mostElements, nested);
        default:
            return {};
        }
    }

    /**
     * The script objects bound to a handle, in the order the VM keeps them. The VM's own list, copied under its lock:
     * ForEachBoundObject takes a std::function of the compiler the game was built with, which VR's and 1.10.163's is not.
     */
    std::vector<ObjectPtr> attachedObjects(const RE::BSScript::Internal::VirtualMachine& vm, const std::uint64_t handle)
    {
        std::vector<ObjectPtr> objects;
        const RE::BSAutoLock lock{ vm.attachedScriptsLock };
        const auto found = vm.attachedScripts.find(handle);
        if (found == vm.attachedScripts.end()) {
            return objects;
        }
        for (const auto& script : found->second) {
            if (script) {
                objects.emplace_back(script.get());
            }
        }
        return objects;
    }
}

namespace f4cf::game
{
    /**
     * Every script attached to a form, with its variables and properties as the VM has them now, an array's first
     * `mostElements`. A script the VM has not made or finished yet is left out, as are properties with code of their own,
     * which no variable holds. A form whose scripts run on another thread is read variable by variable, each as it is
     * then. Not cheap for a script of hundreds: read it when asked, not each frame. Game thread only.
     */
    std::vector<AttachedScript> readAttachedScripts(const RE::TESForm& form, const std::size_t mostElements)
    {
        std::vector<AttachedScript> scripts;
        const auto gameVM = RE::GameVM::GetSingleton();
        const auto vm = gameVM ? static_cast<RE::BSScript::Internal::VirtualMachine*>(gameVM->GetVM().get()) : nullptr;
        if (!vm) {
            return scripts;
        }
        const auto& handles = vm->GetObjectHandlePolicy();
        const auto handle = handles.GetHandleForObject(static_cast<std::uint32_t>(form.GetFormType()), &form);
        if (handle == handles.EmptyHandle()) {
            return scripts;
        }
        for (const auto& object : attachedObjects(*vm, handle)) {
            const auto type = object->GetTypeInfo();
            if (!type || !object->IsConstructed()) {
                continue;
            }
            AttachedScript script{ .name = textOf(type->GetName()), .state = textOf(object->currentState.c_str()) };
            const auto count = type->GetTotalNumVariables();
            for (std::uint32_t index = 0; index < count; ++index) {
                RE::BSFixedString name;
                RE::BSScript::Variable value;
                if (!type->GetNameForVariable(name, index) || !vm->GetVariableValue(object, index, value)) {
                    continue;
                }
                const auto written = textOf(name.c_str());
                const auto property = scriptPropertyOf(written);
                script.variables.push_back(
                    { .name = property.empty() ? written : std::string(property), .property = !property.empty(), .value = readValue(value, mostElements, false) });
            }
            scripts.push_back(std::move(script));
        }
        return scripts;
    }
}
