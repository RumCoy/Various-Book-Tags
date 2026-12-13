#include "BookProcessor.h"
#include "Config.h"
#include "EmbeddedData.h"
#include "Menu.h"
#include "VxTTagDeckVersion.h"
#include "VxTResource.h"

#include <string>
#include <SKSE/SKSE.h>
#include <spdlog/spdlog.h>

namespace
{
    void LogRuntimeEnvironment(const SKSE::LoadInterface* skse)
    {
        const auto runtimeVersion = skse->RuntimeVersion();
        const auto skseVersion = REL::Version::unpack(skse->SKSEVersion());
        SKSE::log::info(
            "Skyrim runtime: {}.{}.{}",
            runtimeVersion.major(), runtimeVersion.minor(), runtimeVersion.patch());
        SKSE::log::info(
            "SKSE: {}.{}.{}",
            skseVersion.major(), skseVersion.minor(), skseVersion.patch());
    }

    void OnSKSEMessage(SKSE::MessagingInterface::Message* message)
    {
        if (!message || message->type != SKSE::MessagingInterface::kDataLoaded) {
            return;
        }

        const auto tagDeck = VariousBookTags::EmbeddedData::GetTagDeck();
        const auto officialTagDeck = VariousBookTags::EmbeddedData::GetOfficialTagDeck();
        if (tagDeck.empty() || officialTagDeck.empty()) {
            SKSE::log::critical("VBT initialization stopped: embedded Tag Deck data missing");
            return;
        }

        const bool loaded = VxTResource::Load(
            VxTResource::Snapshot{
                .revision = VXT_TAG_DECK_DATA_REVISION,
                .tagDeck = std::string(tagDeck),
                .officialTagDeck = std::string(officialTagDeck)
            },
            [](const VxTResource::Snapshot& snapshot, bool isExternal) {
                return VariousBookTags::Config::GetSingleton().Load(
                    snapshot.tagDeck,
                    snapshot.officialTagDeck,
                    "Data/SKSE/Plugins/VariousBookTags_UserConfig.toml",
                    "Data/SKSE/Plugins/VariousBookTags_tempCache.toml",
                    isExternal);
            });
        if (!loaded) return;

        if (!VariousBookTags::BookProcessor::Apply()) {
            return;
        }
        VariousBookTags::Menu::Register();
        SKSE::log::info("VBT initialized");
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);
    spdlog::set_pattern("[%T.%e] [%=5t] [%l] %v");

#ifdef VXT_DEVELOPMENT_LOGGING
    if (auto logger = spdlog::default_logger()) {
        logger->set_level(spdlog::level::debug);
        logger->flush_on(spdlog::level::debug);
    }
#endif

    LogRuntimeEnvironment(skse);
    SKSE::log::info("VxT Tag Deck commit: {}", VXT_TAG_DECK_SHA);

    auto* messaging = SKSE::GetMessagingInterface();
    if (!messaging || !messaging->RegisterListener(OnSKSEMessage)) {
        SKSE::log::critical("VBT initialization failed: SKSE messaging registration unavailable");
        return false;
    }

    return true;
}
