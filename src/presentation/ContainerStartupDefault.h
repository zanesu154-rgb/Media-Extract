#pragma once

#include <QComboBox>
#include <QSettings>
#include <QSignalBlocker>

namespace ContainerStartupDefault
{
inline constexpr auto key = "download/startupContainer";
inline constexpr auto legacyKey = "download/container";

inline bool isSupported(const QString& id)
{
    return id == QStringLiteral("mp4") || id == QStringLiteral("mkv") || id == QStringLiteral("webm");
}

inline QString startupId(const QSettings& settings)
{
    const auto saved = settings.value(key).toString();
    if (isSupported(saved))
        return saved;

    // The old schema stored row numbers, with this fixed historical order.
    bool valid = false;
    const auto legacy = settings.value(legacyKey).toString().toInt(&valid);
    if (valid && legacy == 1)
        return QStringLiteral("mkv");
    if (valid && legacy == 2)
        return QStringLiteral("webm");
    return QStringLiteral("mp4");
}

inline void restore(const QSettings& settings, QComboBox& choices)
{
    const auto index = choices.findData(startupId(settings));
    const QSignalBlocker blocker(choices);
    choices.setCurrentIndex(index >= 0 ? index : choices.findData(QStringLiteral("mp4")));
}

inline QString currentId(const QComboBox& choices)
{
    const auto id = choices.currentData().toString();
    return isSupported(id) ? id : QStringLiteral("mp4");
}

inline bool stage(QSettings& settings, const QComboBox& choices)
{
    const auto id = choices.currentData().toString();
    if (!isSupported(id))
        return false;
    // Keep the previous key readable by existing builds. Do not back-write it.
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
