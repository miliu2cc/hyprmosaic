#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace Hyprdrive::SearchJump {

// IDs stay assigned while a window is visible. Holding Super also reserves a
// departed window's letter until release, so the chord cannot switch targets.
class CBindings {
  public:
    void update(std::span<const uint64_t> visible, bool held) {
        if (held && !empty())
            return;
        for (auto& id : m_ids)
            if (id && !std::ranges::contains(visible, *id))
                id.reset();
        for (const auto id : visible) {
            if (letter(id))
                continue;
            const auto slot = std::ranges::find(m_ids, std::optional<uint64_t>{});
            if (slot == m_ids.end())
                break;
            *slot = id;
        }
    }

    char letter(uint64_t id) const {
        const auto slot = std::ranges::find(m_ids, std::optional{id});
        return slot == m_ids.end() ? 0 : static_cast<char>('A' + (slot - m_ids.begin()));
    }

    std::optional<uint64_t> target(char letter) const {
        if (letter < 'A' || letter > 'Z')
            return std::nullopt;
        return m_ids[letter - 'A'];
    }

    bool empty() const {
        return std::ranges::none_of(m_ids, [](const auto& id) { return id.has_value(); });
    }

  private:
    std::array<std::optional<uint64_t>, 26> m_ids{};
};

}
