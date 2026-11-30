#pragma once
#include <QStringList>
#include <QRegularExpression>

struct HomeUrlInput
{
    QStringList urls;
    qsizetype ignoredTokens = 0;
};

// Exactly the former home-to-dialog prefill rule. Not full URL validation.
inline HomeUrlInput parseHomeUrlInput(const QString& text)
{
    HomeUrlInput result;
    for (const auto& part : text.trimmed().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts))
    {
        const auto candidate = part.trimmed();
        if (candidate.startsWith("http://", Qt::CaseInsensitive) || candidate.startsWith("https://", Qt::CaseInsensitive))
            result.urls.append(candidate);
        else
            ++result.ignoredTokens;
    }
    return result;
}

inline QString homeUrlInputSummary(qsizetype count, qsizetype ignored)
{
    return QStringLiteral("前缀筛选链接：%1；忽略的非链接片段：%2。保留顺序及重复；仅本地前缀筛选，未检查可下载性。")
        .arg(count).arg(ignored);
}
