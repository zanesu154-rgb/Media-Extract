#pragma once
#include "../domain/DownloadRequest.h"
#include <QList>

struct PendingDownloadItem
{
    QString url;
    std::optional<DownloadRequests::DownloadRequest> exactRequest;
};
inline bool validPendingItem(const PendingDownloadItem& item)
{
    if (item.url.trimmed().isEmpty()) return false;
    if (!item.exactRequest) return true;
    return item.url == item.url.trimmed() && item.url == item.exactRequest->url()
        && std::holds_alternative<DownloadRequests::ExactSelection>(item.exactRequest->selection())
        && !item.exactRequest->options().allowPlaylist;
}
