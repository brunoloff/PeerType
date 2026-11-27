#include "text/bibtex.hpp"

#include <QRegularExpression>

namespace peertype::text {
namespace {

const QRegularExpression entryStart(QStringLiteral("@(\\w+)\\s*[{(]\\s*([^,\\s]+)\\s*,"));
const QRegularExpression fieldName(QStringLiteral("\\G[\\s,]*([A-Za-z][\\w-]*)\\s*=\\s*"));

// Where the brace (or parenthesis) opened just before `from` closes, or the text's end.
qsizetype closingOf(const QString &text, qsizetype from) {
    int depth = 1;
    for (qsizetype i = from; i < text.size(); ++i) {
        const QChar c = text[i];
        if (c == QLatin1Char('{') || c == QLatin1Char('('))
            ++depth;
        else if ((c == QLatin1Char('}') || c == QLatin1Char(')')) && --depth == 0)
            return i;
    }
    return text.size();
}

// A field's value starting at `at`: braced, quoted or bare; `at` moves past it.
QString valueAt(const QString &body, qsizetype &at) {
    if (at >= body.size())
        return {};
    qsizetype end = at;
    if (body[at] == QLatin1Char('{')) {
        end = closingOf(body, at + 1);
        const QString value = body.mid(at + 1, end - at - 1);
        at = end + 1;
        return value;
    }
    if (body[at] == QLatin1Char('"')) {
        end = body.indexOf(QLatin1Char('"'), at + 1);
        end = end < 0 ? body.size() : end;
        const QString value = body.mid(at + 1, end - at - 1);
        at = end + 1;
        return value;
    }
    while (end < body.size() && body[end] != QLatin1Char(','))
        ++end;
    const QString value = body.mid(at, end - at).trimmed();
    at = end;
    return value;
}

// A value as plain text: no braces, one space between words.
QString plain(QString value) {
    value.remove(QLatin1Char('{')).remove(QLatin1Char('}'));
    return value.simplified();
}

void readFields(const QString &body, BibEntry &entry) {
    qsizetype at = 0;
    for (auto name = fieldName.match(body, at); name.hasMatch(); name = fieldName.match(body, at)) {
        at = name.capturedEnd();
        const QString field = name.captured(1).toLower();
        const QString value = plain(valueAt(body, at));
        if (field == QStringLiteral("title"))
            entry.title = value;
        else if (field == QStringLiteral("author"))
            entry.author = value;
        else if (field == QStringLiteral("year"))
            entry.year = value;
    }
}

} // namespace

std::vector<BibEntry> bibEntries(const QString &text) {
    static const QStringList skipped{QStringLiteral("string"), QStringLiteral("preamble"),
                                     QStringLiteral("comment")};
    std::vector<BibEntry> entries;
    qsizetype at = 0;
    for (auto start = entryStart.match(text, at); start.hasMatch();
         start = entryStart.match(text, at)) {
        const qsizetype end = closingOf(text, start.capturedEnd());
        at = end;
        const QString type = start.captured(1).toLower();
        if (skipped.contains(type))
            continue;
        BibEntry entry{start.captured(2), type, {}, {}, {}};
        readFields(text.mid(start.capturedEnd(), end - start.capturedEnd()), entry);
        entries.push_back(entry);
    }
    return entries;
}

} // namespace peertype::text
