#include "../src/application/CredentialLeaseManager.h"
#include <iostream>
#include <type_traits>
using namespace CredentialLeases;
static_assert(!std::is_copy_constructible_v<CredentialLeaseManager>);
static_assert(!std::is_move_constructible_v<CredentialLeaseManager>);
int main() try
{
    int checks = 0, failures = 0;
    const auto check = [&](bool ok, const char* text)
    { ++checks; if (!ok) { ++failures; std::cout << "FAIL: " << text << '\n'; } };
    const Token token{QUuid::createUuid(), {{1}, {1}}};
    CredentialLeaseManager manager, other;
    check(manager.canAdmit() && !manager.snapshot(), "empty admits");
    check(!manager.borrow({}, token) && !manager.cleanupResult({}, token, true), "empty rejects callbacks");
    auto invalid = token; invalid.attempt.item.value = 0;
    bool rejected = false;
    try { manager.admitPrepared(invalid); } catch (const std::invalid_argument&) { rejected = true; }
    check(rejected && manager.canAdmit() && !manager.snapshot(), "invalid admission no mutation");
    const auto first = manager.admitPrepared(token).value();
    const auto foreign = other.admitPrepared(token).value();
    check(first.generation == 1 && foreign.generation == 1 && first.manager != foreign.manager, "manager identity");
    check(!manager.canAdmit() && !manager.admitPrepared(token), "ready blocks second admission");
    check(!manager.borrow(foreign, token) && !manager.requestCleanup(foreign, token) &&
          !manager.quarantine(foreign, token, IsolationReason::OwnershipUnknown), "foreign manager rejected");
    check(manager.borrow(first, token), "managed borrow");
    check(!manager.canAdmit() && !manager.requestCleanup(first, token), "in use blocks cleanup and admission");
    check(manager.settle(first, {token}, Disposition::RetainForDecision), "managed retained decision");
    check(!manager.canAdmit(), "retention blocks admission");
    auto next = token; next.attempt.attempt.value = 2;
    check(manager.borrow(first, next), "same lease new attempt");
    check(!manager.cleanupResult(first, token, true) && !manager.quarantine(first, token,
          IsolationReason::OwnershipUnknown), "old attempt rejected");
    check(manager.settle(first, {next}, Disposition::Release), "release attempt for cleanup");
    check(manager.cleanupResult(first, next, false) && !manager.canAdmit() && !manager.admitPrepared(token),
          "cleanup failure blocks next lease");
    check(manager.cleanupResult(first, next, true) && manager.canAdmit(), "confirmed removal opens admission");
    const auto second = manager.admitPrepared(token).value();
    check(second.manager == first.manager && second.generation == 2, "generation increments even same attempt token");
    check(!manager.borrow(first, token), "stale lease borrow rejected");
    check(!manager.settle(first, {token}, Disposition::Release), "stale lease settle rejected");
    check(!manager.requestCleanup(first, token), "stale cleanup request rejected");
    check(!manager.cleanupResult(first, token, true), "stale cleanup result rejected");
    check(!manager.quarantine(first, token, IsolationReason::OwnershipUnknown), "stale isolation rejected");
    check(manager.snapshot()->state == State::Ready && manager.snapshot()->handle == second,
          "old generation leaves current lease unchanged");
    check(!manager.quarantine(second, token, static_cast<IsolationReason>(99)), "unknown isolation reason rejected");
    check(manager.quarantine(second, token, IsolationReason::QuiescenceUnknown), "quiescence reason recorded");
    check(manager.snapshot()->quiescenceUnknown && !manager.snapshot()->ownershipUnknown, "reason flags separated");
    check(manager.quarantine(second, token, IsolationReason::OwnershipUnknown), "second reason accumulates");
    check(manager.snapshot()->ownershipUnknown && manager.snapshot()->quiescenceUnknown, "both reasons retained");
    check(!manager.canAdmit() && !manager.admitPrepared(token), "quarantine blocks admission");
    check(!manager.requestCleanup(second, token) && !manager.cleanupResult(second, token, true), "quarantine cannot be deleted by boolean");
    check(other.requestCleanup(foreign, token) && other.cleanupResult(foreign, token, true), "other manager independent");
    check(manager.snapshot()->state == State::Quarantined, "foreign cleanup cannot clear isolation");
    CredentialLeaseManager preparing;
    const auto reservation = preparing.reserve(token).value();
    check(preparing.snapshot()->preparing && !preparing.canAdmit() && !preparing.reserve(token), "reservation blocks admission");
    check(!preparing.borrow(reservation, token) && !preparing.requestCleanup(reservation, token) &&
          !preparing.cleanupResult(reservation, token, true) &&
          !preparing.settle(reservation, {token}, Disposition::Release), "preparing forbids execution and ordinary cleanup");
    check(!preparing.prepared(first, token), "foreign reservation cannot commit");
    check(!preparing.preparationFailed(reservation, token, static_cast<PreparationFailure>(99)) &&
          preparing.snapshot()->preparing, "unknown failure leaves reservation intact");
    check(preparing.prepared(reservation, token) && !preparing.snapshot()->preparing, "commit preparation");
    check(!preparing.prepared(reservation, token) && !preparing.preparationFailed(reservation, token,
          PreparationFailure::NoResourcesRemain), "duplicate preparation result rejected");
    check(preparing.borrow(reservation, token), "committed reservation can borrow");
    for (const auto outcome : {PreparationFailure::NoResourcesRemain, PreparationFailure::OwnedResourcesRemain,
                              PreparationFailure::OwnershipUnknown})
    {
        CredentialLeaseManager partial;
        const auto handle = partial.reserve(token).value();
        auto wrong = token; wrong.attempt.attempt.value = 7;
        check(!partial.preparationFailed(handle, wrong, outcome), "wrong preparation identity rejected");
        check(partial.preparationFailed(handle, token, outcome), "preparation failure accepted");
        check(!partial.snapshot()->preparing && !partial.borrow(handle, token) && !partial.prepared(handle, token),
              "failed reservation cannot commit or borrow");
        if (outcome == PreparationFailure::NoResourcesRemain)
        {
            check(partial.canAdmit() && partial.snapshot()->state == State::Released, "no remnants reopens admission");
            const auto newer = partial.reserve(token).value();
            check(newer.generation == handle.generation + 1 && !partial.prepared(handle, token) &&
                  !partial.preparationFailed(handle, token, PreparationFailure::NoResourcesRemain), "old reservation cannot affect new one");
        }
        else if (outcome == PreparationFailure::OwnedResourcesRemain)
        {
            check(!partial.canAdmit() && partial.snapshot()->state == State::CleanupPending, "partial resources block");
            check(partial.cleanupResult(handle, token, false) && !partial.canAdmit(), "failed partial cleanup stays blocked");
            check(partial.cleanupResult(handle, token, true) && partial.canAdmit(), "confirmed partial cleanup reopens");
        }
        else
        {
            check(partial.snapshot()->ownershipUnknown && partial.snapshot()->state == State::Quarantined &&
                  !partial.canAdmit(), "unknown ownership quarantines partial preparation");
        }
    }
    CredentialLeaseManager interrupted;
    const auto interruptedHandle = interrupted.reserve(token).value();
    check(interrupted.quarantine(interruptedHandle, token, IsolationReason::QuiescenceUnknown) &&
          !interrupted.prepared(interruptedHandle, token), "quarantine interrupts preparation permanently");
    std::cout << "CredentialLeaseManager: " << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
catch (const std::exception& error) { std::cout << "FAIL: " << error.what() << '\n'; return 1; }
