#pragma once

#include <QSettings>
#include <QVariantMap>

namespace SubtitleStartupDefault
{
inline constexpr auto key = "download/startupSubtitles";

struct Values
{
    bool subtitles = false;
    bool autoSubtitles = false;
    bool excludeLiveChat = false;
    QString languages;

    bool operator==(const Values&) const = default;
};

inline Values load(const QSettings& settings)
{
    const auto saved = settings.value(key).toMap();
    // Read a complete saved group or the complete legacy group, never a mixture.
    const auto manual = saved.value(QStringLiteral("subtitles"));
    const auto automatic = saved.value(QStringLiteral("autoSubtitles"));
    const auto exclude = saved.value(QStringLiteral("excludeLiveChat"));
    const auto languages = saved.value(QStringLiteral("languages"));
    if (manual.typeId() == QMetaType::Bool && automatic.typeId() == QMetaType::Bool &&
        exclude.typeId() == QMetaType::Bool && languages.typeId() == QMetaType::QString)
        return {manual.toBool(), automatic.toBool(), exclude.toBool(), languages.toString()};

    return {settings.value("download/subtitles", false).toBool(),
            settings.value("download/autoSubtitles", false).toBool(),
            settings.value("download/excludeLiveChat", false).toBool(),
            settings.value("download/subtitleLangs").toString()};
}

inline void stage(QSettings& settings, const Values& values)
{
    settings.setValue(key, QVariantMap{
        {QStringLiteral("subtitles"), values.subtitles},
        {QStringLiteral("autoSubtitles"), values.autoSubtitles},
        {QStringLiteral("excludeLiveChat"), values.excludeLiveChat},
        {QStringLiteral("languages"), values.languages.trimmed()}
    });
}

inline bool save(QSettings& settings, const Values& values)
{
    stage(settings, values);
    settings.sync();
    return settings.status() == QSettings::NoError;
}
}
