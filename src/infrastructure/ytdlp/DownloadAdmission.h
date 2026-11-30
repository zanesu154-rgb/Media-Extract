#pragma once
#include "../../../core/YtDlpDownloadEngine.h"

namespace YtDlpAdapter
{
    // The manual delete action can also clean up the current task's file.
    inline bool canClearSavedCookie(bool parsing, bool batchRunning, bool downloadOccupied)
    {
        return !parsing && !batchRunning && !downloadOccupied;
    }

    // UI admission only, not process liveness or a token-routing guarantee.
    // A stopped attempt awaiting the user's decision still owns this slot.
    inline bool occupiesDownloadSlot(bool running, DownloadState state)
    {
        if (running) return true;
        switch (state)
        {
        case DownloadState::Idle:
        case DownloadState::Completed:
        case DownloadState::Failed:
        case DownloadState::Cancelled:
            return false;
        case DownloadState::Preparing:
        case DownloadState::Downloading:
        case DownloadState::PostProcessing:
        case DownloadState::StoppingForDecision:
        case DownloadState::AwaitingDecision:
            return true;
        default:
            return true; // Unknown state must not admit a replacement task.
        }
    }
}
