#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>

#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <vector>

struct PtWorld;
struct PtResult;

namespace peertype::typst {

// A failure the Typst engine reported, with its message.
class EngineError : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

struct Diagnostic {
    bool error{true};
    QString message;
    QString hints;
    QString path; // empty when it points nowhere
    qsizetype start{0};
    qsizetype end{0};
    bool operator==(const Diagnostic &) const = default;
};

struct PageInfo {
    double width{0}; // points
    double height{0};
    quint64 hash{0};
};

struct Completion {
    QString label;
    QString apply; // Typst snippet syntax
    QString detail;
    int kind{0};
};

struct Completions {
    qsizetype from{0};
    std::vector<Completion> items;
};

struct Highlight {
    qsizetype start{0};
    qsizetype end{0};
    int tag{0};
};

struct SourcePosition {
    QString path;
    qsizetype position{0};
};

// Where a place in a file shows on a page, in points from the page's top left. Not exact when
// the place itself shows nothing (code) and the caret stands at the nearest text.
struct Caret {
    std::size_t page{0};
    double x{0};
    double top{0};
    double height{0};
    bool exact{true};
};

// A rectangle on a page, in points from its top left.
struct Area {
    std::size_t page{0};
    double x{0};
    double y{0};
    double width{0};
    double height{0};
};

// The source position nearest a point on a page; exact when the point is on the text itself.
struct PagePosition {
    QString path;
    qsizetype position{0};
    bool exact{false};
};

// An equation in a file: UTF-16 positions from its opening `$` to after its closing one.
struct Equation {
    qsizetype start{0};
    qsizetype end{0};
    bool block{false}; // display math
};

// A link in a file (UTF-16 positions): all of it, where it goes as written, and its text.
struct Link {
    qsizetype start{0};
    qsizetype end{0};
    qsizetype targetStart{0};
    qsizetype targetEnd{0};
    std::optional<std::pair<qsizetype, qsizetype>> body;
};

class World;

// One compile's outcome. Its pages may be rendered from any thread: rendering locks.
class Result {
  public:
    explicit Result(PtResult *result);
    ~Result();
    Result(const Result &) = delete;
    Result &operator=(const Result &) = delete;

    [[nodiscard]] const std::vector<PageInfo> &pages() const { return pages_; }
    [[nodiscard]] const std::vector<Diagnostic> &diagnostics() const { return diagnostics_; }
    [[nodiscard]] bool failed() const;
    // Whether the compile read the project file at path (included, imported, read as data).
    [[nodiscard]] bool uses(const QString &path) const;
    // The page at the given pixels per point, or a null image.
    [[nodiscard]] QImage render(std::size_t page, float pixelsPerPoint) const;
    // Where a UTF-16 position of a file, as it was compiled, shows on the pages; every place
    // for text shown more than once. Needs no lock: it only reads.
    [[nodiscard]] std::vector<Caret> carets(const QString &path, qsizetype position) const;
    // How the UTF-16 range [from, to) of a file is drawn selected on the pages (from the start
    // to the text's right edge, its full width down to the last line, that line to the end).
    // Needs no lock.
    [[nodiscard]] std::vector<Area> selection(const QString &path, qsizetype from,
                                              qsizetype to) const;
    // The source position nearest a point on a page, in points; none when the page shows no
    // project text. Needs no lock.
    // The equation a UTF-16 position of a file is strictly inside, as compiled. Needs no lock.
    [[nodiscard]] std::optional<Equation> equationAt(const QString &path, qsizetype position) const;
    // The link a position is strictly inside, as compiled.
    [[nodiscard]] std::optional<Link> linkAt(const QString &path, qsizetype position) const;
    // Where the element labelled name starts showing, as compiled.
    [[nodiscard]] std::optional<SourcePosition> labelPlace(const QString &name) const;
    [[nodiscard]] std::optional<PagePosition> positionAt(std::size_t page, double x,
                                                         double y) const;
    [[nodiscard]] PtResult *native() const { return result_; }
    // The file compiled as the document's entry point.
    [[nodiscard]] const QString &mainFile() const { return mainFile_; }
    void setMainFile(const QString &path) { mainFile_ = path; }
    // Held while the engine reads the result, which it allows one thread at a time.
    [[nodiscard]] std::unique_lock<std::mutex> lock() const { return std::unique_lock(mutex_); }

  private:
    PtResult *result_;
    std::vector<PageInfo> pages_;
    std::vector<Diagnostic> diagnostics_;
    QString mainFile_;
    mutable std::mutex mutex_;
};

struct WorldOptions {
    bool systemFonts{true};
    QString packageCache; // empty: no packages
    bool allowDownloads{false};
};

// A project's files in the Typst engine; use from one thread at a time. Positions are UTF-16.
class World {
  public:
    explicit World(const WorldOptions &options);
    ~World();
    World(const World &) = delete;
    World &operator=(const World &) = delete;

    // These throw EngineError for a bad path or position.
    void setMain(const QString &path);
    void setText(const QString &path, const QString &text);
    void edit(const QString &path, qsizetype start, qsizetype end, const QString &text);
    void setBytes(const QString &path, const QByteArray &data);
    void remove(const QString &path);

    // Throws EngineError when the engine could not compile at all (a missing main file).
    [[nodiscard]] std::shared_ptr<Result> compile();
    [[nodiscard]] std::optional<QByteArray> pdf(const Result &result);
    [[nodiscard]] std::optional<SourcePosition> jumpFromClick(const Result &result,
                                                              std::size_t page, double x, double y);
    [[nodiscard]] Completions complete(const Result *result, const QString &path,
                                       qsizetype position, bool explicitRequest);

    [[nodiscard]] static std::vector<Highlight> highlight(const QString &text);

  private:
    void check(int status) const;
    PtWorld *world_;
};

} // namespace peertype::typst
