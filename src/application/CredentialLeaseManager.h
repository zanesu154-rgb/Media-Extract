#pragma once
#include "../domain/CredentialLease.h"
#include <memory>
#include <optional>

namespace CredentialLeases
{
    struct Handle
    {
        QUuid manager;
        quint64 generation = 0;
        bool operator==(const Handle&) const = default;
    };
    enum class PreparationFailure { NoResourcesRemain, OwnedResourcesRemain, OwnershipUnknown };
    enum class IsolationReason { QuiescenceUnknown, OwnershipUnknown };
    struct LeaseSnapshot
    {
        Handle handle;
        Token token;
        State state;
        bool quiescenceUnknown;
        bool ownershipUnknown;
        bool preparing; // state is not borrowable while this reservation is open.
    };
    // One manager admits/reserves one lease at a time. Pure protocol, not a
    // process-wide singleton or persistent residual store. Reserve BEFORE I/O;
    // canAdmit is only a query. No mutable lease escapes this manager.
    // Single-threaded use only; UUID is routing identity, not authentication.
    class CredentialLeaseManager final
    {
    public:
        CredentialLeaseManager();
        CredentialLeaseManager(const CredentialLeaseManager&) = delete;
        CredentialLeaseManager& operator=(const CredentialLeaseManager&) = delete;
        CredentialLeaseManager(CredentialLeaseManager&&) = delete;
        CredentialLeaseManager& operator=(CredentialLeaseManager&&) = delete;
        bool canAdmit() const;
        // Legacy protocol-only admission; real preparation must use reserve.
        std::optional<Handle> admitPrepared(Token token);
        std::optional<Handle> reserve(Token token);
        bool prepared(Handle handle, Token token);
        bool preparationFailed(Handle handle, Token token, PreparationFailure outcome);
        std::optional<LeaseSnapshot> snapshot() const;
        bool borrow(Handle handle, Token token);
        bool settle(Handle handle, Quiescence evidence, Disposition disposition);
        // Explicitly relinquish retention, not an idle GC poll.
        bool requestCleanup(Handle handle, Token token);
        // Return input acceptance; false removal result stays CleanupPending.
        bool cleanupResult(Handle handle, Token token, bool allOwnedResourcesGone);
        bool quarantine(Handle handle, Token token, IsolationReason reason);
    private:
        bool matches(Handle handle) const;
        const QUuid m_id;
        quint64 m_generation = 0;
        std::unique_ptr<CredentialLease> m_lease;
        bool m_preparing = false;
        bool m_quiescenceUnknown = false;
        bool m_ownershipUnknown = false;
    };
}
