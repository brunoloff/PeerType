#pragma once

#include "project/history.hpp"
#include "project/project.hpp"
#include "project/publish.hpp"

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace peertype::ui {

// The History panel: the branch's commits grouped by push, and one commit (or a comparison
// with now) in detail. Reads git directly; refreshes when the project opens and after pushes.
class HistoryModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The workspace has one")
    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupsChanged)
    Q_PROPERTY(int filter READ filter WRITE setFilter NOTIFY groupsChanged)
    Q_PROPERTY(QString file READ file WRITE setFile NOTIFY groupsChanged)
    Q_PROPERTY(QString branch READ branch NOTIFY groupsChanged)
    Q_PROPERTY(QVariantMap selected READ selected NOTIFY selectedChanged)

  public:
    enum Filter { All = 0, ThisFile = 1, Mine = 2 };
    explicit HistoryModel(project::Project &project, QObject *parent = nullptr);

    [[nodiscard]] QVariantList groups() const { return groups_; }
    [[nodiscard]] int filter() const { return filter_; }
    void setFilter(int filter);
    [[nodiscard]] QString file() const { return file_; }
    void setFile(const QString &file);
    [[nodiscard]] QString branch() const { return branch_; }
    [[nodiscard]] QVariantMap selected() const { return selected_; }

    Q_INVOKABLE void refresh();
    // Shows a commit's changes against its first parent.
    Q_INVOKABLE void select(const QString &hash);
    // Shows what changed from a commit to the session's text now.
    Q_INVOKABLE void compareWithNow(const QString &hash);
    // Makes the session's text that of the commit, as this device's edit.
    Q_INVOKABLE void restore(const QString &hash);
    Q_INVOKABLE void clearSelection();

  signals:
    void groupsChanged();
    void selectedChanged();

  private:
    [[nodiscard]] std::optional<project::Target> target() const;
    [[nodiscard]] QVariantMap describe(const git::CommitInfo &commit) const;
    [[nodiscard]] static QVariantList describeDiffs(const std::vector<project::FileDiff> &diffs);

    project::Project &project_;
    QVariantList groups_;
    std::vector<git::CommitInfo> commits_;
    int filter_{All};
    QString file_;
    QString branch_;
    int selectRequest_{0}; // the latest selection; earlier ones' changes are dropped
    QVariantMap selected_;
};

} // namespace peertype::ui
