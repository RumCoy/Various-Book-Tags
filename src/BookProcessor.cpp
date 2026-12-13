#include "BookProcessor.h"

#include "Config.h"
#include "FormOrigin.h"
#include "TagText.h"

#include <SKSE/SKSE.h>
#include <SKSE/Translation.h>

#include <cctype>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace
{
    std::string MakeFallbackTag(std::string_view filename)
    {
        if (filename.empty()) {
            return {};
        }
        const auto extension = filename.find_last_of('.');
        const auto basename = filename.substr(0, extension);
        return basename.empty() ? std::string{} : std::string{ basename };
    }

    struct SkillTag
    {
        std::string_view text;
        bool spell{};
    };

    std::string_view SkillLabel(RE::ActorValue actorValue)
    {
        switch (actorValue) {
        case RE::ActorValue::kOneHanded: return "One Handed";
        case RE::ActorValue::kTwoHanded: return "Two Handed";
        case RE::ActorValue::kArchery: return "Archery";
        case RE::ActorValue::kBlock: return "Block";
        case RE::ActorValue::kSmithing: return "Smithing";
        case RE::ActorValue::kHeavyArmor: return "Heavy Armor";
        case RE::ActorValue::kLightArmor: return "Light Armor";
        case RE::ActorValue::kPickpocket: return "Pickpocket";
        case RE::ActorValue::kLockpicking: return "Lockpicking";
        case RE::ActorValue::kSneak: return "Sneak";
        case RE::ActorValue::kAlchemy: return "Alchemy";
        case RE::ActorValue::kSpeech: return "Speech";
        case RE::ActorValue::kAlteration: return "Alteration";
        case RE::ActorValue::kConjuration: return "Conjuration";
        case RE::ActorValue::kDestruction: return "Destruction";
        case RE::ActorValue::kIllusion: return "Illusion";
        case RE::ActorValue::kRestoration: return "Restoration";
        case RE::ActorValue::kEnchanting: return "Enchanting";
        default: return {};
        }
    }

    SkillTag ResolveSkillTag(RE::TESObjectBOOK* book,
        const VariousBookTags::Config& config, const VariousBookTags::Rule& rule)
    {
        if (!rule.skillTagsEnabled.value_or(config.SkillTagsEnabled())) {
            return {};
        }

        if (book->TeachesSpell()) {
            if (auto* spell = book->GetSpell()) {
                return { SkillLabel(spell->GetAssociatedSkill()), true };
            }
            return {};
        }

        if (book->TeachesSkill()) {
            return { SkillLabel(book->GetSkill()), false };
        }
        return {};
    }

    struct NameState
    {
        std::string baseName;
        std::string appliedName;
        std::string appliedDecoration;
        VariousTagText::Position appliedPosition{ VariousTagText::Position::kEnd };
    };

    std::unordered_map<RE::TESObjectBOOK*, NameState> nameStates;

    std::string StripOwnedDecoration(
        std::string current,
        std::string_view decoration,
        VariousTagText::Position position)
    {
        if (decoration.empty()) {
            return current;
        }
        if (position == VariousTagText::Position::kStart) {
            if (current.starts_with(decoration)) {
                current.erase(0, decoration.size());
            }
        } else if (current.ends_with(decoration)) {
            current.resize(current.size() - decoration.size());
        }
        return current;
    }

    std::string MakeDecoration(
        std::string_view text,
        std::string_view renderedTags,
        VariousTagText::Position position)
    {
        if (renderedTags.empty()) {
            return {};
        }
        std::string decoration;
        decoration.reserve(renderedTags.size() + 1);
        if (position == VariousTagText::Position::kStart) {
            decoration.append(renderedTags);
            if (!text.empty() && !std::isspace(static_cast<unsigned char>(text.front()))) {
                decoration.push_back(' ');
            }
        } else {
            if (!text.empty() && !std::isspace(static_cast<unsigned char>(text.back()))) {
                decoration.push_back(' ');
            }
            decoration.append(renderedTags);
        }
        return decoration;
    }

    std::size_t RestoreBaseNames(RE::TESDataHandler* dataHandler)
    {
        std::size_t restored = 0;
        for (auto* book : dataHandler->GetFormArray<RE::TESObjectBOOK>()) {
            if (!book) {
                continue;
            }

            const char* currentNameRaw = book->GetFullName();
            if (!currentNameRaw) {
                continue;
            }

            std::string currentName{ currentNameRaw };
            auto [entry, inserted] = nameStates.try_emplace(
                book, NameState{ currentName, currentName, {}, VariousTagText::Position::kEnd });
            auto& state = entry->second;
            if (!inserted && currentName != state.appliedName) {
                state.baseName = StripOwnedDecoration(
                    std::move(currentName), state.appliedDecoration, state.appliedPosition);
            }

            const char* currentAfterState = book->GetFullName();
            if (!currentAfterState || state.baseName != currentAfterState) {
                book->fullName = state.baseName;
                ++restored;
            }
            state.appliedName = state.baseName;
            state.appliedDecoration.clear();
        }
        return restored;
    }

    void RememberAppliedName(
        RE::TESObjectBOOK* book,
        std::string_view name,
        std::string_view decoration,
        VariousTagText::Position position)
    {
        if (const auto found = nameStates.find(book); found != nameStates.end()) {
            found->second.appliedName = name;
            found->second.appliedDecoration = decoration;
            found->second.appliedPosition = position;
        }
    }
}

namespace VariousBookTags::BookProcessor
{
    bool Apply()
    {
        auto& config = Config::GetSingleton();
        auto* dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            SKSE::log::critical("Book tagging skipped: TESDataHandler unavailable");
            return false;
        }

        const std::size_t restored = RestoreBaseNames(dataHandler);
        if (!config.Enabled()) {
            SKSE::log::debug("Books: disabled restored={}", restored);
            return true;
        }

        const auto tagWrapperStyle = config.TagWrapperStyle();
        const auto tagPosition = config.TagPosition();
        std::size_t inspected = 0;
        std::size_t changed = 0;
        std::size_t skillTagged = 0;
        std::size_t spellTagged = 0;
        std::size_t pluginTagged = 0;
        std::size_t fallbackTagged = 0;
        std::size_t redundantSuppressed = 0;

        for (auto* book : dataHandler->GetFormArray<RE::TESObjectBOOK>()) {
            if (!book) {
                continue;
            }
            ++inspected;

            const char* currentName = book->GetFullName();
            if (!currentName || currentName[0] == '\0') {
                continue;
            }

            const auto provenance = FormOrigin::Resolve(book);
            if (!provenance || provenance->origin.filename.empty()) {
                continue;
            }

            const auto& tagIdentity = provenance->origin;
            const bool official = config.IsOfficialPlugin(tagIdentity.filename);
            Rule implicitRule;
            const Rule* rule = config.FindRule(tagIdentity.filename);
            if (!rule) {
                rule = std::addressof(implicitRule);
            }

            if (!rule->Allows(tagIdentity.localFormID, tagIdentity.localFormIDIsLight)) {
                continue;
            }

            const auto skillTag = ResolveSkillTag(book, config, *rule);

            bool usingFallback = false;
            std::string generatedPluginTag;
            std::string_view pluginTag;
            if (rule->tagEnabled.value_or(config.TagEnabled()) &&
                (!official || config.OfficialContentTagsEnabled()) &&
                (!rule->requiresPluginNameFallback || config.PluginNameFallbackEnabled())) {
                pluginTag = rule->tag;
                if (!official && pluginTag.empty() && config.PluginNameFallbackEnabled()) {
                    generatedPluginTag = MakeFallbackTag(tagIdentity.filename);
                    pluginTag = generatedPluginTag;
                    usingFallback = !pluginTag.empty();
                }
            }

            if (skillTag.text.empty() && pluginTag.empty()) {
                continue;
            }

            std::string original{ currentName };
            if (original.starts_with('$')) {
                std::string translated;
                if (!SKSE::Translation::Translate(original, translated) || translated.empty()) {
                    SKSE::log::debug("Localization unresolved: {}", original);
                    continue;
                }
                original = std::move(translated);
            }

            const auto renderedSkillTag = skillTag.text.empty() ? std::string{} :
                VariousTagText::RenderAllTags(
                    skillTag.text,
                    tagWrapperStyle);

            const auto comparisonText = renderedSkillTag.empty() ? original :
                VariousTagText::PlaceRenderedTags(original, renderedSkillTag, tagPosition);

            const auto redundancyMode = config.ImmersiveMode() ?
                VariousTagText::RedundancyMode::kAnyOccurrence :
                VariousTagText::RedundancyMode::kStructured;
            const auto renderedPluginTag = pluginTag.empty() ? std::string{} :
                VariousTagText::RenderMissingTags(
                    comparisonText,
                    pluginTag,
                    tagWrapperStyle,
                    redundancyMode);

            if (!pluginTag.empty() && renderedPluginTag.empty()) {
                ++redundantSuppressed;
            }
            if (renderedSkillTag.empty() && renderedPluginTag.empty()) {
                continue;
            }

            std::string renderedTags = renderedSkillTag;
            renderedTags.append(renderedPluginTag);
            const auto decoration = MakeDecoration(original, renderedTags, tagPosition);
            std::string output;
            if (tagPosition == VariousTagText::Position::kStart) {
                output = decoration;
                output.append(original);
            } else {
                output = original;
                output.append(decoration);
            }

            book->fullName = output;
            RememberAppliedName(book, output, decoration, tagPosition);
            ++changed;
            if (!renderedSkillTag.empty()) {
                skillTag.spell ? ++spellTagged : ++skillTagged;
            }
            if (!renderedPluginTag.empty()) {
                ++pluginTagged;
                if (usingFallback) {
                    ++fallbackTagged;
                }
            }

            SKSE::log::debug(
                "tagged: plugin={} form={:X} input={} output={}",
                tagIdentity.filename, tagIdentity.localFormID, original, output);
        }

        SKSE::log::debug(
            "Books: inspected={} restored={} changed={} skill={} spell={} plugin={} fallback={} redundant={}",
            inspected, restored, changed, skillTagged, spellTagged,
            pluginTagged, fallbackTagged, redundantSuppressed);
        return true;
    }
}
