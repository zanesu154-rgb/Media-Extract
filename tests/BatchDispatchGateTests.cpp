#include "../src/application/BatchDispatchGate.h"
#include <iostream>
int main()
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* text)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << text << '\n'; } };
    BatchDispatchGate gate, other;
    check(!gate.schedule(0), "inactive gate cannot schedule");
    gate.begin(); other.begin();
    check(!gate.schedule(-1), "negative index rejected");
    const auto first = gate.schedule(1).value();
    check(!first.batch.isNull() && !first.dispatch.isNull(), "dispatch captures identity");
    check(!gate.consume(first, 0), "wrong current index cannot dispatch");
    check(!other.consume(first, 1), "foreign gate rejected");
    auto forged = first; forged.dispatch = QUuid::createUuid();
    check(!gate.consume(forged, 1), "wrong dispatch rejected");
    check(gate.consume(first, 1), "matching dispatch consumed");
    check(!gate.consume(first, 1), "dispatch once only");
    const auto superseded = gate.schedule(2).value();
    const auto replacement = gate.schedule(2).value();
    check(!gate.consume(superseded, 2), "replaced pending callback rejected");
    check(gate.consume(replacement, 2), "latest pending callback runs");
    const auto cancelled = gate.schedule(3).value();
    gate.end();
    check(!gate.consume(cancelled, 3) && !gate.schedule(0), "ending invalidates pending callback");
    gate.begin();
    const auto newBatch = gate.schedule(3).value();
    check(newBatch.batch != cancelled.batch && !gate.consume(cancelled, 3), "same local index new batch isolated");
    check(gate.consume(newBatch, 3), "new batch unaffected by stale callback");
    gate.end(); gate.end();
    check(!gate.consume(newBatch, 3), "ending idempotent");
    std::cout << "BatchDispatchGate: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
