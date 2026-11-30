#pragma once

#include "../../domain/DownloadRequest.h"
#include "../../../core/YtDlpDownloadEngine.h"

namespace YtDlpAdapter
{
    // Pure value mapping, not execution validation or credential preparation.
    // Returns a fresh configuration: cookieFile is always empty. A future
    // execution owner must bind credentials only after existing checks/consent.
    // No logging: URL/options may contain secrets. No process is instantiated.
    // Throws std::invalid_argument for an unsupported Mode; future callers must
    // handle mapping failure before preparing credentials or starting execution.
    DownloadOptions toDownloadOptions(const DownloadRequests::DownloadRequest& request);
}
