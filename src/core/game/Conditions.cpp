#include "Conditions.h"

#include <bit>

#include "Forms.h"
#include "GameText.h"

namespace
{
    using f4cf::game::ConditionCheck;
    using f4cf::game::ConditionLine;
    using f4cf::game::ConditionNeed;
    using f4cf::game::ConditionResult;
    using f4cf::game::ConditionSubject;
    using f4cf::game::ConditionValue;
    using Kind = ConditionValue::Kind;
    using Param = RE::SCRIPT_PARAM_TYPE;

    // the opcode of the first script function, which a condition numbers its function from
    constexpr std::int32_t SCRIPT_OPCODES = 0x1000;
    // the lines read of one list, which a damaged one would have no end of
    constexpr std::size_t MOST_LINES = 1024;
    // no pointer to the game's heap is under it: what is less in a form's or a text's place is an ID
    constexpr std::uintptr_t LEAST_POINTER = 1ull << 32;
    // an ID under it is an alias's or a package's data's, one from it on a form's
    constexpr std::uintptr_t LEAST_FORM_ID = 0x800;

    // the number of no function, for IsTrueForAllButFunction to leave none out
    constexpr auto NO_FUNCTION = static_cast<RE::SCRIPT_OUTPUT>(0xFFFF);

    static_assert(static_cast<int>(ConditionSubject::MyKiller) == static_cast<int>(RE::CONDITIONITEMOBJECT::kMyKiller));

    std::string textOf(const char* text)
    {
        return text ? f4cf::game::gameTextToUtf8(text) : std::string{};
    }

    /**
     * A form by its name, a reference's as the player sees it, else its editor ID where the game keeps one.
     */
    ConditionValue formValue(const RE::TESForm& form)
    {
        auto name = f4cf::game::getFormName(form);
        if (const auto reference = form.As<RE::TESObjectREFR>()) {
            name = textOf(const_cast<RE::TESObjectREFR*>(reference)->GetDisplayFullName());
        }
        if (name.empty()) {
            name = textOf(form.GetFormEditorID());
        }
        return { .kind = Kind::Form, .text = std::move(name), .formId = form.GetFormID() };
    }

    /**
     * A form where a condition keeps one: a pointer to it, or its form ID where the game has not looked it up, as for a
     * form that is not in the load order.
     */
    ConditionValue keptForm(const std::uintptr_t raw)
    {
        const auto form = raw >= LEAST_POINTER ? reinterpret_cast<const RE::TESForm*>(raw) : RE::TESForm::GetFormByID(static_cast<std::uint32_t>(raw));
        return form ? formValue(*form) : ConditionValue{ .kind = Kind::Form, .formId = static_cast<std::uint32_t>(raw) };
    }

    /**
     * How a parameter of a type is kept in a condition: a number, a float, a text, else a form.
     */
    Kind kindOf(const Param type)
    {
        switch (type) {
        case Param::kFloat:
            return Kind::Decimal;
        case Param::kChar:
        case Param::kVMScriptVar:
        case Param::kVMRefOrAliasScript:
            return Kind::Text;
        case Param::kInt:
        case Param::kAxis:
        case Param::kAnimGroup:
        case Param::kSex:
        case Param::kScriptVar:
        case Param::kStage:
        case Param::kCrimeType:
        case Param::kFormType:
        case Param::kMiscStat:
        case Param::kVATSValue:
        case Param::kVATSValueData:
        case Param::kEventFunction:
        case Param::kEventFunctionMember:
        case Param::kAlignment:
        case Param::kCritStage:
        case Param::kAlias:
        case Param::kRelationshipRank:
        case Param::kCastingSource:
        case Param::kWardState:
        case Param::kPackageDataCanBeNull:
        case Param::kPackageDataNumeric:
        case Param::kPackageDataReference:
        case Param::kPackageDataLocation:
        case Param::kMovementIdleFromState:
        case Param::kMovementIdleToState:
        case Param::kSceneAction:
        case Param::kFurnEntryType:
            return Kind::Whole;
        default:
            return Kind::Form;
        }
    }

    /**
     * A parameter as the condition keeps it, by its function's type of it.
     */
    ConditionValue parameterValue(void* const& parameter, const Param type)
    {
        const auto raw = std::bit_cast<std::uintptr_t>(parameter);
        const auto whole = static_cast<std::uint32_t>(raw);
        switch (kindOf(type)) {
        case Kind::Decimal:
            return { .kind = Kind::Decimal, .decimal = std::bit_cast<float>(whole) };
        case Kind::Text:
            // kept as a pointer to the game's string, as GetVMScriptVariable's script and variable are
            if (raw >= LEAST_POINTER) {
                return { .kind = Kind::Text, .text = textOf(static_cast<const RE::BSFixedString*>(parameter)->c_str()) };
            }
            return { .kind = Kind::Whole, .whole = std::bit_cast<std::int32_t>(whole) };
        case Kind::Form:
            if (raw >= LEAST_FORM_ID) {
                return keptForm(raw);
            }
            [[fallthrough]];
        default:
            return { .kind = Kind::Whole, .whole = std::bit_cast<std::int32_t>(whole) };
        }
    }

    /**
     * The game's script function a condition asks, by its number, null for one past the table.
     */
    const RE::SCRIPT_FUNCTION* functionOf(const std::uint16_t number)
    {
        const auto functions = RE::SCRIPT_FUNCTION::GetScriptFunctions();
        return number < functions.size() && functions[number].output.underlying() == SCRIPT_OPCODES + number ? &functions[number] : nullptr;
    }

    ConditionLine readLine(const RE::CONDITION_ITEM_DATA& data)
    {
        ConditionLine line{ .comparison = f4cf::game::conditionComparison(static_cast<std::size_t>(data.condition)),
            .subject = static_cast<ConditionSubject>(data.object.underlying()),
            .swapped = data.swapsSubjectAndTarget != 0,
            .orNext = data.compareOr != 0 };
        const auto number = data.functionData.function.underlying();
        const auto function = functionOf(number);
        line.function = function ? textOf(function->functionName) : std::to_string(number);
        const auto count = function && function->parameters ? (std::min)(function->paramCount, static_cast<std::uint16_t>(std::size(data.functionData.param))) : 0;
        for (std::uint16_t place = 0; place < count; ++place) {
            const auto type = function->parameters[place].paramType.get();
            const auto& parameter = data.functionData.param[place];
            if (type == Param::kEventFunction) {
                line.parameters = f4cf::game::eventDataParameters(static_cast<std::uint32_t>(std::bit_cast<std::uintptr_t>(parameter)));
            } else if (type == Param::kEventFunctionMember && place == 1) {
                // the event's function and member are kept in the first parameter, and what it asks for in the second
                if (parameter) {
                    line.parameters.push_back(parameterValue(parameter, Param::kEventFunctionData));
                }
            } else if (parameter || kindOf(type) != Kind::Form) {
                line.parameters.push_back(parameterValue(parameter, type));
            }
        }
        if (data.valueIsGlobal) {
            line.value = data.global ? keptForm(std::bit_cast<std::uintptr_t>(data.global)) : ConditionValue{ .kind = Kind::Decimal };
        } else {
            line.value = { .kind = Kind::Decimal, .decimal = data.value };
        }
        if (line.subject == ConditionSubject::Reference) {
            if (const auto reference = data.runOnRef.get()) {
                line.reference = formValue(*reference);
            }
        }
        return line;
    }

    /**
     * What a condition needs that the params lack: the game answers false for it then, whatever the condition is.
     */
    ConditionNeed needOf(const RE::CONDITION_ITEM_DATA& data, const RE::ConditionCheckParams& params)
    {
        using Object = RE::CONDITIONITEMOBJECT;
        const auto function = functionOf(data.functionData.function.underlying());
        if (!function || !function->conditionFunction) {
            return ConditionNeed::Function;
        }
        // these read the item or spell of the entry point that fires (ConditionCheckParams::AddExtraForm), false without
        if (function->functionName && std::string_view(function->functionName).starts_with("EP")) {
            return ConditionNeed::EntryPoint;
        }
        const auto object = data.object.get();
        if (!params.scopeQuest && (object == Object::kQuestAlias || data.aliasParams)) {
            return ConditionNeed::QuestAlias;
        }
        if (!params.runningPackageData && (object == Object::kPackData || data.packDataParams)) {
            return ConditionNeed::PackageData;
        }
        const bool asksEvent = function->parameters && function->paramCount > 0 && function->parameters[0].paramType.get() == Param::kEventFunction;
        if (!params.scopeEvent && (object == Object::kEventData || asksEvent)) {
            return ConditionNeed::EventData;
        }
        return ConditionNeed::None;
    }

    /**
     * One condition evaluated by the game, as a list of its own: TESCondition sets the quest, event and package data some
     * functions read (TESCondition::ScriptScopeData), which its item's IsTrue leaves to it.
     */
    ConditionCheck checkLine(const RE::TESConditionItem& item, const RE::ConditionCheckParams& params)
    {
        if (const auto need = needOf(item.data, params); need != ConditionNeed::None) {
            return { .result = ConditionResult::NotEvaluated, .needs = need };
        }
        auto alone = item;
        alone.next = nullptr;
        alone.data.compareOr = 0;
        const RE::TESCondition list{ .head = &alone };
        auto own = params;
        return { .result = list.IsTrueForAllButFunction(own, NO_FUNCTION) ? ConditionResult::True : ConditionResult::False };
    }
}

namespace f4cf::game
{
    /**
     * A form's conditions, line by line in their order, each function by the game's name of it; none for a form with no
     * condition. The parameters are read by the type the game's function table has for each. Game thread only.
     */
    std::vector<ConditionLine> readConditions(const RE::TESCondition& condition)
    {
        std::vector<ConditionLine> lines;
        for (auto item = condition.head; item && lines.size() < MOST_LINES; item = item->next) {
            lines.push_back(readLine(item->data));
        }
        return lines;
    }

    /**
     * A form's conditions evaluated now in a scope, line by line, by the game's own functions. A line that needs an alias, a
     * package's data or an event the scope has none of is not evaluated, with what it needs. One asked of a reference that
     * is not there (a target, a combat target) is false, as it is for the game. It changes nothing. Game thread only.
     */
    CheckedConditions checkConditions(const RE::TESCondition& condition, const ConditionScope& scope)
    {
        RE::ConditionCheckParams params;
        params.actionRef = scope.subject;
        params.targetRef = scope.target;
        params.InitFromForm(scope.owner);
        if (scope.event) {
            params.scopeEvent = scope.event;
        }
        CheckedConditions checked{ .lines = readConditions(condition) };
        auto item = condition.head;
        for (std::size_t place = 0; place < checked.lines.size() && item; ++place, item = item->next) {
            checked.checks.push_back(checkLine(*item, params));
        }
        checked.result = conditionsResult(checked.lines, checked.checks);
        return checked;
    }

    /**
     * A form's conditions line by line, none evaluated, for want of the same thing: a list asked of what is not at hand.
     */
    CheckedConditions uncheckedConditions(const RE::TESCondition& condition, const ConditionNeed needs)
    {
        CheckedConditions unchecked{ .lines = readConditions(condition), .result = ConditionResult::NotEvaluated };
        unchecked.checks.assign(unchecked.lines.size(), ConditionCheck{ .needs = needs });
        return unchecked;
    }

    /**
     * The scope of an actor's AI package's conditions, as TESPackage::QualifyAsCurrentPackage asks them: the actor, the
     * package's target and the package; its own quest and data come from it. No owner where the actor runs none.
     */
    ConditionScope getPackageScope(RE::Actor& actor)
    {
        const auto process = actor.currentProcess;
        const auto package = process ? process->currentPackage.package : nullptr;
        return { .subject = &actor, .target = package ? process->currentPackage.target.get().get() : nullptr, .owner = package };
    }

    /**
     * The scope of an active effect's conditions, its effect item's and its magic effect's, as the game asks both: the
     * reference it is on, with its caster as the target.
     */
    ConditionScope getEffectScope(const RE::ActiveEffect& effect)
    {
        return { .subject = effect.target ? effect.target->GetTargetStatsObject() : nullptr, .target = effect.caster.get().get() };
    }
}
