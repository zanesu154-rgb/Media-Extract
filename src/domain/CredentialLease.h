#pragma once
#include "SessionItemLifecycle.h"
#include <QUuid>

namespace CredentialLeases
{
    struct Token
    {
        QUuid session;
        SessionItems::EventToken attempt;
        bool operator==(const Token&) const = default;
    };
    enum class State { Ready, InUse, RetainedForDecision, CleanupPending, Released, Quarantined };
    enum class Disposition { RetainForDecision, Release };
    // Protocol only: caller attests ALL consumers for this immutable attempt
    // are quiescent. This value does not observe/authenticate any real process.
    struct Quiescence { Token token; };

    // Represents one already-prepared, owned lease. No files, paths, secrets,
    // allocation/cleanup callbacks or process observation. Single threaded.
    // Preparation/partial-write states and manager-wide admission are not here.
    class CredentialLease final
    {
    public:
        explicit CredentialLease(Token first);
        CredentialLease(const CredentialLease&) = delete;
        CredentialLease& operator=(const CredentialLease&) = delete;
        CredentialLease(CredentialLease&&) = delete;
        CredentialLease& operator=(CredentialLease&&) = delete;
        State state() const { return m_state; }
        Token token() const { return m_token; }
        bool borrow(const Token& token);
        bool settle(const Quiescence& evidence, Disposition disposition);
        // Explicitly relinquishes decision retention, NOT an idle GC poll.
        bool requestCleanup(const Token& token);
        // Returns input acceptance, not deletion success. false result keeps
        // CleanupPending; true is an external attestation of complete removal.
        bool cleanupResult(const Token& token, bool allOwnedResourcesGone);
        // Conservative sticky quarantine. Recovery needs a separately designed
        // ownership/observer protocol; no generic bool can clear quarantine.
        bool quarantine(const Token& token);
    private:
        Token m_token;
        State m_state = State::Ready;
    };
}
