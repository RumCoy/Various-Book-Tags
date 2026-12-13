#pragma once

#include <string_view>

namespace VariousBookTags::EmbeddedData
{
    [[nodiscard]] std::string_view GetTagDeck() noexcept;
    [[nodiscard]] std::string_view GetOfficialTagDeck() noexcept;
}
