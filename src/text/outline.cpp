#include "text/outline.hpp"

#include <QRegularExpression>

#include <optional>
#include <utility>

namespace peertype::text {
namespace {

const QRegularExpression
    headingPattern(QStringLiteral("^\\s*(=+)\\s+(.*?)\\s*(<[\\w:.-]+>)?\\s*$"));
// #heading(level: 2, ...)[Title] or #heading[Title], on one line.
const QRegularExpression
    headingCallPattern(QStringLiteral("^\\s*#heading\\s*(?:\\(([^)]*)\\))?\\s*\\[(.*)\\]"));
const QRegularExpression levelPattern(QStringLiteral("level\\s*:\\s*(\\d+)"));
// A call with no text in it, such as #h(0.8em) between a heading's number and its words.
const QRegularExpression spacingCallPattern(QStringLiteral("#\\w+\\([^()\\[\\]]*\\)"));
const QRegularExpression figurePattern(QStringLiteral("#figure\\s*\\("));
const QRegularExpression captionPattern(QStringLiteral("caption\\s*:\\s*\\[([^\\]]*)\\]"));
const QRegularExpression labelPattern(QStringLiteral("<([\\w:.-]+)>"));

void addLabels(std::vector<OutlineEntry> &entries, const QString &path, const QString &line,
               qsizetype position, int number) {
    auto matches = labelPattern.globalMatch(line);
    while (matches.hasNext()) {
        const auto match = matches.next();
        // A label passed to a function (#link(<x>), #ref(<x>), query(<x>)) uses one; only one
        // after content defines one.
        const QString before = line.left(match.capturedStart()).trimmed();
        if (before.endsWith(QLatin1Char('(')) || before.endsWith(QLatin1Char(',')) ||
            before.endsWith(QLatin1Char(':')))
            continue;
        entries.push_back(
            {OutlineEntry::Kind::Label, path, position, number, 0, match.captured(1)});
    }
}

// A heading written as a call: its level (1 unless given) and its text as read.
std::optional<std::pair<int, QString>> headingCall(const QString &line) {
    const auto call = headingCallPattern.match(line);
    if (!call.hasMatch())
        return std::nullopt;
    const auto level = levelPattern.match(call.captured(1));
    QString text = call.captured(2);
    text.replace(spacingCallPattern, QStringLiteral(" "));
    return std::pair(level.hasMatch() ? level.captured(1).toInt() : 1, text.simplified());
}

QString figureText(const QString &line) {
    const auto caption = captionPattern.match(line);
    return caption.hasMatch() ? caption.captured(1).trimmed() : QStringLiteral("Figure");
}

} // namespace

std::vector<OutlineEntry> outlineOf(const QString &path, const QString &text) {
    std::vector<OutlineEntry> entries;
    bool inRaw = false;
    qsizetype position = 0;
    int number = 0;
    for (const QString &line : text.split(QLatin1Char('\n'))) {
        ++number;
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QStringLiteral("```")))
            inRaw = !inRaw;
        else if (!inRaw && !trimmed.startsWith(QStringLiteral("//"))) {
            const auto heading = headingPattern.match(line);
            const auto call = heading.hasMatch() ? std::nullopt : headingCall(line);
            if (heading.hasMatch())
                entries.push_back({OutlineEntry::Kind::Heading, path, position, number,
                                   static_cast<int>(heading.captured(1).size()),
                                   heading.captured(2)});
            else if (call)
                entries.push_back({OutlineEntry::Kind::Heading, path, position, number, call->first,
                                   call->second});
            else if (figurePattern.match(line).hasMatch())
                entries.push_back(
                    {OutlineEntry::Kind::Figure, path, position, number, 0, figureText(line)});
            addLabels(entries, path, line, position, number);
        }
        position += line.size() + 1;
    }
    return entries;
}

std::vector<OutlineEntry> outlineOf(const std::map<QString, QString> &texts,
                                    const QString &mainFile) {
    std::vector<OutlineEntry> entries;
    if (const auto main = texts.find(mainFile); main != texts.end())
        entries = outlineOf(main->first, main->second);
    for (const auto &[path, text] : texts) {
        if (path == mainFile || !path.endsWith(QStringLiteral(".typ")))
            continue;
        const auto more = outlineOf(path, text);
        entries.insert(entries.end(), more.begin(), more.end());
    }
    return entries;
}

int sectionAt(const std::vector<OutlineEntry> &entries, const QString &path, qsizetype position) {
    int found = -1;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const OutlineEntry &entry = entries[i];
        if (entry.path == path && entry.kind == OutlineEntry::Kind::Heading &&
            entry.position <= position)
            found = static_cast<int>(i);
    }
    return found;
}

namespace {

constexpr qsizetype previewLead = 8;

SearchHit hitAt(const QString &path, const QString &text, qsizetype at, qsizetype lineStart) {
    qsizetype lineEnd = text.indexOf(QLatin1Char('\n'), at);
    if (lineEnd < 0)
        lineEnd = text.size();
    const int line =
        static_cast<int>(QStringView(text).left(lineStart).count(QLatin1Char('\n'))) + 1;
    QString preview = text.mid(lineStart, lineEnd - lineStart);
    qsizetype matchStart = at - lineStart;
    const qsizetype indent = preview.size() - QStringView(preview).trimmed().size() > 0
                                 ? preview.indexOf(QStringView(preview).trimmed())
                                 : 0;
    if (matchStart - indent > previewLead) {
        const qsizetype cut = matchStart - previewLead;
        preview = QStringLiteral("…") + preview.mid(cut);
        matchStart = previewLead + 1;
    } else {
        preview = preview.mid(indent);
        matchStart -= indent;
    }
    return {path, at, line, preview, matchStart};
}

} // namespace

namespace {

// The lines of one text matching query, added to hits up to limit.
void searchText(const QString &path, const QString &text, const QString &query, int limit,
                std::vector<SearchHit> &hits) {
    qsizetype lastLine = -1;
    for (qsizetype at = text.indexOf(query, 0, Qt::CaseInsensitive);
         at >= 0 && static_cast<int>(hits.size()) < limit;
         at = text.indexOf(query, at + query.size(), Qt::CaseInsensitive)) {
        const qsizetype lineStart = at == 0 ? 0 : text.lastIndexOf(QLatin1Char('\n'), at - 1) + 1;
        if (lineStart == lastLine)
            continue; // one hit per line
        lastLine = lineStart;
        hits.push_back(hitAt(path, text, at, lineStart));
    }
}

} // namespace

std::vector<SearchHit> search(const std::map<QString, QString> &texts, const QString &query,
                              int limit, const QString &first) {
    std::vector<SearchHit> hits;
    if (query.trimmed().isEmpty())
        return hits;
    if (const auto current = texts.find(first); current != texts.end())
        searchText(current->first, current->second, query, limit, hits);
    for (const auto &[path, text] : texts)
        if (path != first)
            searchText(path, text, query, limit, hits);
    return hits;
}

} // namespace peertype::text
