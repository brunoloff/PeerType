#include "text/conflicts.hpp"

namespace peertype::text {
namespace {

// The line starting at position (without its newline), and where the next one starts.
struct Line {
    QStringView text;
    qsizetype next;
};

Line lineAt(const QString &text, qsizetype position) {
    qsizetype end = text.indexOf(QLatin1Char('\n'), position);
    const qsizetype next = end < 0 ? text.size() : end + 1;
    if (end < 0)
        end = text.size();
    return {QStringView(text).mid(position, end - position), next};
}

QString labelOf(QStringView marker) { return marker.mid(7).trimmed().toString(); }

} // namespace

std::vector<Conflict> findConflicts(const QString &text) {
    std::vector<Conflict> conflicts;
    enum class State { Outside, Ours, Theirs } state = State::Outside;
    Conflict current;
    int lineNumber = 0;
    for (qsizetype position = 0; position < text.size();) {
        const Line line = lineAt(text, position);
        ++lineNumber;
        if (state == State::Outside && line.text.startsWith(QStringLiteral("<<<<<<<"))) {
            current = {position, 0, labelOf(line.text), {}, {}, {}, lineNumber};
            state = State::Ours;
        } else if (state == State::Ours && line.text == QStringLiteral("=======")) {
            state = State::Theirs;
        } else if (state == State::Theirs && line.text.startsWith(QStringLiteral(">>>>>>>"))) {
            current.theirsLabel = labelOf(line.text);
            current.end = line.next;
            conflicts.push_back(current);
            state = State::Outside;
        } else if (state == State::Ours) {
            current.ours += text.mid(position, line.next - position);
        } else if (state == State::Theirs) {
            current.theirs += text.mid(position, line.next - position);
        }
        position = line.next;
    }
    return conflicts;
}

QString resolved(const Conflict &conflict, Resolution resolution) {
    switch (resolution) {
    case Resolution::Ours:
        return conflict.ours;
    case Resolution::Theirs:
        return conflict.theirs;
    case Resolution::Both:
        return conflict.ours + conflict.theirs;
    }
    return conflict.ours;
}

} // namespace peertype::text
