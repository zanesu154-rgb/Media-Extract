#pragma once
#include "DownloadRequestMapper.h"
namespace YtDlpAdapter
{
    // Transitional production boundary: capture finalized UI options before M1
    // prepares credentials. No trimming, logging, IO or credential file capture.
    // Reject pre-bound cookieFile and ambiguous mixed selectors instead of loss.
    std::optional<DownloadRequests::DownloadRequest> captureDownloadRequest(
        const DownloadOptions& options, std::optional<quint64> importedCookieRevision = {});

    bool exactCookieContextMatches(const DownloadRequests::DownloadRequest& request,
                                  quint64 currentRevision, bool hasImportedCookie);
}
