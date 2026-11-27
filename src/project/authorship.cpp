#include "project/authorship.hpp"

#include <QCryptographicHash>

#include <algorithm>

namespace peertype::project {

int personColor(const QString &name, const QString &email) {
    const QString key = (email.isEmpty() ? name : email).trimmed().toLower();
    const QByteArray hash = QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256);
    return static_cast<unsigned char>(hash[0]) % 8;
}

int Authorship::person(const Person &who) {
    const auto found = std::find(people_.begin(), people_.end(), who);
    if (found != people_.end())
        return static_cast<int>(found - people_.begin());
    people_.push_back(who);
    return static_cast<int>(people_.size()) - 1;
}

void Authorship::reset(const QString &path, const QString &text,
                       const std::vector<int> &linePeople) {
    std::vector<Mark> &marks = files_[path];
    marks.assign(static_cast<std::size_t>(text.size()), {});
    std::size_t line = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        marks[static_cast<std::size_t>(i)].person =
            line < linePeople.size() ? linePeople[line] : -1;
        if (text[i] == QLatin1Char('\n'))
            ++line;
    }
}

void Authorship::apply(const doc::FileChange &change, int person) {
    if (change.kind == doc::FileChange::Kind::Removed) {
        files_.erase(change.path);
        return;
    }
    std::vector<Mark> &marks = files_[change.path];
    const Mark mark{person, next_++};
    if (change.kind == doc::FileChange::Kind::Added) {
        marks.assign(static_cast<std::size_t>(change.inserted.size()), mark);
        return;
    }
    const auto start = std::min(static_cast<std::size_t>(change.position), marks.size());
    const auto end = std::min(start + static_cast<std::size_t>(change.removed), marks.size());
    marks.erase(marks.begin() + static_cast<std::ptrdiff_t>(start),
                marks.begin() + static_cast<std::ptrdiff_t>(end));
    marks.insert(marks.begin() + static_cast<std::ptrdiff_t>(start),
                 static_cast<std::size_t>(change.inserted.size()), mark);
    // A deletion inside a line changes that line too: mark the character after it.
    if (change.inserted.isEmpty() && change.removed > 0 && start < marks.size())
        marks[start] = mark;
}

std::vector<int> Authorship::lineAuthors(const QString &path, const QString &text) const {
    std::vector<int> authors;
    const auto found = files_.find(path);
    Mark best;
    for (qsizetype i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == QLatin1Char('\n')) {
            authors.push_back(best.person);
            best = {};
            continue;
        }
        if (found == files_.end() || static_cast<std::size_t>(i) >= found->second.size())
            continue;
        const Mark &mark = found->second[static_cast<std::size_t>(i)];
        if (mark.person >= 0 && (best.person < 0 || mark.order >= best.order))
            best = mark;
    }
    if (text.endsWith(QLatin1Char('\n')))
        authors.pop_back();
    return authors;
}

} // namespace peertype::project
