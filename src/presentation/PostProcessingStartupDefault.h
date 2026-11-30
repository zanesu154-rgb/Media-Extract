#pragma once

#include <QSettings>
#include <QVariantMap>

namespace PostProcessingStartupDefault
{
inline constexpr auto key = "download/startupPostProcessing";

struct Values
{
    bool embedThumbnail = false;
    bool embedMetadata = false;

    bool operator==(const Values&) const = default;
};

inline Values load(const QSettings& settings)
{
    const auto group = settings.value(key).toMap();
    const auto thumbnail = group.value(QStringLiteral("embedThumbnail"));
    const auto metadata = group.value(QStringLiteral("embedMetadata"));
    if (thumbnail.typeId() == QMetaType::Bool && metadata.typeId() == QMetaType::Bool)
        return {thumbnail.toBool(), metadata.toBool()};

    // Fall back as a pair; do not mix a partial new group with legacy settings.
    return {settings.value("download/embedThumbnail", false).toBool(),
            settings.value("download/embedMetadata", false).toBool()};
}

inline void stage(QSettings& settings, const Values& values)
{
    settings.setValue(key, QVariantMap{
        {QStringLiteral("embedThumbnail"), values.embedThumbnail},
        {QStringLiteral("embedMetadata"), values.embedMetadata}
    });
}

inline bool save(QSettings& settings, const Values& values)
{
    stage(settings, values);
    settings.sync();
    return settings.status() == QSettings::NoError;
}
}
