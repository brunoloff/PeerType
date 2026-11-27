#include "text/labels.hpp"

#include <QRegularExpression>

namespace peertype::text {
namespace {

bool labelChar(QChar c) {
    return c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('-') ||
           c == QLatin1Char('.') || c == QLatin1Char(':');
}

// Whether the reference `@name` ending at `end` ends there: what follows is not part of a
// longer name (a `.` or `:` ends a sentence unless a name character follows it).
bool endsAt(const QString &text, qsizetype end) {
    if (end >= text.size() || !labelChar(text[end]))
        return true;
    const QChar c = text[end];
    const bool punctuation = c == QLatin1Char('.') || c == QLatin1Char(':');
    return punctuation && (end + 1 >= text.size() || !labelChar(text[end + 1]));
}

} // namespace

bool isLabelName(const QString &name) {
    static const QRegularExpression pattern(QStringLiteral("^[\\w-]([\\w.:-]*[\\w-])?$"),
                                            QRegularExpression::UseUnicodePropertiesOption);
    return pattern.match(name).hasMatch();
}

std::vector<TextEdit> labelRenames(const QString &text, const QString &from, const QString &to) {
    std::vector<TextEdit> edits;
    if (!isLabelName(from) || !isLabelName(to))
        return edits;
    const QString label = QLatin1Char('<') + from + QLatin1Char('>');
    const QString reference = QLatin1Char('@') + from;
    for (qsizetype at = 0; at < text.size();) {
        const qsizetype nextLabel = text.indexOf(label, at);
        const qsizetype nextReference = text.indexOf(reference, at);
        if (nextLabel < 0 && nextReference < 0)
            break;
        const bool isLabel = nextReference < 0 || (nextLabel >= 0 && nextLabel < nextReference);
        const qsizetype found = isLabel ? nextLabel : nextReference;
        const qsizetype length = isLabel ? label.size() : reference.size();
        at = found + length;
        const bool email = !isLabel && found > 0 && labelChar(text[found - 1]);
        if (isLabel)
            edits.push_back({found + 1, found + 1 + from.size(), to});
        else if (!email && endsAt(text, at))
            edits.push_back({found + 1, at, to});
    }
    return edits;
}

} // namespace peertype::text
