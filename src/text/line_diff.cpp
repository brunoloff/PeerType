#include "text/line_diff.hpp"

#include <algorithm>

namespace peertype::text {
namespace {

// The furthest-reaching paths of Myers' algorithm, one array per edit distance, so that the
// edit script can be traced back.
std::vector<std::vector<int>> furthestPaths(const QStringList &a, const QStringList &b) {
    const int n = static_cast<int>(a.size());
    const int m = static_cast<int>(b.size());
    const int offset = n + m + 1;
    std::vector<int> v(static_cast<std::size_t>(2 * offset + 1), 0);
    std::vector<std::vector<int>> trace;
    for (int d = 0; d <= n + m; ++d) {
        trace.push_back(v);
        for (int k = -d; k <= d; k += 2) {
            const auto at = [&](int diagonal) {
                return v[static_cast<std::size_t>(diagonal + offset)];
            };
            int x = (k == -d || (k != d && at(k - 1) < at(k + 1))) ? at(k + 1) : at(k - 1) + 1;
            int y = x - k;
            while (x < n && y < m && a[x] == b[y]) {
                ++x;
                ++y;
            }
            v[static_cast<std::size_t>(k + offset)] = x;
            if (x >= n && y >= m)
                return trace;
        }
    }
    return trace;
}

} // namespace

QStringList splitLines(const QString &text) {
    QStringList lines = text.split(QLatin1Char('\n'));
    if (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();
    return lines;
}

std::vector<DiffLine> diffLines(const QString &before, const QString &after) {
    const QStringList a = splitLines(before);
    const QStringList b = splitLines(after);
    const std::vector<std::vector<int>> trace = furthestPaths(a, b);
    const int offset = static_cast<int>(a.size() + b.size()) + 1;
    std::vector<DiffLine> lines;
    int x = static_cast<int>(a.size());
    int y = static_cast<int>(b.size());
    for (int d = static_cast<int>(trace.size()) - 1; d >= 0 && (x > 0 || y > 0); --d) {
        const std::vector<int> &v = trace[static_cast<std::size_t>(d)];
        const int k = x - y;
        const auto at = [&](int diagonal) {
            return v[static_cast<std::size_t>(diagonal + offset)];
        };
        const int previousK = (k == -d || (k != d && at(k - 1) < at(k + 1))) ? k + 1 : k - 1;
        const int previousX = d == 0 ? 0 : at(previousK);
        const int previousY = previousX - previousK;
        while (x > previousX && y > previousY && x > 0 && y > 0) {
            --x;
            --y;
            lines.push_back({DiffLine::Kind::Same, x + 1, y + 1, a[x]});
        }
        if (d == 0)
            break;
        if (x == previousX && y > 0)
            lines.push_back({DiffLine::Kind::Added, 0, y, b[--y]});
        else if (x > 0)
            lines.push_back({DiffLine::Kind::Removed, x, 0, a[--x]});
    }
    std::reverse(lines.begin(), lines.end());
    return lines;
}

std::vector<DiffLine> withContext(const std::vector<DiffLine> &lines, int context) {
    std::vector<bool> keep(lines.size(), false);
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].kind == DiffLine::Kind::Same)
            continue;
        const std::size_t from =
            i >= static_cast<std::size_t>(context) ? i - static_cast<std::size_t>(context) : 0;
        const std::size_t to = std::min(lines.size(), i + static_cast<std::size_t>(context) + 1);
        for (std::size_t j = from; j < to; ++j)
            keep[j] = true;
    }
    std::vector<DiffLine> kept;
    for (std::size_t i = 0; i < lines.size(); ++i)
        if (keep[i])
            kept.push_back(lines[i]);
    return kept;
}

DiffCounts countChanges(const QString &before, const QString &after) {
    DiffCounts counts;
    for (const DiffLine &line : diffLines(before, after)) {
        counts.added += line.kind == DiffLine::Kind::Added ? 1 : 0;
        counts.removed += line.kind == DiffLine::Kind::Removed ? 1 : 0;
    }
    return counts;
}

} // namespace peertype::text
