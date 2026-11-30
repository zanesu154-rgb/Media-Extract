#include "DownloadRequest.h"

#include <utility>

namespace DownloadRequests
{
    DownloadRequest::DownloadRequest(
        QString url, CommonOptions options, FormatSelection selection)
        : m_url(std::move(url)), m_options(std::move(options)),
          m_selection(std::move(selection))
    {
        // Detach even borrowed QString::fromRawData storage. A snapshot must
        // not depend on an external buffer's later mutation or lifetime.
        m_url.detach();
        m_options.outputDirectory.detach();
        m_options.container.detach();
        m_options.subtitleLanguages.detach();
        m_options.cookieBrowser.detach();
        if (auto* exact = std::get_if<ExactSelection>(&m_selection))
        {
            exact->sourceUrl.detach();
            exact->formatId.detach();
            exact->audioFormatId.detach();
        }
        else
        {
            std::get<AutomaticSelection>(m_selection).expression.detach();
        }
    }

    std::optional<DownloadRequest> DownloadRequest::create(
        QString url, CommonOptions options, FormatSelection selection)
    {
        if (url.trimmed().isEmpty())
            return std::nullopt;

        if (const auto* exact = std::get_if<ExactSelection>(&selection))
        {
            if (exact->sourceUrl != url ||
                (exact->formatId.trimmed().isEmpty() &&
                 exact->audioFormatId.trimmed().isEmpty()))
            {
                return std::nullopt;
            }
        }
        else if (std::get<AutomaticSelection>(selection).expression.trimmed().isEmpty())
        {
            return std::nullopt;
        }

        // Preserve input values verbatim. Existing callers own trimming and
        // validation; don't silently normalize URLs, IDs, languages or rules.
        return DownloadRequest(std::move(url), std::move(options), std::move(selection));
    }

    QString DownloadRequest::url() const { return m_url; }
    CommonOptions DownloadRequest::options() const { return m_options; }
    FormatSelection DownloadRequest::selection() const { return m_selection; }
}
