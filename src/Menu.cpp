#include "Menu.h"

#include "BookProcessor.h"
#include "Config.h"

#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <SKSEMenuFramework.h>

#include <array>
#include <cstddef>
#include <utility>

namespace VariousBookTags::Menu
{
    namespace
    {
        constexpr std::array<VariousTagText::Style, 3> kWrapperStyles{
            VariousTagText::Style::kParentheses,
            VariousTagText::Style::kBrackets,
            VariousTagText::Style::kBraces
        };
        constexpr std::array<VariousTagText::Position, 2> kTagPositions{
            VariousTagText::Position::kEnd,
            VariousTagText::Position::kStart
        };

        struct MenuSettings
        {
            bool enabled{};
            bool skillTagsEnabled{};
            bool tagEnabled{};
            bool fallback{};
            bool immersiveMode{};
            bool officialContentTagsEnabled{};
            VariousTagText::Style tagWrapperStyle{ VariousTagText::Style::kParentheses };
            VariousTagText::Position tagPosition{ VariousTagText::Position::kEnd };
        };

        [[nodiscard]] int WrapperStyleIndex(VariousTagText::Style style) noexcept
        {
            for (std::size_t index = 0; index < kWrapperStyles.size(); ++index) {
                if (kWrapperStyles[index] == style) return static_cast<int>(index);
            }
            return 0;
        }

        [[nodiscard]] int TagPositionIndex(VariousTagText::Position position) noexcept
        {
            return position == VariousTagText::Position::kEnd ? 0 : 1;
        }

        [[nodiscard]] bool IsAvailable()
        {
            return SKSEMenuFramework::IsInstalled() &&
                   SKSEMenuFramework::GetMenuFrameworkVersion() > 0.0F;
        }

        void QueueSettingsUpdate(MenuSettingsUpdate update)
        {
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                SKSE::log::error("Settings change could not be applied: SKSE task interface unavailable");
                return;
            }

            tasks->AddTask([update = std::move(update)]() {
                auto& config = Config::GetSingleton();
                (void)config.ApplyMenuSettings(update);
                (void)BookProcessor::Apply();
            });
        }

        void __stdcall RenderSettings()
        {
            static MenuSettings settings;
            static bool initialized = false;
            if (!initialized) {
                const auto& config = Config::GetSingleton();
                settings.enabled = config.Enabled();
                settings.skillTagsEnabled = config.SkillTagsEnabled();
                settings.tagEnabled = config.TagEnabled();
                settings.fallback = config.PluginNameFallbackEnabled();
                settings.immersiveMode = config.ImmersiveMode();
                settings.officialContentTagsEnabled = config.OfficialContentTagsEnabled();
                settings.tagWrapperStyle = config.TagWrapperStyle();
                settings.tagPosition = config.TagPosition();
                initialized = true;
            }

            MenuSettingsUpdate update;
            if (ImGuiMCP::Checkbox("Enable Various Book Tags", &settings.enabled)) {
                update.enabled = settings.enabled;
            }
            if (ImGuiMCP::Checkbox(
                    "Enable skill and spell-school tags by default", &settings.skillTagsEnabled)) {
                update.skillTagsEnabled = settings.skillTagsEnabled;
            }
            if (ImGuiMCP::IsItemHovered(0)) {
                ImGuiMCP::SetTooltip(
                    "DEFAULT: ON\n"
                    "> Tags such as (Restoration) or (Archery)");
            }
            if (ImGuiMCP::Checkbox("Enable plugin tags by default", &settings.tagEnabled)) {
                update.tagEnabled = settings.tagEnabled;
            }
            if (ImGuiMCP::IsItemHovered(0)) {
                ImGuiMCP::SetTooltip(
                    "DEFAULT: ON\n"
                    "> Tags such as (Little Library) or (Immersive College)");
            }

            if (ImGuiMCP::Checkbox(
                    "Enable \"immersive\" mode (more aggressive auto-hide feature)",
                    &settings.immersiveMode)) {
                update.immersiveMode = settings.immersiveMode;
            }
            if (ImGuiMCP::IsItemHovered(0)) {
                ImGuiMCP::SetTooltip(
                    "DEFAULT: OFF\n"
                    "> Hides plugin tags when their tag name appears anywhere in the book title, rather than only when already present as a tag");
            }

            if (ImGuiMCP::Checkbox(
                    "Allow plugin-filename fallback tags", &settings.fallback)) {
                update.pluginNameFallbackEnabled = settings.fallback;
            }
            if (ImGuiMCP::IsItemHovered(0)) {
                ImGuiMCP::SetTooltip(
                    "DEFAULT: OFF\n"
                    "> Uses plugin filename as tag for unconfigured plugins");
            }

            if (ImGuiMCP::Checkbox(
                    "Allow plugin tags for Official (vanilla/CC) content",
                    &settings.officialContentTagsEnabled)) {
                update.officialContentTagsEnabled = settings.officialContentTagsEnabled;
            }
            if (ImGuiMCP::IsItemHovered(0)) {
                ImGuiMCP::SetTooltip(
                    "DEFAULT: OFF\n"
                    "> Allows plugin tags such as (Fishing) or (Skyrim)");
            }

            int wrapperStyle = WrapperStyleIndex(settings.tagWrapperStyle);
            const char* wrapperStyleNames[] = {
                "Parentheses ( )",
                "Brackets [ ]",
                "Braces { }"
            };
            if (ImGuiMCP::Combo(
                    "Tag wrapper", &wrapperStyle, wrapperStyleNames,
                    static_cast<int>(kWrapperStyles.size()))) {
                settings.tagWrapperStyle = kWrapperStyles[static_cast<std::size_t>(wrapperStyle)];
                update.tagWrapperStyle = settings.tagWrapperStyle;
            }
            if (ImGuiMCP::IsItemHovered(0)) {
                ImGuiMCP::SetTooltip(
                    "DEFAULT: PARENTHESES");
            }

            int tagPosition = TagPositionIndex(settings.tagPosition);
            const char* tagPositionNames[] = { "End", "Start" };
            if (ImGuiMCP::Combo(
                    "Tag position", &tagPosition, tagPositionNames,
                    static_cast<int>(kTagPositions.size()))) {
                settings.tagPosition = kTagPositions[static_cast<std::size_t>(tagPosition)];
                update.tagPosition = settings.tagPosition;
            }
            if (ImGuiMCP::IsItemHovered(0)) {
                ImGuiMCP::SetTooltip(
                    "DEFAULT: END\n"
                    "> Positions/places tags before or after text");
            }

            if (update.enabled.has_value() || update.skillTagsEnabled.has_value() ||
                update.tagEnabled.has_value() || update.pluginNameFallbackEnabled.has_value() ||
                update.immersiveMode.has_value() || update.officialContentTagsEnabled.has_value() ||
                update.tagWrapperStyle.has_value() || update.tagPosition.has_value()) {
                QueueSettingsUpdate(std::move(update));
            }
        }
    }

    void Register()
    {
        static bool registered = false;
        if (registered) return;

        if (!IsAvailable()) {
            SKSE::log::info("SKSE Menu Framework not detected; in-game settings menu unavailable");
            return;
        }

        SKSE::log::info(
            "SKSE Menu Framework: {}",
            SKSEMenuFramework::GetMenuFrameworkVersion());
        SKSEMenuFramework::SetSection("Various x Tags");
        SKSEMenuFramework::AddSectionItem("Books", RenderSettings);
        registered = true;
    }
}
