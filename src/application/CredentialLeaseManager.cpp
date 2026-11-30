#include "CredentialLeaseManager.h"
#include <limits>

namespace CredentialLeases
{
    CredentialLeaseManager::CredentialLeaseManager() : m_id(QUuid::createUuid()) {}
    bool CredentialLeaseManager::canAdmit() const
    {
        return m_generation != std::numeric_limits<quint64>::max() &&
            (!m_lease || m_lease->state() == State::Released);
    }
    std::optional<Handle> CredentialLeaseManager::admitPrepared(Token token)
    {
        if (!canAdmit()) return std::nullopt;
        // Validate/allocate before replacing the released record or generation.
        auto lease = std::make_unique<CredentialLease>(token);
        m_lease = std::move(lease);
        ++m_generation;
        m_quiescenceUnknown = m_ownershipUnknown = false;
        return Handle{m_id, m_generation};
    }
    std::optional<Handle> CredentialLeaseManager::reserve(Token token)
    {
        const auto handle = admitPrepared(token);
        if (handle) m_preparing = true;
        return handle;
    }
    bool CredentialLeaseManager::prepared(Handle handle, Token token)
    {
        if (!matches(handle) || !m_preparing || m_lease->token() != token) return false;
        m_preparing = false;
        return true;
    }
    bool CredentialLeaseManager::preparationFailed(Handle handle, Token token, PreparationFailure outcome)
    {
        if (!matches(handle) || !m_preparing || m_lease->token() != token) return false;
        if (outcome != PreparationFailure::NoResourcesRemain && outcome != PreparationFailure::OwnedResourcesRemain &&
            outcome != PreparationFailure::OwnershipUnknown) return false;
        m_preparing = false;
        if (outcome == PreparationFailure::OwnershipUnknown)
        {
            m_ownershipUnknown = true;
            return m_lease->quarantine(token);
        }
        m_lease->requestCleanup(token);
        if (outcome == PreparationFailure::NoResourcesRemain) m_lease->cleanupResult(token, true);
        return true;
    }
    bool CredentialLeaseManager::matches(Handle handle) const
    {
        return m_lease && handle.manager == m_id && handle.generation == m_generation;
    }
    std::optional<LeaseSnapshot> CredentialLeaseManager::snapshot() const
    {
        if (!m_lease) return std::nullopt;
        return LeaseSnapshot{{m_id, m_generation}, m_lease->token(), m_lease->state(),
            m_quiescenceUnknown, m_ownershipUnknown, m_preparing};
    }
    bool CredentialLeaseManager::borrow(Handle handle, Token token)
    { return matches(handle) && !m_preparing && m_lease->borrow(token); }
    bool CredentialLeaseManager::settle(Handle handle, Quiescence evidence, Disposition disposition)
    { return matches(handle) && !m_preparing && m_lease->settle(evidence, disposition); }
    bool CredentialLeaseManager::requestCleanup(Handle handle, Token token)
    { return matches(handle) && !m_preparing && m_lease->requestCleanup(token); }
    bool CredentialLeaseManager::cleanupResult(Handle handle, Token token, bool allOwnedResourcesGone)
    { return matches(handle) && !m_preparing && m_lease->cleanupResult(token, allOwnedResourcesGone); }
    bool CredentialLeaseManager::quarantine(Handle handle, Token token, IsolationReason reason)
    {
        if (reason != IsolationReason::QuiescenceUnknown && reason != IsolationReason::OwnershipUnknown)
            return false;
        if (!matches(handle) || !m_lease->quarantine(token)) return false;
        m_preparing = false; // Quarantine ends preparation; cannot later commit it.
        if (reason == IsolationReason::QuiescenceUnknown) m_quiescenceUnknown = true;
        else m_ownershipUnknown = true;
        return true;
    }
}
