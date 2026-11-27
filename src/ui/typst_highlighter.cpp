#include "ui/typst_highlighter.hpp"

#include "project/async.hpp"

#include <peertype_typst.h>

#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

#include <algorithm>
#include <limits>

namespace peertype::ui {
namespace {

QTextCharFormat format(const char *color, bool bold = false, bool italic = false) {
    QTextCharFormat result;
    result.setForeground(QColor(QLatin1StringView(color)));
    if (bold)
        result.setFontWeight(QFont::DemiBold);
    result.setFontItalic(italic);
    return result;
}

// The "Paper" palette's inks, one per kind of syntax.
QTextCharFormat formatFor(int tag) {
    switch (tag) {
    case PT_TAG_COMMENT:
        return format("#8A867E", false, true);
    case PT_TAG_HEADING:
        return format("#1E40AF", true);
    case PT_TAG_STRONG:
        return format("#1C1B19", true);
    case PT_TAG_EMPH:
        return format("#1C1B19", false, true);
    case PT_TAG_LINK:
    case PT_TAG_REF:
    case PT_TAG_LABEL:
        return format("#0D9488");
    case PT_TAG_RAW:
        return format("#5E5B55");
    case PT_TAG_KEYWORD:
        return format("#9333EA", true);
    case PT_TAG_FUNCTION:
        return format("#2563EB");
    case PT_TAG_STRING:
        return format("#16A34A");
    case PT_TAG_NUMBER:
        return format("#CA8A04");
    case PT_TAG_MATH_DELIMITER:
    case PT_TAG_MATH_OPERATOR:
    case PT_TAG_MATH_GROUPING_PARENS:
        return format("#DB2777");
    case PT_TAG_ERROR:
        return format("#DC2626");
    case PT_TAG_ESCAPE:
    case PT_TAG_INTERPOLATED:
        return format("#EA580C");
    default:
        return format("#5E5B55");
    }
}

} // namespace

TypstHighlighter::TypstHighlighter(QTextDocument *document)
    : QObject(document), document_(document) {
    reparse_.setSingleShot(true);
    reparse_.setInterval(120);
    connect(&reparse_, &QTimer::timeout, this, &TypstHighlighter::reparse);
    connect(document, &QTextDocument::contentsChange, this, &TypstHighlighter::changed);
    reparse_.start(0);
}

// An edit: the colours after it move with it, those it touched go, and the edited lines are
// recoloured at once. Recolouring is not an edit. (The document's revision cannot tell edits
// apart: replacing all the text, as opening a file does, can bring back an earlier number.)
void TypstHighlighter::changed(int position, int removed, int added) {
    if (document_ == nullptr || recolouring_ || (removed == 0 && added == 0))
        return;
    ++edits_;
    const qsizetype delta = added - removed;
    const qsizetype editEnd = position + removed;
    std::vector<typst::Highlight> moved;
    moved.reserve(highlights_.size());
    for (typst::Highlight h : highlights_) {
        if (h.end <= position) {
            moved.push_back(h);
        } else if (h.start >= editEnd) {
            h.start += delta;
            h.end += delta;
            moved.push_back(h);
        }
    }
    highlights_ = std::move(moved);
    recolour(position, position + added);
    reparse_.start();
}

// Parses the text again off the interface thread (a long text takes a while), then recolours the
// lines from the first changed colour to the last, unless the text changed meanwhile: that edit's
// own parse follows.
void TypstHighlighter::reparse() {
    if (document_ == nullptr)
        return;
    QString text = document_->toRawText();
    text.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    const int edits = edits_;
    project::runAsync(
        this, [text = std::move(text)] { return typst::World::highlight(text); },
        [this, edits](std::vector<typst::Highlight> fresh) {
            if (document_ != nullptr && edits_ == edits)
                apply(std::move(fresh));
        });
}

void TypstHighlighter::apply(std::vector<typst::Highlight> fresh) {
    const auto same = [](const typst::Highlight &a, const typst::Highlight &b) {
        return a.start == b.start && a.end == b.end && a.tag == b.tag;
    };
    std::size_t front = 0;
    while (front < fresh.size() && front < highlights_.size() &&
           same(fresh[front], highlights_[front]))
        ++front;
    std::size_t back = 0;
    while (back < fresh.size() - front && back < highlights_.size() - front &&
           same(fresh[fresh.size() - 1 - back], highlights_[highlights_.size() - 1 - back]))
        ++back;
    qsizetype from = std::numeric_limits<qsizetype>::max();
    qsizetype to = -1;
    for (const auto *list : {&fresh, &highlights_}) {
        if (front < list->size() - back) {
            from = std::min(from, (*list)[front].start);
            to = std::max(to, (*list)[list->size() - 1 - back].end);
        }
    }
    highlights_ = std::move(fresh);
    if (to >= 0)
        recolour(from, to);
}

void TypstHighlighter::recolour(qsizetype from, qsizetype to) {
    QTextBlock block = document_->findBlock(static_cast<int>(std::max<qsizetype>(from, 0)));
    const QTextBlock last = document_->findBlock(static_cast<int>(std::max(from, to)));
    if (!block.isValid())
        return;
    const int start = block.position();
    int end = start;
    auto it = highlights_.begin();
    for (; block.isValid(); block = block.next()) {
        const qsizetype blockStart = block.position();
        const qsizetype blockEnd = blockStart + block.length() - 1;
        it = std::lower_bound(
            it, highlights_.end(), blockStart,
            [](const typst::Highlight &h, qsizetype position) { return h.end <= position; });
        QList<QTextLayout::FormatRange> formats;
        for (auto h = it; h != highlights_.end() && h->start < blockEnd; ++h) {
            const qsizetype a = std::max(h->start, blockStart);
            const qsizetype b = std::min(h->end, blockEnd);
            if (b > a)
                formats.append(
                    {static_cast<int>(a - blockStart), static_cast<int>(b - a), formatFor(h->tag)});
        }
        block.layout()->setFormats(formats);
        end = block.position() + block.length();
        if (block == last)
            break;
    }
    // One notice for all the lines: the view lays them out again once.
    recolouring_ = true;
    document_->markContentsDirty(start, end - start);
    recolouring_ = false;
}

void TypstColours::setDocument(QQuickTextDocument *document) {
    if (document_ == document)
        return;
    delete highlighter_;
    document_ = document;
    if (document_ && document_->textDocument())
        highlighter_ = new TypstHighlighter(document_->textDocument());
    emit documentChanged();
}

} // namespace peertype::ui
