#pragma once

#include "typst/typst_world.hpp"

#include <QPointer>
#include <QQuickTextDocument>
#include <QTextDocument>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <vector>

namespace peertype::ui {

// Colours Typst's own syntax tags. Typst's markup, code and math depend on what came before,
// so the whole text is parsed again shortly after each change; meanwhile the colours follow the
// edit and the edited lines are recoloured from them. Only the lines whose colours changed are
// recoloured, by setting their formats directly and telling the text view once for all of them:
// Qt's QSyntaxHighlighter tells it line by line, which in a long text takes seconds.
class TypstHighlighter : public QObject {
    Q_OBJECT

  public:
    explicit TypstHighlighter(QTextDocument *document);

  private:
    void changed(int position, int removed, int added);
    void reparse();
    // Takes a parse's colours, recolouring the lines whose colours changed.
    void apply(std::vector<typst::Highlight> fresh);
    // Recolours the lines from the one at `from` to the one at `to` (text positions).
    void recolour(qsizetype from, qsizetype to);
    QPointer<QTextDocument> document_;
    std::vector<typst::Highlight> highlights_;
    QTimer reparse_;
    int edits_{0}; // edits seen so far: a parse started before the latest one is out of date
    bool recolouring_{false};
};

// Typst colours for any text item's document in QML (the source lens):
// TypstColours { document: edit.textDocument }.
class TypstColours : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickTextDocument *document READ document WRITE setDocument NOTIFY documentChanged)

  public:
    using QObject::QObject;
    [[nodiscard]] QQuickTextDocument *document() const { return document_; }
    void setDocument(QQuickTextDocument *document);

  signals:
    void documentChanged();

  private:
    QPointer<QQuickTextDocument> document_;
    QPointer<TypstHighlighter> highlighter_;
};

} // namespace peertype::ui
