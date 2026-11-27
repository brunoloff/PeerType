#include "ui/page_carets.hpp"

#include <algorithm>
#include <cstdlib>

namespace peertype::ui {

PageCarets::PageCarets(session::LiveSession &session, QObject *parent)
    : QObject(parent), session_(session) {
    // A keystroke moves the cursor and both ends of the selection one after the other, and a
    // compile may land in the same turn: placing them all once is enough.
    refreshTimer_.setSingleShot(true);
    refreshTimer_.setInterval(0);
    connect(&refreshTimer_, &QTimer::timeout, this, &PageCarets::refresh);
    connect(&session_, &session::LiveSession::cursorsChanged, this, &PageCarets::refreshSoon);
}

void PageCarets::refreshSoon() { refreshTimer_.start(); }

void PageCarets::setCursor(const QString &path, int position, int anchor) {
    session_.setCursor(path, position, anchor);
    if (path == mine_.path && position == mine_.position && anchor == mine_.anchor)
        return;
    mine_ = {path, position, anchor};
    refreshSoon();
}

QVariantMap PageCarets::positionAt(int page, double x, double y) const {
    if (!result_ || page < 0)
        return {};
    const auto found = result_->positionAt(static_cast<std::size_t>(page), x, y);
    if (!found)
        return {};
    return {{QStringLiteral("path"), found->path},
            {QStringLiteral("position"), static_cast<int>(found->position)},
            {QStringLiteral("exact"), found->exact}};
}

QVariantMap PageCarets::caretAt(const QString &path, int position) const {
    return caretNear(path, position, -1);
}

QVariantMap PageCarets::caretNear(const QString &path, int position, int nearPage) const {
    if (!result_ || position < 0)
        return {};
    const std::vector<typst::Caret> found = result_->carets(path, position);
    if (found.empty())
        return {};
    const auto distance = [nearPage](const typst::Caret &c) {
        return nearPage < 0 ? 0 : std::abs(static_cast<int>(c.page) - nearPage);
    };
    const typst::Caret &caret =
        *std::min_element(found.begin(), found.end(), [&distance](const auto &a, const auto &b) {
            return distance(a) < distance(b);
        });
    return {{QStringLiteral("page"), static_cast<int>(caret.page)},
            {QStringLiteral("x"), caret.x},
            {QStringLiteral("top"), caret.top},
            {QStringLiteral("height"), caret.height},
            {QStringLiteral("exact"), caret.exact}};
}

double PageCarets::pageHeight(int page) const {
    if (!result_ || page < 0 || static_cast<std::size_t>(page) >= result_->pages().size())
        return 0;
    return result_->pages()[static_cast<std::size_t>(page)].height;
}

QVariantMap PageCarets::equationAt(const QString &path, int position) const {
    if (!result_)
        return {};
    const auto found = result_->equationAt(path, position);
    if (!found)
        return {};
    return {{QStringLiteral("start"), static_cast<int>(found->start)},
            {QStringLiteral("end"), static_cast<int>(found->end)},
            {QStringLiteral("block"), found->block}};
}

QVariantMap PageCarets::linkAt(const QString &path, int position) const {
    if (!result_)
        return {};
    const auto found = result_->linkAt(path, position);
    if (!found)
        return {};
    QVariantMap link{{QStringLiteral("start"), static_cast<int>(found->start)},
                     {QStringLiteral("end"), static_cast<int>(found->end)},
                     {QStringLiteral("targetStart"), static_cast<int>(found->targetStart)},
                     {QStringLiteral("targetEnd"), static_cast<int>(found->targetEnd)}};
    if (found->body) {
        link.insert(QStringLiteral("bodyStart"), static_cast<int>(found->body->first));
        link.insert(QStringLiteral("bodyEnd"), static_cast<int>(found->body->second));
    }
    return link;
}

QVariantMap PageCarets::labelPlace(const QString &name) const {
    if (!result_)
        return {};
    const auto found = result_->labelPlace(name);
    if (!found)
        return {};
    return {{QStringLiteral("path"), found->path},
            {QStringLiteral("position"), static_cast<int>(found->position)}};
}

QVariantList PageCarets::areasOf(const QString &path, int from, int to) const {
    QVariantList areas;
    if (!result_)
        return areas;
    for (const typst::Area &area : result_->selection(path, from, to))
        areas.append(QVariantMap{{QStringLiteral("page"), static_cast<int>(area.page)},
                                 {QStringLiteral("x"), area.x},
                                 {QStringLiteral("y"), area.y},
                                 {QStringLiteral("width"), area.width},
                                 {QStringLiteral("height"), area.height}});
    return areas;
}

void PageCarets::setResult(std::shared_ptr<typst::Result> result) {
    result_ = std::move(result);
    refreshSoon();
}

void PageCarets::setMyName(const QString &name) {
    if (myName_ == name)
        return;
    myName_ = name;
    refreshSoon();
}

void PageCarets::refresh() {
    QVariantList carets;
    QVariantList selections;
    if (result_) {
        place(mine_,
              {{QStringLiteral("mine"), true},
               {QStringLiteral("name"), myName_},
               {QStringLiteral("color"), session_.myColor()}},
              carets, selections);
        for (const QVariant &entry : session_.cursors()) {
            const QVariantMap cursor = entry.toMap();
            place({cursor.value(QStringLiteral("path")).toString(),
                   cursor.value(QStringLiteral("position")).toInt(),
                   cursor.value(QStringLiteral("anchor")).toInt()},
                  {{QStringLiteral("mine"), false},
                   {QStringLiteral("name"), cursor.value(QStringLiteral("name"))},
                   {QStringLiteral("color"), cursor.value(QStringLiteral("color"))}},
                  carets, selections);
        }
    }
    if (carets == carets_ && selections == selections_)
        return;
    carets_ = carets;
    selections_ = selections;
    emit caretsChanged();
}

void PageCarets::place(const Cursor &cursor, const QVariantMap &who, QVariantList &carets,
                       QVariantList &selections) const {
    if (cursor.path.isEmpty() || cursor.position < 0)
        return;
    for (const typst::Caret &caret : result_->carets(cursor.path, cursor.position)) {
        QVariantMap entry = who;
        entry.insert(QStringLiteral("page"), static_cast<int>(caret.page));
        entry.insert(QStringLiteral("x"), caret.x);
        entry.insert(QStringLiteral("top"), caret.top);
        entry.insert(QStringLiteral("height"), caret.height);
        entry.insert(QStringLiteral("exact"), caret.exact);
        carets.append(entry);
    }
    const int from = std::min(cursor.position, cursor.anchor);
    const int to = std::max(cursor.position, cursor.anchor);
    for (const typst::Area &area : result_->selection(cursor.path, from, to)) {
        QVariantMap entry{{QStringLiteral("mine"), who.value(QStringLiteral("mine"))},
                          {QStringLiteral("color"), who.value(QStringLiteral("color"))}};
        entry.insert(QStringLiteral("page"), static_cast<int>(area.page));
        entry.insert(QStringLiteral("x"), area.x);
        entry.insert(QStringLiteral("y"), area.y);
        entry.insert(QStringLiteral("width"), area.width);
        entry.insert(QStringLiteral("height"), area.height);
        selections.append(entry);
    }
}

} // namespace peertype::ui
