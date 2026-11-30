#include "../src/infrastructure/ytdlp/DownloadAdmission.h"
#include <iostream>
int main()
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* text)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << text << '\n'; } };
    for (const auto state : {DownloadState::Idle, DownloadState::Completed, DownloadState::Failed, DownloadState::Cancelled})
    {
        check(!YtDlpAdapter::occupiesDownloadSlot(false, state), "inactive terminal/idle allows admission");
        check(YtDlpAdapter::occupiesDownloadSlot(true, state), "running flag dominates stale state");
    }
    for (const auto state : {DownloadState::Preparing, DownloadState::Downloading, DownloadState::PostProcessing,
                            DownloadState::StoppingForDecision, DownloadState::AwaitingDecision})
    {
        check(YtDlpAdapter::occupiesDownloadSlot(false, state), "nonterminal owns slot even without process");
        check(YtDlpAdapter::occupiesDownloadSlot(true, state), "active nonterminal owns slot");
    }
    check(YtDlpAdapter::occupiesDownloadSlot(false, static_cast<DownloadState>(999)), "unknown state fails closed");
    for (unsigned mask = 0; mask < 8; ++mask)
    {
        check(YtDlpAdapter::canClearSavedCookie(mask & 1, mask & 2, mask & 4) == (mask == 0),
              "manual Cookie clear requires idle parsing, batch and download slot");
    }
    check(!YtDlpAdapter::canClearSavedCookie(false, false,
              YtDlpAdapter::occupiesDownloadSlot(false, DownloadState::AwaitingDecision)),
          "stopped download keeps Cookie protected while waiting for decision");
    std::cout << "DownloadAdmission: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
