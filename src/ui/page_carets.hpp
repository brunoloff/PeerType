#pragma once

#include "session/live_session.hpp"
#include "typst/typst_world.hpp"

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <memory>

namespace peertype::ui {

// The editor cursors and selections shown on the preview's pages: this device's and those of
// the people in the session, placed by the latest compile.
//   carets: {page, x, top, height (points), exact, mine, name, color (a person colour index)}
//   selections: {page, x, y, width, height (points), mine, color}
class PageCarets : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The workspace has one")
    Q_PROPERTY(QVariantList carets READ carets NOTIFY caretsChanged)
    Q_PROPERTY(QVariantList selections READ selections NOTIFY caretsChanged)

  public:
    explicit PageCarets(session::LiveSession &session, QObject *parent = nullptr);

    [[nodiscard]] QVariantList carets() const { return carets_; }
    [[nodiscard]] QVariantList selections() const { return selections_; }

    // The editor's cursor and the other end of its selection (UTF-16 positions); passed on to
    // the session.
    Q_INVOKABLE void setCursor(const QString &path, int position, int anchor);
    // The source position nearest a point on a page (points): {path, position, exact}, or an
    // empty map when there is none.
    Q_INVOKABLE QVariantMap positionAt(int page, double x, double y) const;
    // Where a position of a file shows (the first place, for text shown more than once):
    // {page, x, top, height, exact}, or an empty map.
    Q_INVOKABLE QVariantMap caretAt(const QString &path, int position) const;
    // The same, for text shown on several pages (a table's repeated header): the place on the
    // page nearest nearPage.
    Q_INVOKABLE QVariantMap caretNear(const QString &path, int position, int nearPage) const;
    // A page's height in points, or 0 when there is no such page.
    Q_INVOKABLE double pageHeight(int page) const;
    // The equation a position of a file is strictly inside, as last compiled: {start, end,
    // block}, or an empty map.
    Q_INVOKABLE QVariantMap equationAt(const QString &path, int position) const;
    // The link a position is strictly inside, as last compiled: {start, end, targetStart,
    // targetEnd, bodyStart, bodyEnd} (no body positions for a link without text), or an empty map.
    Q_INVOKABLE QVariantMap linkAt(const QString &path, int position) const;
    // Where the element labelled name starts showing, as last compiled: {path, position}, or an
    // empty map.
    Q_INVOKABLE QVariantMap labelPlace(const QString &name) const;
    // Where the UTF-16 range [from, to) of a file shows, as a selection would be drawn:
    // [{page, x, y, width, height}] in points.
    Q_INVOKABLE QVariantList areasOf(const QString &path, int from, int to) const;
    // The pages to place on, or null to show none (a past commit is shown).
    void setResult(std::shared_ptr<typst::Result> result);
    // The name on my cursor when it is shown.
    void setMyName(const QString &name);

  signals:
    void caretsChanged();

  private:
    struct Cursor {
        QString path;
        int position{-1};
        int anchor{-1};
    };
    void refresh();
    void refreshSoon();
    void place(const Cursor &cursor, const QVariantMap &who, QVariantList &carets,
               QVariantList &selections) const;

    session::LiveSession &session_;
    std::shared_ptr<typst::Result> result_;
    Cursor mine_;
    QString myName_;
    QVariantList carets_;
    QVariantList selections_;
    QTimer refreshTimer_;
};

} // namespace peertype::ui
