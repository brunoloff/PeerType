#include "ui/typst_editor.hpp"

#include "project/async.hpp"
#include "project/authorship.hpp"
#include "text/conflicts.hpp"
#include "typst/formatting.hpp"
#include "typst/inspect.hpp"
#include "ui/typst_highlighter.hpp"
#include "ui/workspace.hpp"

#include <QQuickItem>
#include <QTextCursor>
#include <QTextDocument>

#include <algorithm>

namespace peertype::ui {
namespace {

project::Project *currentProject() {
    Workspace *workspace = Workspace::create(nullptr, nullptr);
    return workspace == nullptr ? nullptr : &workspace->project();
}

// The toolbar's view of the styles at a place.
QVariantMap stylesMap(const typst::Styles &s) {
    static const QStringList modes{QStringLiteral("markup"), QStringLiteral("math"),
                                   QStringLiteral("code"), QStringLiteral("raw")};
    return {{QStringLiteral("mode"), modes.value(static_cast<int>(s.mode))},
            {QStringLiteral("bold"), s.bold},
            {QStringLiteral("italic"), s.italic},
            {QStringLiteral("underline"), s.underline},
            {QStringLiteral("strike"), s.strike},
            {QStringLiteral("highlight"), s.highlight},
            {QStringLiteral("code"), s.code},
            {QStringLiteral("superscript"), s.superscript},
            {QStringLiteral("subscript"), s.subscript},
            {QStringLiteral("math"), s.math},
            {QStringLiteral("displayMath"), s.displayMath},
            {QStringLiteral("link"), s.link},
            {QStringLiteral("footnote"), s.footnote},
            {QStringLiteral("quote"), s.quote},
            {QStringLiteral("heading"), s.heading},
            {QStringLiteral("list"), s.list}};
}

} // namespace

TypstEditor::TypstEditor(QObject *parent) : QObject(parent) {
    marks_.setSingleShot(true);
    marks_.setInterval(150);
    connect(&marks_, &QTimer::timeout, this, &TypstEditor::refreshMarks);
    if (project::Project *project = currentProject()) {
        connect(project, &project::Project::fileChanged, this, &TypstEditor::remoteChange);
        connect(project, &project::Project::authorshipChanged, &marks_,
                qOverload<>(&QTimer::start));
    }
}

TypstEditor::~TypstEditor() = default;

QTextDocument *TypstEditor::textDocument() const {
    return document_ ? document_->textDocument() : nullptr;
}

void TypstEditor::setDocument(QQuickTextDocument *document) {
    if (document_ == document)
        return;
    disconnect(contents_);
    delete highlighter_;
    highlighter_ = nullptr;
    document_ = document;
    if (QTextDocument *text = textDocument()) {
        highlighter_ = new TypstHighlighter(text);
        contents_ = connect(text, &QTextDocument::contentsChanged, this, &TypstEditor::typed);
    }
    load();
    emit documentChanged();
}

void TypstEditor::setPath(const QString &path) {
    if (path_ == path)
        return;
    path_ = path;
    load();
    emit pathChanged();
}

QString TypstEditor::editorText() const {
    QString text = textDocument()->toRawText();
    text.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    text.replace(QChar::LineSeparator, QLatin1Char('\n'));
    return text;
}

void TypstEditor::load() {
    project::Project *project = currentProject();
    QTextDocument *text = textDocument();
    if (project == nullptr || text == nullptr)
        return;
    shadow_ = project->doc().text(path_).value_or(QString());
    applying_ = true;
    text->setPlainText(shadow_);
    observeViewport();
    text->clearUndoRedoStacks();
    revision_ = text->revision(); // the loaded text is the project's already
    applying_ = false;
    refreshMarks();
}

// A long text is drawn only where it shows, as Qt's text item does for text set through its
// `text` property but not for text loaded into its document (as here): otherwise every
// keystroke draws all of it again.
void TypstEditor::observeViewport() {
    constexpr qsizetype long_text = 10000; // Qt's own threshold
    if (auto *item = qobject_cast<QQuickItem *>(document_->parent()))
        item->setFlag(QQuickItem::ItemObservesViewport, shadow_.size() > long_text);
}

// What the user typed: compared with the last known text, so that formatting-only changes
// (the highlighter's) send nothing. Those do not change the document's revision, so they are
// passed over before copying the text, which in a long file is what would take the time.
void TypstEditor::typed() {
    project::Project *project = currentProject();
    if (applying_ || project == nullptr || textDocument() == nullptr || path_.isEmpty())
        return;
    if (textDocument()->revision() == revision_)
        return;
    revision_ = textDocument()->revision();
    const QString now = editorText();
    if (now == shadow_)
        return;
    const doc::FileChange change = doc::textDifference(path_, shadow_, now);
    if (project->edit(path_, change.position, change.removed, change.inserted)) {
        shadow_ = now;
        marks_.start();
    } else
        load(); // the project refused it (the file is gone): show what it has
}

void TypstEditor::remoteChange(const QString &path, const doc::FileChange &change) {
    QTextDocument *text = textDocument();
    if (path != path_ || text == nullptr)
        return;
    if (change.kind != doc::FileChange::Kind::Edited) {
        load();
        return;
    }
    applying_ = true;
    // A cursor edit keeps the editor's own cursor where it was relative to the text.
    QTextCursor cursor(text);
    cursor.setPosition(static_cast<int>(change.position));
    cursor.setPosition(static_cast<int>(change.position + change.removed), QTextCursor::KeepAnchor);
    cursor.insertText(change.inserted);
    applying_ = false;
    shadow_ = editorText();
    marks_.start();
}

int TypstEditor::applyCompletion(int from, int to, const QString &snippet) {
    QTextDocument *text = textDocument();
    if (text == nullptr || from < 0 || to < from)
        return to;
    qsizetype cursorOffset = 0;
    const QString expanded = expandSnippet(snippet, &cursorOffset);
    QTextCursor cursor(text);
    cursor.setPosition(from);
    cursor.setPosition(to, QTextCursor::KeepAnchor);
    cursor.insertText(expanded); // typed() sends it to the project
    return from + static_cast<int>(cursorOffset);
}

void TypstEditor::refreshMarks() {
    project::Project *project = currentProject();
    if (project == nullptr)
        return;
    const std::vector<project::Person> &people = project->authorship().people();
    QVariantList colors;
    for (const int person : project->lineAuthors(path_)) {
        const bool known = person >= 0 && static_cast<std::size_t>(person) < people.size();
        colors.append(
            known ? QVariant(project::personColor(people[static_cast<std::size_t>(person)].name,
                                                  people[static_cast<std::size_t>(person)].email))
                  : QVariant(-1));
    }
    lineColors_ = colors;
    emit lineColorsChanged();
    QVariantList conflicts;
    for (const text::Conflict &c : text::findConflicts(shadow_))
        conflicts.append(QVariantMap{{QStringLiteral("start"), static_cast<int>(c.start)},
                                     {QStringLiteral("end"), static_cast<int>(c.end)},
                                     {QStringLiteral("line"), c.line},
                                     {QStringLiteral("oursLabel"), c.oursLabel},
                                     {QStringLiteral("ours"), c.ours},
                                     {QStringLiteral("theirsLabel"), c.theirsLabel},
                                     {QStringLiteral("theirs"), c.theirs}});
    if (conflicts != conflicts_) {
        conflicts_ = conflicts;
        emit conflictsChanged();
    }
}

void TypstEditor::resolveConflict(int index, const QString &choice) {
    const std::vector<text::Conflict> found = text::findConflicts(shadow_);
    QTextDocument *text = textDocument();
    if (index < 0 || static_cast<std::size_t>(index) >= found.size() || text == nullptr)
        return;
    const text::Conflict &conflict = found[static_cast<std::size_t>(index)];
    const text::Resolution resolution = choice == QStringLiteral("theirs")
                                            ? text::Resolution::Theirs
                                        : choice == QStringLiteral("both") ? text::Resolution::Both
                                                                           : text::Resolution::Ours;
    QTextCursor cursor(text);
    cursor.setPosition(static_cast<int>(conflict.start));
    cursor.setPosition(static_cast<int>(conflict.end), QTextCursor::KeepAnchor);
    cursor.insertText(text::resolved(conflict, resolution)); // typed() sends it to the project
}

void TypstEditor::replaceRange(int from, int to, const QString &text) {
    QTextDocument *document = textDocument();
    if (document == nullptr || from < 0 || to < from || to > document->characterCount() - 1)
        return;
    QTextCursor cursor(document);
    cursor.setPosition(from);
    cursor.setPosition(to, QTextCursor::KeepAnchor);
    cursor.insertText(text); // typed() sends the difference to the project
}

QVariantMap TypstEditor::lineColumn(int position) const {
    const QStringView before =
        QStringView(shadow_).left(std::clamp<qsizetype>(position, 0, shadow_.size()));
    const auto line = static_cast<int>(before.count(QLatin1Char('\n'))) + 1;
    const auto column = static_cast<int>(before.size() - before.lastIndexOf(QLatin1Char('\n')));
    return {{QStringLiteral("line"), line}, {QStringLiteral("column"), column}};
}

QVariantMap TypstEditor::inspect(int position) const {
    return textDocument() == nullptr ? QVariantMap() : typst::inspectAt(editorText(), position);
}

QVariantList TypstEditor::spacers() const {
    return textDocument() == nullptr ? QVariantList() : typst::spacersOf(editorText());
}

QVariantList TypstEditor::setRules() const {
    return textDocument() == nullptr ? QVariantList() : typst::setRulesOf(editorText());
}

QVariantMap TypstEditor::linkAt(int position) const {
    return textDocument() == nullptr ? QVariantMap() : typst::linkIn(editorText(), position);
}

void TypstEditor::requestStyles(int position) {
    if (textDocument() == nullptr)
        return;
    const int request = ++stylesRequest_;
    project::runAsync(
        this, [text = editorText(), position] { return typst::stylesAt(text, position); },
        [this, request](const typst::Styles &found) {
            if (request == stylesRequest_)
                emit stylesFound(stylesMap(found));
        });
}

QVariantMap TypstEditor::format(const QString &command, int start, int end) {
    using C = typst::FormatCommand;
    static const QHash<QString, std::pair<C, int>> commands{
        {QStringLiteral("bold"), {C::Bold, 0}},
        {QStringLiteral("italic"), {C::Italic, 0}},
        {QStringLiteral("underline"), {C::Underline, 0}},
        {QStringLiteral("strike"), {C::Strike, 0}},
        {QStringLiteral("highlight"), {C::Highlight, 0}},
        {QStringLiteral("code"), {C::Code, 0}},
        {QStringLiteral("superscript"), {C::Superscript, 0}},
        {QStringLiteral("subscript"), {C::Subscript, 0}},
        {QStringLiteral("math"), {C::Math, 0}},
        {QStringLiteral("displayMath"), {C::DisplayMath, 0}},
        {QStringLiteral("link"), {C::Link, 0}},
        {QStringLiteral("footnote"), {C::Footnote, 0}},
        {QStringLiteral("paragraph"), {C::Paragraph, 0}},
        {QStringLiteral("heading1"), {C::Heading, 1}},
        {QStringLiteral("heading2"), {C::Heading, 2}},
        {QStringLiteral("heading3"), {C::Heading, 3}},
        {QStringLiteral("bullet"), {C::Bullet, 0}},
        {QStringLiteral("numbered"), {C::Numbered, 0}},
        {QStringLiteral("quote"), {C::Quote, 0}}};
    const auto found = commands.find(command);
    if (found == commands.end() || textDocument() == nullptr)
        return {};
    const auto edit = typst::formatEdit(editorText(), start, end, found->first, found->second);
    if (!edit)
        return {};
    replaceRange(static_cast<int>(edit->start), static_cast<int>(edit->end), edit->text);
    return {{QStringLiteral("start"), static_cast<int>(edit->selectionStart)},
            {QStringLiteral("end"), static_cast<int>(edit->selectionEnd)}};
}

QString expandSnippet(const QString &snippet, qsizetype *cursor) {
    QString out;
    qsizetype first = -1;
    for (qsizetype i = 0; i < snippet.size(); ++i) {
        if (snippet.mid(i, 2) == QStringLiteral("${")) {
            const qsizetype close = snippet.indexOf(QLatin1Char('}'), i + 2);
            if (close > 0) {
                if (first < 0)
                    first = out.size();
                out += snippet.mid(i + 2, close - i - 2);
                i = close;
                continue;
            }
        }
        out += snippet[i];
    }
    *cursor = first < 0 ? out.size() : first;
    return out;
}

} // namespace peertype::ui
