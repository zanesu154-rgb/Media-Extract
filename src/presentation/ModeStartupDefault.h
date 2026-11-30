#pragma once

#include <QComboBox>
#include <QSettings>
#include <QSignalBlocker>

namespace ModeStartupDefault
{
inline constexpr auto key = "download/startupMode";
inline constexpr auto legacyKey = "download/mode";

// Policy codes used by the existing format filter and selector, not UI row numbers.
inline constexpr int videoAndAudio = 0;
inline constexpr int videoOnly = 1;
inline constexpr int audioOnly = 2;

inline QString idFor(int code)
{
    switch (code)
    {
    case videoAndAudio: return QStringLiteral("video-and-audio");
    case videoOnly: return QStringLiteral("video-only");
    case audioOnly: return QStringLiteral("audio-only");
    default: return {};
    }
}

inline int currentCode(const QComboBox* choices)
{
    return choices ? choices->currentData().toInt() : videoAndAudio;
}

inline int startupCode(const QSettings& settings)
{
    const auto saved = settings.value(key).toString();
    for (int code : {videoAndAudio, videoOnly, audioOnly})
        if (saved == idFor(code))
            return code;

    // The legacy key stored the old row, whose fixed order is independent of today's UI.
    switch (settings.value(legacyKey).toString().toInt())
    {
    case 1: return videoOnly;
    case 2: return audioOnly;
    default: return videoAndAudio;
    }
}

inline void restore(const QSettings& settings, QComboBox& choices)
{
    const int index = choices.findData(startupCode(settings));
    const QSignalBlocker blocker(choices);
    choices.setCurrentIndex(index >= 0 ? index : choices.findData(videoAndAudio));
}

inline bool stage(QSettings& settings, const QComboBox& choices)
{
    bool valid = false;
    const int code = choices.currentData().toInt(&valid);
    const auto id = idFor(code);
    if (!valid || id.isEmpty())
        return false;
    settings.setValue(key, id);
    return true;
}

inline bool save(QSettings& settings, const QComboBox& choices)
{
    if (!stage(settings, choices)) return false;
    settings.sync();
    return settings.status() == QSettings::NoError;
}
}
