#include "typst/formatting.hpp"

#include <peertype_typst.h>

namespace peertype::typst {

Styles stylesAt(const QString &text, qsizetype position) {
    const QByteArray bytes = text.toUtf8();
    PtStyles s{};
    if (position < 0 || pt_format_styles(bytes.constData(), static_cast<std::size_t>(bytes.size()),
                                         static_cast<std::size_t>(position), &s) != PT_OK)
        return {};
    return {static_cast<TextMode>(s.mode),
            s.bold != 0,
            s.italic != 0,
            s.underline != 0,
            s.strike != 0,
            s.highlight != 0,
            s.code != 0,
            s.superscript != 0,
            s.subscript != 0,
            s.math != 0,
            s.display_math != 0,
            s.link != 0,
            s.footnote != 0,
            s.quote != 0,
            s.heading,
            s.list};
}

std::optional<FormatEdit> formatEdit(const QString &text, qsizetype start, qsizetype end,
                                     FormatCommand command, int level) {
    if (start < 0 || end < 0)
        return std::nullopt;
    const QByteArray bytes = text.toUtf8();
    PtEdit *edit = pt_format_apply(bytes.constData(), static_cast<std::size_t>(bytes.size()),
                                   static_cast<std::size_t>(start), static_cast<std::size_t>(end),
                                   static_cast<int>(command), level);
    if (edit == nullptr)
        return std::nullopt;
    std::size_t from = 0;
    std::size_t to = 0;
    std::size_t selectFrom = 0;
    std::size_t selectTo = 0;
    pt_edit_range(edit, &from, &to);
    pt_edit_selection(edit, &selectFrom, &selectTo);
    FormatEdit result{static_cast<qsizetype>(from), static_cast<qsizetype>(to),
                      QString::fromUtf8(pt_edit_text(edit)), static_cast<qsizetype>(selectFrom),
                      static_cast<qsizetype>(selectTo)};
    pt_edit_free(edit);
    return result;
}

} // namespace peertype::typst
