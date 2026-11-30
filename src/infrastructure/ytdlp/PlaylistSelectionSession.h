#pragma once

#include "../../domain/FormatSelectionPolicy.h"
#include <QSet>
#include <QStringList>
#include <QUuid>
#include <optional>

namespace YtDlpAdapter
{
    // Offline session model for a single flat playlist, beginning at position 1.
    // The caller owns the process, scopes callbacks to its attempt and drains stdout before exit.
    class PlaylistSelectionSession final
    {
    public:
        enum class State { AwaitingCandidates, Choosing, AwaitingConfirmation, Succeeded, Failed };
        struct Item
        {
            QString playlistId;
            int position;
            QString videoId;
            bool operator==(const Item&) const = default;
        };
        struct Prompt
        {
            QUuid attempt;
            Item item;
            bool operator==(const Prompt&) const = default;
        };

        explicit PlaylistSelectionSession(const QUuid& attempt, bool allowStandalone = false)
            : m_attempt(attempt), m_allowStandalone(allowStandalone)
        {
            if (attempt.isNull()) fail();
        }
        State state() const { return m_state; }
        int confirmedCount() const { return m_confirmed; }
        bool confirmedStandalone() const { return m_confirmed == 1 && m_playlistId.isEmpty(); }

        std::optional<Prompt> candidates(const QUuid& attempt, const Item& item, const QStringList& ids)
        {
            if (!active(attempt)) return {};
            const bool standalone = item.playlistId.isEmpty();
            if (m_state != State::AwaitingCandidates ||
                (standalone ? (!m_allowStandalone || m_confirmed != 0) : item.playlistId.trimmed().isEmpty()) ||
                (m_confirmed > 0 && m_playlistId.isEmpty()) ||
                item.videoId.trimmed().isEmpty() || item.position <= 0 || item.position - 1 != m_confirmed ||
                (!m_playlistId.isEmpty() && item.playlistId != m_playlistId) || ids.isEmpty() || ids.size() > 4096)
            {
                fail();
                return {};
            }
            for (const auto& id : ids)
            {
                if (id.size() > 128 || !FormatSelectionPolicy::isLiteralFormatId(id) || m_ids.contains(id))
                {
                    fail();
                    return {};
                }
                m_ids.insert(id);
            }
            m_playlistId = item.playlistId;
            m_prompt = Prompt{attempt, item};
            m_state = State::Choosing;
            return m_prompt;
        }

        // Return one exact selector line, never a default or a previous answer.
        std::optional<QString> answer(const Prompt& prompt, const QStringList& ids)
        {
            if (!active(prompt.attempt) || m_state != State::Choosing || m_prompt != prompt) return {};
            if (ids.isEmpty() || ids.size() > 2 || (ids.size() == 2 && ids.first() == ids.last()))
            {
                fail();
                return {};
            }
            QStringList filters;
            for (auto id : ids)
            {
                if (!m_ids.contains(id))
                {
                    fail();
                    return {};
                }
                id.replace(QStringLiteral("."), QStringLiteral("\\."));
                filters.append(QStringLiteral("all[format_id~='^%1$']").arg(id));
            }
            m_expected = ids.join(u'+');
            m_state = State::AwaitingConfirmation;
            return filters.join(u'+') + u'\n';
        }

        bool confirm(const QUuid& attempt, const Item& item, const QString& formatId)
        {
            if (!active(attempt)) return false;
            if (m_state != State::AwaitingConfirmation || m_prompt != Prompt{attempt, item} || formatId != m_expected)
            {
                fail();
                return false;
            }
            ++m_confirmed;
            clearPending();
            m_state = State::AwaitingCandidates;
            return true;
        }

        void transportFailed(const QUuid& attempt) { if (active(attempt)) fail(); }

        // This is protocol success only. A caller must still handle media/file lifecycle.
        void finish(const QUuid& attempt, bool normalExit, int exitCode)
        {
            if (!active(attempt)) return;
            if (normalExit && exitCode == 0 && m_state == State::AwaitingCandidates && m_confirmed > 0)
                m_state = State::Succeeded;
            else
                fail();
        }

    private:
        bool active(const QUuid& attempt) const
        {
            return attempt == m_attempt && m_state != State::Failed && m_state != State::Succeeded;
        }
        void clearPending() { m_ids.clear(); m_expected.clear(); m_prompt.reset(); }
        void fail() { clearPending(); m_state = State::Failed; }

        QUuid m_attempt;
        bool m_allowStandalone = false;
        State m_state = State::AwaitingCandidates;
        QString m_playlistId;
        int m_confirmed = 0;
        std::optional<Prompt> m_prompt;
        QSet<QString> m_ids;
        QString m_expected;
    };
}
