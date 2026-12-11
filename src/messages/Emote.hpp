// SPDX-FileCopyrightText: 2018 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include "common/Aliases.hpp"
#include "common/FlagsEnum.hpp"
#include "messages/ImageSet.hpp"

#include <magic_enum/magic_enum.hpp>
#include <QStringList>

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>

class QJsonObject;

namespace chatterino {

enum class EmoteEffectFlag : uint32_t {
    None = 0,
    /// Modifier emote's own image is not drawn on top of the target emote
    Hidden = 1U << 0,
    /// Flip the target emote horizontally (FFZ: ffzX, BTTV: h!)
    FlipX = 1U << 1,
    /// Flip the target emote vertically (FFZ: ffzY, BTTV: v!)
    FlipY = 1U << 2,
    /// Double the target emote's width (FFZ: ffzW, BTTV: w!)
    GrowX = 1U << 3,
    /// Apply grayscale(1) brightness(0.7) contrast(2.5) filter (FFZ: ffzCursed, BTTV: c!)
    Cursed = 1U << 14,
    /// Modifier applies to the emote on the right instead of the left (BTTV modifiers)
    Prefix = 1U << 24,
    /// Remove the leading space before the target emote (BTTV: z!)
    ZeroSpace = 1U << 25,
    /// Rotate the target emote -90 degrees with max-width 28px (BTTV: l!)
    RotateLeft = 1U << 26,
    /// Rotate the target emote +90 degrees with max-width 28px (BTTV: r!)
    RotateRight = 1U << 27,
    /// Animated rainbow party filter (BTTV: p!)
    Party = 1U << 28,
    /// Animated shake translation (BTTV: s!)
    Shake = 1U << 29,
};
using EmoteEffectFlags = FlagsEnum<EmoteEffectFlag>;

struct Emote {
    EmoteName name;
    ImageSet images;
    Tooltip tooltip;
    Url homePage;
    bool zeroWidth{};
    EmoteId id;
    EmoteAuthor author;
    /**
     * If this emote is aliased, this contains
     * the original (base) name of the emote.
     */
    std::optional<EmoteName> baseName;
    QStringList tags;
    EmoteEffectFlags effects;

    // FOURTF: no solution yet, to be refactored later
    const QString &getCopyString() const
    {
        return this->name.string;
    }

    QJsonObject toJson() const;
};

bool operator==(const Emote &a, const Emote &b);

using EmotePtr = std::shared_ptr<const Emote>;

class EmoteMap : public std::unordered_map<EmoteName, EmotePtr, EmoteNameHash,
                                           std::equal_to<>>
{
public:
    /**
     * Finds an emote by it's id with a hint to it's name.
     *
     * 1. Searches by name for the emote, checking if the ids match (fast-path).
     * 2. Searches through the map for an emote with the `emoteID` (slow-path).
     *
     * @param emoteNameHint A hint to the name of the searched emote,
     *                      may be empty.
     * @param emoteID The emote id to search for.
     * @return An iterator to the found emote (possibly this->end()).
     */
    EmoteMap::const_iterator findEmote(const QString &emoteNameHint,
                                       const QString &emoteID) const;
};

inline const std::shared_ptr<const EmoteMap> EMPTY_EMOTE_MAP = std::make_shared<
    const EmoteMap>();  // NOLINT(cert-err58-cpp) -- assume this doesn't throw an exception

EmotePtr cachedOrMakeEmotePtr(Emote &&emote, const EmoteMap &cache);
EmotePtr cachedOrMakeEmotePtr(
    Emote &&emote,
    std::unordered_map<EmoteId, std::weak_ptr<const Emote>> &cache,
    std::mutex &mutex, const EmoteId &id);

}  // namespace chatterino

template <>
struct magic_enum::customize::enum_range<chatterino::EmoteEffectFlag> {
    // NOLINTNEXTLINE(readability-identifier-naming)
    static constexpr bool is_flags = true;
};
