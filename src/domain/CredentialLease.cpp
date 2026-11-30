#include "CredentialLease.h"
#include <limits>
#include <stdexcept>

namespace CredentialLeases
{
    CredentialLease::CredentialLease(Token first) : m_token(first)
    {
        if (first.session.isNull() || first.attempt.item.value == 0 || first.attempt.attempt.value == 0)
            throw std::invalid_argument("Invalid credential lease identity");
    }
    bool CredentialLease::borrow(const Token& token)
    {
        if (m_state == State::Ready && token == m_token)
        {
            m_state = State::InUse;
            return true;
        }
        if (m_state == State::RetainedForDecision && token.session == m_token.session &&
            token.attempt.item == m_token.attempt.item &&
            m_token.attempt.attempt.value != std::numeric_limits<quint64>::max() &&
            token.attempt.attempt.value == m_token.attempt.attempt.value + 1)
        {
            m_token = token;
            m_state = State::InUse;
            return true;
        }
        return false;
    }
    bool CredentialLease::settle(const Quiescence& evidence, Disposition disposition)
    {
        if (evidence.token != m_token || m_state != State::InUse)
            return false;
        switch (disposition)
        {
        case Disposition::RetainForDecision: m_state = State::RetainedForDecision; return true;
        case Disposition::Release: m_state = State::CleanupPending; return true;
        default: return false;
        }
    }
    bool CredentialLease::requestCleanup(const Token& token)
    {
        if (token != m_token) return false;
        if (m_state == State::CleanupPending || m_state == State::Released) return true;
        if (m_state != State::Ready && m_state != State::RetainedForDecision) return false;
        m_state = State::CleanupPending;
        return true;
    }
    bool CredentialLease::cleanupResult(const Token& token, bool allOwnedResourcesGone)
    {
        if (token != m_token) return false;
        if (m_state == State::Released) return allOwnedResourcesGone;
        if (m_state != State::CleanupPending) return false;
        if (allOwnedResourcesGone) m_state = State::Released;
        return true; // false evidence means recorded failure, remain blocked.
    }
    bool CredentialLease::quarantine(const Token& token)
    {
        if (token != m_token || m_state == State::Released) return false;
        m_state = State::Quarantined;
        return true;
    }
}
