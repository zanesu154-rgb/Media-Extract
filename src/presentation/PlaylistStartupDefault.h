#pragma once

#include <QSettings>
#include <QVariantMap>
#include <algorithm>

namespace PlaylistStartupDefault
{
inline constexpr auto key = "download/startupPlaylist";
inline constexpr int minLimit = 0;
inline constexpr int maxLimit = 9999;

struct Values
{
    bool allowPlaylist = false;
    int playlistLimit = minLimit;

    bool operator==(const Values&) const = default;
};

inline bool validLimit(int limit)
{
    return limit >= minLimit && limit <= maxLimit;
}

inline Values load(const QSettings& settings)
{
    const auto group = settings.value(key).toMap();
    const auto allowed = group.value(QStringLiteral("allowPlaylist"));
    const auto limit = group.value(QStringLiteral("playlistLimit"));
    if (allowed.typeId() == QMetaType::Bool && limit.typeId() == QMetaType::Int && validLimit(limit.toInt()))
        return {allowed.toBool(), limit.toInt()};

    // Use the legacy pair, preserving the former spin box's clamping behavior.
    return {settings.value("download/allowPlaylist", false).toBool(),
            std::clamp(settings.value("download/playlistLimit", minLimit).toInt(), minLimit, maxLimit)};
}

inline bool stage(QSettings& settings, const Values& values)
{
    if (!validLimit(values.playlistLimit))
        return false;

    // Preserve the displayed limit even when the switch is off.
    settings.setValue(key, QVariantMap{
        {QStringLiteral("allowPlaylist"), values.allowPlaylist},
        {QStringLiteral("playlistLimit"), values.playlistLimit}
    });
    return true;
}

inline bool save(QSettings& settings, const Values& values)
{
    if (!stage(settings, values)) return false;
    settings.sync();
    return settings.status() == QSettings::NoError;
}
}
