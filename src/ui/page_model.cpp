#include "ui/page_model.hpp"

namespace peertype::ui {

int PageModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : static_cast<int>(pages_.size());
}

QVariant PageModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= rowCount())
        return {};
    const typst::PageInfo &page = pages_[static_cast<std::size_t>(index.row())];
    switch (role) {
    case WidthRole:
        return page.width;
    case HeightRole:
        return page.height;
    case KeyRole:
        return QString::number(page.hash, 16);
    default:
        return {};
    }
}

QHash<int, QByteArray> PageModel::roleNames() const {
    return {{WidthRole, "widthPt"}, {HeightRole, "heightPt"}, {KeyRole, "pageKey"}};
}

// Keeps rows that stay, so that views keep their delegates and scroll position.
void PageModel::setPages(const std::vector<typst::PageInfo> &pages) {
    const auto oldCount = static_cast<int>(pages_.size());
    const auto newCount = static_cast<int>(pages.size());
    if (newCount < oldCount) {
        beginRemoveRows({}, newCount, oldCount - 1);
        pages_.resize(pages.size());
        endRemoveRows();
    }
    for (int row = 0; row < std::min(oldCount, newCount); ++row) {
        const auto i = static_cast<std::size_t>(row);
        if (pages_[i].hash == pages[i].hash && pages_[i].width == pages[i].width &&
            pages_[i].height == pages[i].height)
            continue;
        pages_[i] = pages[i];
        emit dataChanged(index(row), index(row));
    }
    if (newCount > oldCount) {
        beginInsertRows({}, oldCount, newCount - 1);
        pages_.insert(pages_.end(), pages.begin() + oldCount, pages.end());
        endInsertRows();
    }
}

} // namespace peertype::ui
