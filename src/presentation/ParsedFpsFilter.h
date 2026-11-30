#pragma once

#include "../domain/FormatSelectionPolicy.h"

#include <QComboBox>
#include <QSet>
#include <QSettings>
#include <array>
#include <QSignalBlocker>
#include <algorithm>
#include <limits>

namespace ParsedFpsFilter
{
inline constexpr std::array startupRates{0, 24, 25, 30, 48, 50, 60, 90, 100, 120, 144, 240};
inline constexpr auto startupKey = "download/startupParsedFps";

inline int loadStartupRate(const QSettings& settings)
{
    const int rate = settings.value(startupKey, 0).toInt();
    return std::find(startupRates.begin(), startupRates.end(), rate) != startupRates.end() ? rate : 0;
}

inline void reset(QComboBox& box, const QVector<VideoFormat>& formats = {}, int preferredRate = 0)
{
    QSet<int> categories;
    for (const auto& format : formats)
    {
        if (!FormatSelectionPolicy::videoCandidate(format) ||
            !(format.fps > 0 && format.fps <= (std::numeric_limits<int>::max)()))
            continue;
        const int category = FormatSelectionPolicy::fpsCategory(format.fps);
        if (category > 0)
            categories.insert(category);
    }

    auto sorted = categories.values();
    std::sort(sorted.begin(), sorted.end());
    const QSignalBlocker blocker(&box);
    box.clear();
    box.addItem(QStringLiteral("自动（最高可用）"), 0);
    for (int category : sorted)
        box.addItem(QStringLiteral("%1 FPS").arg(category), category);
    box.setCurrentIndex(qMax(0, box.findData(preferredRate)));
}

inline void updateEnabled(QComboBox& box, bool hasParsedVideo, bool busy)
{
    box.setEnabled(hasParsedVideo && !busy && box.count() > 1);
}
}
