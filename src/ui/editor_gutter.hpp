#pragma once

#include <QPointer>
#include <QQuickPaintedItem>
#include <QQuickTextDocument>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace peertype::ui {

// The editor's margin: line numbers and, beside them, a stripe in the colour of whoever last
// wrote each line. It stays put while the text scrolls under it (contentY), and paints only
// the lines in view.
class EditorGutter : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickTextDocument *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(qreal contentY MEMBER contentY_ WRITE setContentY NOTIFY contentYChanged)
    Q_PROPERTY(qreal textTop MEMBER textTop_ NOTIFY textTopChanged)
    Q_PROPERTY(
        QVariantList lineColors MEMBER lineColors_ WRITE setLineColors NOTIFY lineColorsChanged)
    Q_PROPERTY(int currentLine MEMBER currentLine_ NOTIFY currentLineChanged)
    Q_PROPERTY(QFont font MEMBER font_ NOTIFY fontChanged)
    Q_PROPERTY(QColor numberColor MEMBER numberColor_ NOTIFY fontChanged)
    Q_PROPERTY(QColor currentColor MEMBER currentColor_ NOTIFY fontChanged)

  public:
    explicit EditorGutter(QQuickItem *parent = nullptr);
    void paint(QPainter *painter) override;

    [[nodiscard]] QQuickTextDocument *document() const { return document_; }
    void setDocument(QQuickTextDocument *document);
    void setContentY(qreal contentY);
    void setLineColors(const QVariantList &colors);

  signals:
    void documentChanged();
    void contentYChanged();
    void textTopChanged();
    void lineColorsChanged();
    void currentLineChanged();
    void fontChanged();

  private:
    QPointer<QQuickTextDocument> document_;
    QMetaObject::Connection layoutConnection_;
    qreal contentY_{0};
    qreal textTop_{0};
    QVariantList lineColors_;
    int currentLine_{0};
    QFont font_;
    QColor numberColor_{0x8A, 0x86, 0x7E};
    QColor currentColor_{0x1C, 0x1B, 0x19};
};

} // namespace peertype::ui
