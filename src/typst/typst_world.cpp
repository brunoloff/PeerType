#include "typst/typst_world.hpp"

#include <peertype_typst.h>

#include <algorithm>

namespace peertype::typst {
namespace {

QString fromC(const char *text) { return text == nullptr ? QString() : QString::fromUtf8(text); }

std::vector<Diagnostic> readDiagnostics(const PtResult *result) {
    std::vector<Diagnostic> diagnostics;
    const std::size_t count = pt_result_diagnostic_count(result);
    for (std::size_t i = 0; i < count; ++i)
        diagnostics.push_back({pt_result_diagnostic_severity(result, i) == PT_ERROR,
                               fromC(pt_result_diagnostic_message(result, i)),
                               fromC(pt_result_diagnostic_hints(result, i)),
                               fromC(pt_result_diagnostic_path(result, i)),
                               static_cast<qsizetype>(pt_result_diagnostic_start(result, i)),
                               static_cast<qsizetype>(pt_result_diagnostic_end(result, i))});
    return diagnostics;
}

std::vector<PageInfo> readPages(const PtResult *result) {
    std::vector<PageInfo> pages;
    const std::size_t count = pt_result_page_count(result);
    for (std::size_t i = 0; i < count; ++i)
        pages.push_back({pt_result_page_width(result, i), pt_result_page_height(result, i),
                         pt_result_page_hash(result, i)});
    return pages;
}

} // namespace

Result::Result(PtResult *result)
    : result_(result), pages_(readPages(result)), diagnostics_(readDiagnostics(result)) {}

Result::~Result() { pt_result_free(result_); }

bool Result::failed() const {
    return std::any_of(diagnostics_.begin(), diagnostics_.end(),
                       [](const Diagnostic &d) { return d.error; });
}

bool Result::uses(const QString &path) const {
    return pt_result_uses(result_, path.toUtf8().constData()) == 1;
}

QImage Result::render(std::size_t page, float pixelsPerPoint) const {
    const std::lock_guard lock(mutex_);
    PtImage *image = pt_result_render_page(result_, page, pixelsPerPoint);
    if (image == nullptr)
        return {};
    const auto width = static_cast<int>(pt_image_width(image));
    const auto height = static_cast<int>(pt_image_height(image));
    // QImage does not own the engine's buffer, so copy it before freeing the image.
    QImage copy = QImage(pt_image_data(image), width, height, width * 4,
                         QImage::Format_RGBA8888_Premultiplied)
                      .copy();
    pt_image_free(image);
    return copy;
}

std::vector<Caret> Result::carets(const QString &path, qsizetype position) const {
    if (position < 0)
        return {};
    const QByteArray file = path.toUtf8();
    const auto at = static_cast<std::size_t>(position);
    std::vector<PtCaret> found(pt_result_carets(result_, file.constData(), at, nullptr, 0));
    found.resize(std::min(
        found.size(), pt_result_carets(result_, file.constData(), at, found.data(), found.size())));
    std::vector<Caret> carets;
    for (const PtCaret &c : found)
        carets.push_back({c.page, c.x, c.top, c.height, c.exact != 0});
    return carets;
}

std::vector<Area> Result::selection(const QString &path, qsizetype from, qsizetype to) const {
    if (from < 0 || to <= from)
        return {};
    const QByteArray file = path.toUtf8();
    const auto [start, end] =
        std::pair(static_cast<std::size_t>(from), static_cast<std::size_t>(to));
    std::vector<PtArea> found(
        pt_result_selection(result_, file.constData(), start, end, nullptr, 0));
    found.resize(std::min(found.size(), pt_result_selection(result_, file.constData(), start, end,
                                                            found.data(), found.size())));
    std::vector<Area> areas;
    for (const PtArea &a : found)
        areas.push_back({a.page, a.x, a.y, a.width, a.height});
    return areas;
}

std::optional<Equation> Result::equationAt(const QString &path, qsizetype position) const {
    if (position < 0)
        return std::nullopt;
    std::size_t start = 0;
    std::size_t end = 0;
    int block = 0;
    if (pt_result_equation_at(result_, path.toUtf8().constData(),
                              static_cast<std::size_t>(position), &start, &end, &block) != PT_OK)
        return std::nullopt;
    return Equation{static_cast<qsizetype>(start), static_cast<qsizetype>(end), block != 0};
}

std::optional<Link> Result::linkAt(const QString &path, qsizetype position) const {
    PtLink found{};
    if (position < 0 || pt_result_link_at(result_, path.toUtf8().constData(),
                                          static_cast<std::size_t>(position), &found) != PT_OK)
        return std::nullopt;
    const auto at = [](std::size_t p) { return static_cast<qsizetype>(p); };
    Link link{at(found.start), at(found.end), at(found.target_start), at(found.target_end), {}};
    if (found.has_body != 0)
        link.body = std::pair(at(found.body_start), at(found.body_end));
    return link;
}

std::optional<SourcePosition> Result::labelPlace(const QString &name) const {
    const char *path = nullptr;
    std::size_t position = 0;
    if (pt_result_label_place(result_, name.toUtf8().constData(), &path, &position) != PT_OK)
        return std::nullopt;
    return SourcePosition{fromC(path), static_cast<qsizetype>(position)};
}

std::optional<PagePosition> Result::positionAt(std::size_t page, double x, double y) const {
    const char *path = nullptr;
    std::size_t position = 0;
    int exact = 0;
    if (pt_result_position_at(result_, page, x, y, &path, &position, &exact) != PT_OK)
        return std::nullopt;
    return PagePosition{fromC(path), static_cast<qsizetype>(position), exact != 0};
}

World::World(const WorldOptions &options) {
    const QByteArray cache = options.packageCache.toUtf8();
    const PtWorldOptions native{options.systemFonts ? 1 : 0,
                                cache.isEmpty() ? nullptr : cache.constData(),
                                options.allowDownloads ? 1 : 0};
    world_ = pt_world_new(&native);
    if (world_ == nullptr)
        throw EngineError("The Typst engine could not start");
}

World::~World() { pt_world_free(world_); }

void World::check(int status) const {
    if (status != PT_OK)
        throw EngineError(pt_world_last_error(world_));
}

void World::setMain(const QString &path) {
    check(pt_world_set_main(world_, path.toUtf8().constData()));
}

void World::setText(const QString &path, const QString &text) {
    const QByteArray utf8 = text.toUtf8();
    check(pt_world_set_text(world_, path.toUtf8().constData(), utf8.constData(),
                            static_cast<std::size_t>(utf8.size())));
}

void World::edit(const QString &path, qsizetype start, qsizetype end, const QString &text) {
    const QByteArray utf8 = text.toUtf8();
    check(pt_world_edit(world_, path.toUtf8().constData(), static_cast<std::size_t>(start),
                        static_cast<std::size_t>(end), utf8.constData(),
                        static_cast<std::size_t>(utf8.size())));
}

void World::setBytes(const QString &path, const QByteArray &data) {
    check(pt_world_set_bytes(world_, path.toUtf8().constData(),
                             reinterpret_cast<const std::uint8_t *>(data.constData()),
                             static_cast<std::size_t>(data.size())));
}

void World::remove(const QString &path) {
    check(pt_world_remove(world_, path.toUtf8().constData()));
}

std::shared_ptr<Result> World::compile() {
    PtResult *result = pt_world_compile(world_);
    if (result == nullptr)
        throw EngineError(pt_world_last_error(world_));
    return std::make_shared<Result>(result);
}

std::optional<QByteArray> World::pdf(const Result &result) {
    const std::uint8_t *data = nullptr;
    std::size_t length = 0;
    const auto lock = result.lock();
    if (pt_result_pdf(result.native(), world_, &data, &length) != PT_OK)
        return std::nullopt;
    return QByteArray(reinterpret_cast<const char *>(data), static_cast<qsizetype>(length));
}

std::optional<SourcePosition> World::jumpFromClick(const Result &result, std::size_t page, double x,
                                                   double y) {
    const char *path = nullptr;
    std::size_t position = 0;
    const auto lock = result.lock();
    if (pt_result_jump_from_click(result.native(), world_, page, x, y, &path, &position) != PT_OK)
        return std::nullopt;
    return SourcePosition{fromC(path), static_cast<qsizetype>(position)};
}

Completions World::complete(const Result *result, const QString &path, qsizetype position,
                            bool explicitRequest) {
    std::unique_lock<std::mutex> lock;
    if (result != nullptr)
        lock = result->lock();
    PtCompletions *found = pt_world_complete(
        world_, result == nullptr ? nullptr : result->native(), path.toUtf8().constData(),
        static_cast<std::size_t>(position), explicitRequest ? 1 : 0);
    if (found == nullptr)
        return {};
    Completions completions{static_cast<qsizetype>(pt_completions_from(found)), {}};
    const std::size_t count = pt_completions_count(found);
    for (std::size_t i = 0; i < count; ++i)
        completions.items.push_back(
            {fromC(pt_completions_label(found, i)), fromC(pt_completions_apply(found, i)),
             fromC(pt_completions_detail(found, i)), pt_completions_kind(found, i)});
    pt_completions_free(found);
    return completions;
}

std::vector<Highlight> World::highlight(const QString &text) {
    const QByteArray utf8 = text.toUtf8();
    PtHighlights *found = pt_highlight(utf8.constData(), static_cast<std::size_t>(utf8.size()));
    if (found == nullptr)
        return {};
    std::vector<Highlight> highlights;
    const std::size_t count = pt_highlights_count(found);
    highlights.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
        highlights.push_back({static_cast<qsizetype>(pt_highlights_start(found, i)),
                              static_cast<qsizetype>(pt_highlights_end(found, i)),
                              pt_highlights_tag(found, i)});
    pt_highlights_free(found);
    return highlights;
}

} // namespace peertype::typst
