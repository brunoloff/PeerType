/* PeerType's Typst engine: a C interface to the Typst compiler (engine/, Rust).
 *
 * A world holds a project's files in memory: text files the app keeps up to date, edit by edit,
 * and binary files (images, fonts, data). Compiling is incremental: only what edits affect is
 * parsed, evaluated and laid out again.
 *
 * Conventions:
 * - Paths are relative to the project root, with forward slashes, UTF-8, NUL-terminated
 *   ("main.typ", "chapters/intro.typ"). Absolute paths and ".." are refused.
 * - Positions in text are UTF-16 code units, as in Qt and in the app's Yrs documents.
 * - Strings passed in are UTF-8 with an explicit length; strings returned are UTF-8,
 *   NUL-terminated, and owned by the object they come from.
 * - Functions that can fail return an int: 0 on success, otherwise a PT_ERR_* code; the last
 *   error message for the world is then available from pt_world_last_error.
 * - A world is not thread-safe: use it from one thread at a time. A compile result and the
 *   images rendered from it may be used on another thread than the world, one thread at a time.
 * - No call panics across the boundary: a panic in Typst becomes PT_ERR_PANIC.
 */
#ifndef PEERTYPE_TYPST_H
#define PEERTYPE_TYPST_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PT_OK = 0,
    PT_ERR_ARGUMENT = 1, /* a null pointer, invalid UTF-8, a bad path or an out-of-range position */
    PT_ERR_NOT_FOUND = 2, /* no such file in the world */
    PT_ERR_PANIC = 3,     /* Typst panicked; the world is still usable */
};

typedef struct PtWorld PtWorld;
typedef struct PtResult PtResult;
typedef struct PtImage PtImage;
typedef struct PtCompletions PtCompletions;
typedef struct PtHighlights PtHighlights;

/* ---- Worlds ---------------------------------------------------------------------------- */

typedef struct PtWorldOptions {
    /* Load the fonts installed on this computer, besides Typst's own embedded ones. */
    int system_fonts;
    /* Folder where downloaded packages (@preview/...) are kept, or NULL for none: then
     * imports of packages fail. */
    const char *package_cache_dir;
    /* Whether packages missing from the cache may be downloaded from Typst Universe. */
    int allow_downloads;
} PtWorldOptions;

PtWorld *pt_world_new(const PtWorldOptions *options);
void pt_world_free(PtWorld *world);
/* The last error for this world, or "" if none. Valid until the next call on the world. */
const char *pt_world_last_error(const PtWorld *world);

/* The file compiled as the document's entry point (default "main.typ"). */
int pt_world_set_main(PtWorld *world, const char *path);

/* Sets a text file's whole contents, adding the file if it is new. */
int pt_world_set_text(PtWorld *world, const char *path, const char *utf8, size_t len);
/* Replaces UTF-16 positions [start, end) of a text file with utf8 (len bytes), reparsing
 * incrementally. */
int pt_world_edit(PtWorld *world, const char *path, size_t start, size_t end, const char *utf8,
                  size_t len);
/* Sets a binary file (or a text file given as bytes, such as a .bib or .csv). */
int pt_world_set_bytes(PtWorld *world, const char *path, const uint8_t *data, size_t len);
/* Removes a file of either kind. */
int pt_world_remove(PtWorld *world, const char *path);

/* ---- Compiling ------------------------------------------------------------------------- */

/* Compiles the main file. Returns a result even when compiling failed (with error
 * diagnostics and no pages, or the pages of the last successful compile kept by the app); NULL
 * only on PT_ERR_PANIC or a missing main file, with pt_world_last_error saying why. */
PtResult *pt_world_compile(PtWorld *world);
void pt_result_free(PtResult *result);
/* Whether the compile read the project file at path (the main file, what it includes or imports,
 * the data and images it reads): 1 or 0. */
int pt_result_uses(const PtResult *result, const char *path);

/* Pages. 0 when compiling failed. Sizes are in Typst points (1/72 inch). */
size_t pt_result_page_count(const PtResult *result);
double pt_result_page_width(const PtResult *result, size_t page);
double pt_result_page_height(const PtResult *result, size_t page);
/* A hash of the page's contents: equal hashes mean the page looks the same. */
uint64_t pt_result_page_hash(const PtResult *result, size_t page);

/* Diagnostics: errors and warnings, with where they come from. */
enum { PT_ERROR = 0, PT_WARNING = 1 };
size_t pt_result_diagnostic_count(const PtResult *result);
int pt_result_diagnostic_severity(const PtResult *result, size_t index);
const char *pt_result_diagnostic_message(const PtResult *result, size_t index);
/* Hints, joined with "\n"; "" if none. */
const char *pt_result_diagnostic_hints(const PtResult *result, size_t index);
/* The file it points into ("" when it has no place, such as a missing font), and the UTF-16
 * range in it. */
const char *pt_result_diagnostic_path(const PtResult *result, size_t index);
size_t pt_result_diagnostic_start(const PtResult *result, size_t index);
size_t pt_result_diagnostic_end(const PtResult *result, size_t index);

/* Finds where a click on a page lands in the source: on success sets *path (owned by the
 * result, valid until it is freed) and *position (UTF-16) and returns PT_OK; PT_ERR_NOT_FOUND
 * if the point is not on text from a source file. x and y are in points from the page's
 * top left. */
int pt_result_jump_from_click(const PtResult *result, PtWorld *world, size_t page, double x,
                              double y, const char **path, size_t *position);

/* A place on a page, in points from its top left: a caret from top down by height. exact is 0
 * when the place itself shows nothing (code, markup) and the caret stands at the nearest
 * text instead. */
typedef struct PtCaret {
    size_t page;
    double x;
    double top;
    double height;
    int exact;
} PtCaret;

/* Where a UTF-16 position of a text file shows on the pages, as the file was when compiled
 * (later edits do not move it). Writes up to capacity carets to out (NULL when capacity is 0)
 * and returns how many there are, at most 32: text shown several times (a header) gives each
 * place. 0 when the file was not compiled or the place shows nowhere. Only reads the result,
 * so it may be called while another thread renders from it. */
size_t pt_result_carets(const PtResult *result, const char *path, size_t position, PtCaret *out,
                        size_t capacity);

/* A rectangle on a page, in points from its top left. */
typedef struct PtArea {
    size_t page;
    double x;
    double y;
    double width;
    double height;
} PtArea;

/* How the UTF-16 range [from, to) of a text file, as compiled, is drawn selected on the pages:
 * on each page from the start to the right edge of the text, its full width down to the last
 * line, and that line to the end; at most three areas per page. Writes up to capacity areas to
 * out (NULL when capacity is 0) and returns how many there are. Only reads the result. */
size_t pt_result_selection(const PtResult *result, const char *path, size_t from, size_t to,
                           PtArea *out, size_t capacity);

/* The source position nearest to a point on a page (in points from its top left): sets *path
 * (owned by the result, valid until it is freed), *position (UTF-16) and *exact (1 when the
 * point is on the text itself, 0 when only near it) and returns PT_OK; PT_ERR_NOT_FOUND when
 * the page shows no text of the project's files. Only reads the result. */
int pt_result_position_at(const PtResult *result, size_t page, double x, double y,
                          const char **path, size_t *position, int *exact);

/* The equation a UTF-16 position of a text file is strictly inside (between its dollar signs),
 * as compiled: sets *start and *end (UTF-16, from its opening `$` to after its closing one) and
 * *block (1 for display math) and returns PT_OK; PT_ERR_NOT_FOUND when it is in none. Only
 * reads the result. */
int pt_result_equation_at(const PtResult *result, const char *path, size_t position,
                          size_t *start, size_t *end, int *block);

/* A link a UTF-16 position of a file is strictly inside, as compiled: a #link(...) call or a
 * bare URL, with where it goes as written (a string with its quotes, a label with its brackets,
 * or the URL) and the text shown for it inside its brackets, if any. UTF-16 positions. */
typedef struct PtLink {
    size_t start;
    size_t end;
    size_t target_start;
    size_t target_end;
    size_t body_start;
    size_t body_end;
    int has_body;
} PtLink;
int pt_result_link_at(const PtResult *result, const char *path, size_t position, PtLink *out);

/* Where the element a label marks starts showing (its first text), as compiled: the file and a
 * UTF-16 position. The path is owned by the result. */
int pt_result_label_place(const PtResult *result, const char *name, const char **path,
                          size_t *position);

/* ---- Rendering -------------------------------------------------------------------------- */

/* Rasterizes a page at the given pixels per point, onto white. NULL if page is out of range. */
PtImage *pt_result_render_page(const PtResult *result, size_t page, float pixels_per_point);
void pt_image_free(PtImage *image);
uint32_t pt_image_width(const PtImage *image);
uint32_t pt_image_height(const PtImage *image);
/* width * height * 4 bytes, rows top to bottom, premultiplied RGBA (QImage's
 * Format_RGBA8888_Premultiplied). */
const uint8_t *pt_image_data(const PtImage *image);

/* Writes the document as PDF. Returns PT_OK and sets *data and *len (owned by the result,
 * valid until it is freed), or an error when compiling failed. */
int pt_result_pdf(const PtResult *result, PtWorld *world, const uint8_t **data, size_t *len);

/* ---- What a cursor is in (the preview's cards) ------------------------------------------- */

/* These parse a text (reusing the last parse where it is the same; one parse per thread) and
 * need no world. They return a JSON string, freed with pt_string_free, or NULL for a position
 * outside the text or text that is not UTF-8. Every position in them is UTF-16, as
 * {"start", "end"} ranges.
 *
 * A call is {name (as written: "table.cell"), range (with the # in markup), callee, parens
 * (from "(" to after ")", or null), args (all of them, trailing content blocks too), items, set
 * (a set rule), params}. Each item is {name (null when positional), range, value, kind (the
 * value's syntax kind: "numeric", "string", "content block", ...), call (the value's own call,
 * or null)}. params, for Typst's own functions (else null), is a list of {name, docs,
 * positional, named, required, variadic, settable, default (as written, or null), types
 * (short type names: "length", "color", "auto", ...), options (values as written)}. */

/* At a position: {leaf (the syntax kind there), mode ("markup", "math", "code", "raw"), calls
 * (the calls and set rules the position is strictly inside, innermost first), reference
 * ({range, name, nameRange, supplement (inside @name[...]'s brackets or the argument's value,
 * or null), form: "at" | "ref" | "cite"} or null), labelled ({kind: "heading" | "figure" |
 * "equation", range, label ({range, name}, or null), insert (where a new label goes)} or
 * null), generated ({kind: "let" | "for" | "while" | "context" | "show" | "function", range,
 * name} or null: code that makes the text there)}. */
char *pt_inspect(const char *text, size_t len, size_t position);
/* The calls in markup that draw nothing (#v, #h, #pagebreak, #colbreak), as a list of calls. */
char *pt_inspect_spacers(const char *text, size_t len);
/* Every set rule, in order, as a list of calls. */
char *pt_inspect_set_rules(const char *text, size_t len);
/* The link a position is strictly inside (the innermost): {start, end (all of it, with the #
 * in markup), targetStart, targetEnd (where it goes, as written: quotes, angle brackets or the
 * bare URL), bodyStart, bodyEnd (its text inside the brackets; at targetEnd when it has none),
 * hasBody}, or null (JSON "null") where there is no link. */
char *pt_inspect_link(const char *text, size_t len, size_t position);
void pt_string_free(char *text);

/* ---- Formatting (the toolbar) ------------------------------------------------------------ */

/* The styles at a UTF-16 position of a text: mode is 0 in markup, 1 in math, 2 in code, 3 in
 * raw text (formatting applies in markup only); heading is the heading's level or 0; list is 1
 * in a bullet list item, 2 in a numbered one, 3 in a term list, else 0. The others are 0 or 1.
 * Parses the text; needs no world. */
typedef struct PtStyles {
    int mode;
    int bold;
    int italic;
    int underline;
    int strike;
    int highlight;
    int code;
    int superscript;
    int subscript;
    int math;
    int display_math;
    int link;
    int footnote;
    int quote;
    int heading;
    int list;
} PtStyles;
int pt_format_styles(const char *text, size_t len, size_t position, PtStyles *out);

/* The toolbar's commands, for pt_format_apply. */
enum {
    PT_FORMAT_BOLD = 0,
    PT_FORMAT_ITALIC = 1,
    PT_FORMAT_UNDERLINE = 2,
    PT_FORMAT_STRIKE = 3,
    PT_FORMAT_HIGHLIGHT = 4,
    PT_FORMAT_CODE = 5,
    PT_FORMAT_SUPERSCRIPT = 6,
    PT_FORMAT_SUBSCRIPT = 7,
    PT_FORMAT_MATH = 8,
    PT_FORMAT_DISPLAY_MATH = 9,
    PT_FORMAT_LINK = 10,
    PT_FORMAT_FOOTNOTE = 11,
    PT_FORMAT_PARAGRAPH = 12,
    PT_FORMAT_HEADING = 13, /* level 1 to 6 */
    PT_FORMAT_BULLET = 14,
    PT_FORMAT_NUMBERED = 15,
    PT_FORMAT_QUOTE = 16
};

/* The edit a command makes with [start, end) selected (UTF-16), switching its style on, or off
 * where the selection is in it; NULL when it does not apply there (in code, say). The edit
 * replaces [start, end) of the text by its text, after which its selection is to be selected. */
typedef struct PtEdit PtEdit;
PtEdit *pt_format_apply(const char *text, size_t len, size_t start, size_t end, int command,
                        int level);
void pt_edit_free(PtEdit *edit);
int pt_edit_range(const PtEdit *edit, size_t *start, size_t *end);
int pt_edit_selection(const PtEdit *edit, size_t *start, size_t *end);
const char *pt_edit_text(const PtEdit *edit);

/* ---- Editing help ----------------------------------------------------------------------- */

/* Completions at a UTF-16 position of a text file. explicit: the user asked (Ctrl+Space).
 * result may be NULL; with the last result, labels and more are offered. NULL when there is
 * nothing to complete there. */
PtCompletions *pt_world_complete(PtWorld *world, const PtResult *result, const char *path,
                                 size_t position, int explicit_request);
void pt_completions_free(PtCompletions *completions);
/* The UTF-16 position from which the completion replaces text up to the cursor. */
size_t pt_completions_from(const PtCompletions *completions);
size_t pt_completions_count(const PtCompletions *completions);
/* What is shown. */
const char *pt_completions_label(const PtCompletions *completions, size_t index);
/* What is inserted: Typst's snippet syntax, with ${name} placeholders; "${}" marks the cursor. */
const char *pt_completions_apply(const PtCompletions *completions, size_t index);
/* A short description, or "". */
const char *pt_completions_detail(const PtCompletions *completions, size_t index);
enum {
    PT_COMPLETION_SYNTAX = 0,
    PT_COMPLETION_FUNCTION,
    PT_COMPLETION_TYPE,
    PT_COMPLETION_PARAMETER,
    PT_COMPLETION_CONSTANT,
    PT_COMPLETION_PATH,
    PT_COMPLETION_PACKAGE,
    PT_COMPLETION_LABEL,
    PT_COMPLETION_FONT,
    PT_COMPLETION_SYMBOL,
};
int pt_completions_kind(const PtCompletions *completions, size_t index);

/* Highlighting for a text, without a world: parses utf8 and returns tagged UTF-16 ranges, in
 * order, not overlapping. */
PtHighlights *pt_highlight(const char *utf8, size_t len);
void pt_highlights_free(PtHighlights *highlights);
size_t pt_highlights_count(const PtHighlights *highlights);
size_t pt_highlights_start(const PtHighlights *highlights, size_t index);
size_t pt_highlights_end(const PtHighlights *highlights, size_t index);
/* Typst's highlighting tags, in typst_syntax::Tag's order. */
enum {
    PT_TAG_COMMENT = 0,
    PT_TAG_PUNCTUATION,
    PT_TAG_ESCAPE,
    PT_TAG_STRONG,
    PT_TAG_EMPH,
    PT_TAG_LINK,
    PT_TAG_RAW,
    PT_TAG_LABEL,
    PT_TAG_REF,
    PT_TAG_HEADING,
    PT_TAG_LIST_MARKER,
    PT_TAG_LIST_TERM,
    PT_TAG_MATH_DELIMITER,
    PT_TAG_MATH_OPERATOR,
    PT_TAG_MATH_GROUPING_PARENS,
    PT_TAG_KEYWORD,
    PT_TAG_OPERATOR,
    PT_TAG_NUMBER,
    PT_TAG_STRING,
    PT_TAG_FUNCTION,
    PT_TAG_INTERPOLATED,
    PT_TAG_ERROR,
};
int pt_highlights_tag(const PtHighlights *highlights, size_t index);

#ifdef __cplusplus
}
#endif

#endif
