#include "../src/application/DownloadCompletionGate.h"
#include <iostream>
int main()
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* text)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << text << '\n'; } };
    DownloadCompletionGate gate;
    check(!gate.consume(), "unstarted callback cannot settle");
    // All three terminal callbacks share the same latch; first wins.
    for (int terminal = 0; terminal < 3; ++terminal)
    {
        gate.begin();
        check(gate.consume(), "current operation settles once");
        for (int duplicate = 0; duplicate < 3; ++duplicate)
            check(!gate.consume(), "same or conflicting terminal duplicate rejected");
    }
    gate.begin();
    // Stop/await/continue do not call begin or consume, so the original claim
    // remains available for the resumed invocation's eventual terminal event.
    check(gate.consume(), "stop and continue retain current operation settlement");
    check(!gate.consume(), "continued operation terminal once");
    gate.begin();
    check(gate.consume(), "new operation after terminal can settle");
    std::cout << "DownloadCompletionGate: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
