#pragma once

#include <QString>
#include <QStringList>
#include <QRegularExpression>

// Shared output-boundary filter. Never pass its result back to yt-dlp.
// This is conservative redaction, not a guarantee against arbitrary secrets.
namespace LogSanitizer
{
    inline QString sanitize(QString message)
    {
        static const QRegularExpression sensitiveLine(
            R"(\b(?:cookie|cookies|set-cookie|authorization|proxy-authorization|token|access_token|refresh_token|password|secret|api[_-]?key|sessdata|bili_jct|dedeuserid)\b\s*[:=])",
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression cookieRow(
            R"(^[^\t]*\t(?:TRUE|FALSE)\t[^\t]*\t(?:TRUE|FALSE)\t[0-9]+\t)",
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression url(
            R"((?:https?|ftp|socks5h?|socks4a?)://[^\s"'<>]+)",
            QRegularExpression::CaseInsensitiveOption);

        // Redact complete lines, not just the first value of a Cookie header.
        QStringList lines = message.split('\n');
        for (QString& line : lines)
        {
            if (sensitiveLine.match(line).hasMatch() ||
                cookieRow.match(line).hasMatch())
            {
                line = QStringLiteral("[敏感凭证信息已隐藏]");
            }
            else
            {
                line.replace(url, QStringLiteral("[链接已隐藏]"));
            }
        }
        return lines.join('\n');
    }

    // Display only. Never execute this string or reconstruct process arguments from it.
    inline QString commandPreview(const QStringList& arguments)
    {
        static const QStringList flags{
            "--dump-single-json", "--no-warnings", "--no-progress", "--skip-download",
            "--no-playlist", "--ignore-config", "--no-simulate", "--abort-on-error", "--newline",
            "--progress", "--force-overwrites", "--no-overwrites", "--restrict-filenames",
            "--keep-video", "--write-subs", "--write-auto-subs", "--embed-thumbnail",
            "--embed-metadata", "--extract-audio", "--format-sort-force", "--no-plugin-dirs",
            "--no-cache-dir", "--simulate", "--no-check-formats", "--no-write-playlist-metafiles",
            "--no-clean-info-json", "--enable-file-urls"
        };
        static const QStringList valuedOptions{
            "--encoding", "--playlist-items", "--progress-template", "--print", "-P", "-o", "-f",
            "--sub-langs", "--compat-options", "--convert-thumbnails", "--cookies",
            "--cookies-from-browser", "--audio-format", "--merge-output-format", "--ffmpeg-location",
            "--format-sort", "--color", "--socket-timeout", "--use-extractors", "--proxy", "--load-info-json"
        };
        const auto safeValue = [](const QString& option, const QString& value) {
            if (option == "--encoding") return value == "utf-8";
            if (option == "--merge-output-format") return value == "mp4" || value == "mkv" || value == "webm";
            if (option == "--audio-format") return value == "best";
            if (option == "--convert-thumbnails") return value == "jpg";
            if (option == "--compat-options") return value == "no-live-chat";
            // The application constructs only 1-N here, with a UI limit of 9999.
            static const QRegularExpression playlistRange(QStringLiteral("\\A1-[1-9][0-9]{0,3}\\z"));
            return option == "--playlist-items" && playlistRange.match(value).hasMatch();
        };

        const auto hidden = QStringLiteral("[参数值已隐藏]");
        QStringList display{ QStringLiteral("yt-dlp") };
        for (qsizetype i = 0; i < arguments.size(); ++i)
        {
            const auto& argument = arguments.at(i);
            if (argument == "--")
            {
                display << argument;
                for (++i; i < arguments.size(); ++i) display << QStringLiteral("[链接已隐藏]");
                break;
            }

            const auto equals = argument.indexOf('=');
            const auto option = equals < 0 ? argument : argument.left(equals);
            if (flags.contains(option))
            {
                display << (equals < 0 ? option : option + u'=' + hidden);
                continue;
            }
            if (!valuedOptions.contains(option))
            {
                // Unknown option arity makes remaining token roles ambiguous.
                for (; i < arguments.size(); ++i) display << hidden;
                break;
            }
            if (equals >= 0)
            {
                const auto value = argument.mid(equals + 1);
                display << (option + u'=' + (safeValue(option, value) ? value : hidden));
                continue;
            }

            display << option;
            if (i + 1 == arguments.size()) break;
            const auto& value = arguments.at(++i);
            display << (safeValue(option, value) ? value : hidden);
        }
        return display.join(' ');
    }
}
