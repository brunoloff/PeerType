// Workspace: what the preview's cards need from the whole project (bibliographies, labels).
#include "text/bibtex.hpp"
#include "text/labels.hpp"
#include "ui/workspace.hpp"

namespace peertype::ui {

QVariantList Workspace::bibEntries() const {
    QVariantList entries;
    for (const auto &[path, text] : project_->doc().texts()) {
        if (!path.endsWith(QStringLiteral(".bib")))
            continue;
        for (const text::BibEntry &entry : text::bibEntries(text))
            entries.append(QVariantMap{{QStringLiteral("key"), entry.key},
                                       {QStringLiteral("type"), entry.type},
                                       {QStringLiteral("title"), entry.title},
                                       {QStringLiteral("author"), entry.author},
                                       {QStringLiteral("year"), entry.year},
                                       {QStringLiteral("path"), path}});
    }
    return entries;
}

QVariantList Workspace::renameLabel(const QString &from, const QString &to,
                                    const QString &editorPath) {
    if (!text::isLabelName(from) || !text::isLabelName(to)) {
        showMessage(
            QStringLiteral("“%1” cannot be a label: use letters, digits, - and _.").arg(to));
        return {};
    }
    QVariantList mine;
    for (const auto &[path, text] : project_->doc().texts()) {
        if (!path.endsWith(QStringLiteral(".typ")))
            continue;
        const std::vector<text::TextEdit> edits = text::labelRenames(text, from, to);
        for (auto it = edits.rbegin(); it != edits.rend(); ++it) {
            if (path == editorPath)
                mine.append(QVariantMap{{QStringLiteral("start"), static_cast<int>(it->start)},
                                        {QStringLiteral("end"), static_cast<int>(it->end)},
                                        {QStringLiteral("text"), it->text}});
            else
                project_->edit(path, it->start, it->end - it->start, it->text);
        }
    }
    return mine;
}

} // namespace peertype::ui
