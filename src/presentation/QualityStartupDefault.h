#pragma once

#include <QComboBox>
#include <QSettings>
#include <QSignalBlocker>

namespace QualityStartupDefault
{
inline constexpr auto key = "download/startupMaxHeight";

// Persist the height itself (0 = automatic), not the combo row or translated text.
inline void restore(const QSettings& settings, QComboBox& choices)
{
    bool validNumber = false;
    const int height = settings.value(key, 0).toString().toInt(&validNumber);
    const int index = validNumber ? choices.findData(height) : -1;
    const QSignalBlocker blocker(choices);
    choices.setCurrentIndex(index >= 0 ? index : choices.findData(0));
}

inline bool stage(QSettings& settings, const QComboBox& choices)
{
    bool valid = false;
    const int height = choices.currentData().toInt(&valid);
    if (!valid || height < 0)
        return false;
    settings.setValue(key, height);
    return true;
}

inline bool save(QSettings& settings, const QComboBox& choices)
{
    if (!stage(settings, choices)) return false;
    settings.sync();
    return settings.status() == QSettings::NoError;
}
}
