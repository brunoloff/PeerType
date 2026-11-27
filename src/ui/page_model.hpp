#pragma once

#include "typst/typst_world.hpp"

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

#include <vector>

namespace peertype::ui {

// The preview's pages: their size in points and a key that changes only when the page's
// contents do, so that the preview reloads only the pages that changed.
class PageModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The workspace has one")

  public:
    enum Role { WidthRole = Qt::UserRole + 1, HeightRole, KeyRole };

    using QAbstractListModel::QAbstractListModel;

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    void setPages(const std::vector<typst::PageInfo> &pages);
    [[nodiscard]] const std::vector<typst::PageInfo> &pages() const { return pages_; }

  private:
    std::vector<typst::PageInfo> pages_;
};

} // namespace peertype::ui
