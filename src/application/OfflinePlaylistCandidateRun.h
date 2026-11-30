#pragma once

#include "PlaylistCandidatePreview.h"

namespace OfflinePlaylistCandidateRun
{
    enum class State { Waiting, Running, Completed, Stopped, NotDispatched };

    // In-memory consumer only. No process, queue, file or network dependency.
    class Run final
    {
    public:
        explicit Run(QList<PlaylistCandidatePreview::Candidate> candidates)
            : m_candidates(std::move(candidates)), m_states(m_candidates.size(), State::Waiting) {}

        const auto& candidates() const { return m_candidates; }
        const auto& states() const { return m_states; }
        bool running() const { return m_active >= 0; }

        bool start()
        {
            if (m_started || m_candidates.isEmpty()) return false;
            m_started = true;
            m_active = 0;
            m_states[0] = State::Running;
            return true;
        }

        void completeCurrent()
        {
            if (!running()) return;
            m_states[m_active] = State::Completed;
            if (++m_active == m_states.size()) m_active = -1;
            else m_states[m_active] = State::Running;
        }

        void stop()
        {
            if (!running()) return;
            m_states[m_active] = State::Stopped;
            for (auto i = m_active + 1; i < m_states.size(); ++i) m_states[i] = State::NotDispatched;
            m_active = -1;
        }

    private:
        const QList<PlaylistCandidatePreview::Candidate> m_candidates;
        QList<State> m_states;
        qsizetype m_active = -1;
        bool m_started = false;
    };
}
