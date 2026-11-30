#pragma once
#include <QStringList>

namespace AutomaticFormatSort
{
    // Explicit-expression (current batch) path only. Exact IDs stay untouched.
    // Force prevents extractor preference from preceding the agreed policy.
    // Audio-only uses abr first; separate audio candidates have no video
    // dimensions/fps/vbr, so abr orders them in the video+audio expression too.
    inline QStringList arguments(bool hasExpression, bool audioOnly)
    {
        if (!hasExpression)
            return {};
        return {QStringLiteral("--format-sort-force"), QStringLiteral("--format-sort"),
            audioOnly ? QStringLiteral("abr") : QStringLiteral("height,fps,vbr,abr")};
    }
}
