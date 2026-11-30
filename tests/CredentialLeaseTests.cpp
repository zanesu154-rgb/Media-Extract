#include "../src/domain/CredentialLease.h"
#include <iostream>
#include <limits>
#include <type_traits>
using namespace CredentialLeases;
static_assert(!std::is_copy_constructible_v<CredentialLease>);
static_assert(!std::is_move_constructible_v<CredentialLease>);
int main() try
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* name)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << name << '\n'; } };
    const Token first{QUuid::createUuid(), {{1}, {1}}};
    auto second = first; second.attempt.attempt.value = 2;
    for (int kind = 0; kind < 3; ++kind)
    {
        auto bad = first;
        if (kind == 0) bad.session = {};
        if (kind == 1) bad.attempt.item.value = 0;
        if (kind == 2) bad.attempt.attempt.value = 0;
        bool rejected = false;
        try { CredentialLease invalid(bad); } catch (const std::invalid_argument&) { rejected = true; }
        check(rejected, "invalid constructor identity");
    }
    CredentialLease lease(first);
    check(lease.state() == State::Ready, "ready only, no preparation IO");
    check(!lease.settle({first}, Disposition::Release), "no unregistered release");
    check(!lease.cleanupResult(first, true), "cleanup evidence before permission rejected");
    check(lease.borrow(first), "first borrow");
    check(!lease.borrow(first) && !lease.borrow(second), "one outstanding attempt");
    check(!lease.requestCleanup(first), "in-use cleanup forbidden");
    check(!lease.settle({first}, static_cast<Disposition>(99)), "unknown disposition rejected");
    for (int kind = 0; kind < 3; ++kind)
    {
        auto wrong = first;
        if (kind == 0) wrong.session = QUuid::createUuid();
        if (kind == 1) wrong.attempt.item.value = 2;
        if (kind == 2) wrong.attempt.attempt.value = 9;
        check(!lease.settle({wrong}, Disposition::Release) && !lease.requestCleanup(wrong) &&
              !lease.quarantine(wrong) && !lease.cleanupResult(wrong, true), "wrong identity cannot mutate lease");
        check(lease.state() == State::InUse && lease.token() == first, "foreign evidence unchanged");
    }
    check(lease.settle({first}, Disposition::RetainForDecision), "explicit all-consumer attestation retains");
    check(!lease.settle({first}, Disposition::Release), "duplicate old evidence cannot discard retained decision");
    check(!lease.borrow(first), "cannot reuse old attempt");
    auto skipped = second; skipped.attempt.attempt.value = 3;
    check(!lease.borrow(skipped), "attempt skipping rejected");
    auto foreignBorrow = second; foreignBorrow.session = QUuid::createUuid();
    check(!lease.borrow(foreignBorrow), "retained lease rejects foreign session borrower");
    foreignBorrow = second; foreignBorrow.attempt.item.value = 9;
    check(!lease.borrow(foreignBorrow), "retained lease rejects foreign item borrower");
    check(lease.borrow(second) && lease.token() == second, "new attempt handoff");
    check(!lease.quarantine(first) && !lease.cleanupResult(first, true), "old attempt cannot quarantine or clean new borrow");
    check(!lease.settle({first}, Disposition::Release) && !lease.requestCleanup(first), "stale release cannot affect new borrower");
    check(lease.state() == State::InUse, "new borrower remains protected");
    check(lease.settle({second}, Disposition::Release), "terminal quiescence permits cleanup");
    check(lease.cleanupResult(second, false) && lease.state() == State::CleanupPending, "cleanup failure stays pending");
    check(!lease.borrow(second), "pending cleanup blocks reuse");
    check(lease.requestCleanup(second), "cleanup retry idempotent");
    check(lease.cleanupResult(second, true) && lease.state() == State::Released, "explicit successful cleanup");
    check(lease.cleanupResult(second, true) && lease.requestCleanup(second), "released cleanup idempotent");
    check(!lease.borrow(second) && !lease.quarantine(second), "released cannot revive");
    CredentialLease unused(first);
    check(unused.requestCleanup(first) && unused.cleanupResult(first, true) && unused.state() == State::Released,
          "unused prepared lease cleans without consumer evidence");
    CredentialLease retained(first);
    retained.borrow(first); retained.settle({first}, Disposition::RetainForDecision);
    check(retained.requestCleanup(first) && retained.state() == State::CleanupPending, "explicit decision relinquishes retention");
    for (bool inUse : {false, true})
    {
        CredentialLease isolated(first);
        if (inUse) isolated.borrow(first);
        check(isolated.quarantine(first) && isolated.quarantine(first), "quarantine sticky idempotent");
        check(!isolated.borrow(first) && !isolated.requestCleanup(first) && !isolated.cleanupResult(first, true) &&
              !isolated.settle({first}, Disposition::Release), "unknown safety cannot clear quarantine");
    }
    auto exhausted = first; exhausted.attempt.attempt.value = std::numeric_limits<quint64>::max();
    CredentialLease max(exhausted);
    max.borrow(exhausted); max.settle({exhausted}, Disposition::RetainForDecision);
    auto wrapped = exhausted; wrapped.attempt.attempt.value = 0;
    check(!max.borrow(wrapped), "attempt exhaustion cannot wrap");
    std::cout << "CredentialLease: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error) { std::cout << "FAIL: " << error.what() << '\n'; return 1; }
