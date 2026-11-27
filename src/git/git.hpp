#pragma once

#include <QByteArray>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <chrono>
#include <map>
#include <optional>
#include <stdexcept>
#include <vector>

namespace peertype::git {

// git failed: the command, its exit status and what it printed, for the log.
class GitError : public std::runtime_error {
  public:
    GitError(const QString &command, int exitCode, const QString &output);
    [[nodiscard]] int exitCode() const { return exitCode_; }
    [[nodiscard]] const QString &output() const { return output_; }

  private:
    int exitCode_;
    QString output_;
};

struct RunResult {
    int exitCode{0};
    QByteArray out;
    QByteArray err;
};

// A person as git records them.
struct Signature {
    QString name;
    QString email;
};

// A file in a tree: path relative to the tree's root, mode ("100644", "100755", "120000").
struct TreeFile {
    QString mode{QStringLiteral("100644")};
    QByteArray blob; // hex object id
    qint64 size{-1}; // in bytes, when asked for
};
using TreeFiles = std::map<QString, TreeFile>;

struct CommitSpec {
    QByteArray tree;
    std::vector<QByteArray> parents;
    QString message;
    Signature author;
    Signature committer;
};

enum class PushResult { Pushed, Rejected };

// A commit as the history shows it.
struct CommitInfo {
    QByteArray hash;
    std::vector<QByteArray> parents;
    Signature author;
    Signature committer;
    qint64 authorTime{0}; // seconds since the epoch
    qint64 commitTime{0};
    QString subject;
    int added{0}; // lines, over all files
    int removed{0};
    QStringList files;
    bool viaPeerType{false}; // its message has the trailer "Pushed-with: PeerType"
    [[nodiscard]] bool isMerge() const { return parents.size() > 1; }
};

// One repository, driven with the git program and its plumbing commands only: the checkout,
// index and current branch are never changed by them. Calls block; run them off the
// interface thread when they reach the network (fetch, push).
class Repository {
  public:
    // The repository holding folder, or nullopt if there is none (or no git).
    [[nodiscard]] static std::optional<Repository> find(const QString &folder);
    explicit Repository(QString root);

    [[nodiscard]] const QString &root() const { return root_; }

    // Runs git with arguments; throws GitError unless it exits with one of `ok` (0 by default).
    RunResult run(const QStringList &arguments, const QByteArray &input = {},
                  const std::vector<int> &ok = {0}, const QProcessEnvironment &extra = {}) const;

    [[nodiscard]] std::optional<QByteArray> resolve(const QString &revision) const;
    [[nodiscard]] std::optional<QString> currentBranch() const;
    [[nodiscard]] std::optional<QString> config(const QString &key) const;
    [[nodiscard]] bool hasRemote(const QString &remote) const;
    [[nodiscard]] Signature user() const;

    // The files of a commit's tree under prefix ("" for all), relative to prefix; with their
    // sizes if asked (git reads each file's header for it).
    [[nodiscard]] TreeFiles files(const QByteArray &commit, const QString &prefix = {},
                                  bool sizes = false) const;
    // Blobs' contents by id, read in one go.
    [[nodiscard]] std::map<QByteArray, QByteArray> blobs(const std::vector<QByteArray> &ids) const;
    QByteArray writeBlob(const QByteArray &content) const;
    // Writes nested trees for the files and returns the root tree's id.
    QByteArray writeTree(const TreeFiles &files) const;
    // A commit's tree with the files under prefix replaced by these; returns the new tree.
    QByteArray replaceSubtree(const QByteArray &commit, const QString &prefix,
                              const TreeFiles &files) const;
    QByteArray commit(const CommitSpec &spec) const;
    // Moves ref to target if it is at expected (empty: whatever it is); false if it was not.
    bool updateRef(const QString &ref, const QByteArray &target,
                   const QByteArray &expected = {}) const;
    void deleteRef(const QString &ref) const;

    [[nodiscard]] std::optional<QByteArray> mergeBase(const QByteArray &a,
                                                      const QByteArray &b) const;
    [[nodiscard]] bool isAncestor(const QByteArray &ancestor, const QByteArray &descendant) const;

    // Fetches remote's branch into a remote-tracking ref; false if the remote has no such branch.
    bool fetch(const QString &remote, const QString &branch, const QString &into) const;
    // Pushes without forcing; Rejected when the remote moved on.
    PushResult push(const QString &remote, const QString &localRef, const QString &branch) const;

    // Newest first, at most max, optionally only those touching path (relative to the root).
    [[nodiscard]] std::vector<CommitInfo> log(const QString &revision, int max,
                                              const QString &path = {}) const;
    // Who wrote each line of path (relative to the root) as of commit.
    [[nodiscard]] std::vector<Signature> blame(const QByteArray &commit, const QString &path) const;
    // How many commits `to` has that `from` lacks.
    [[nodiscard]] int countAhead(const QByteArray &from, const QByteArray &to) const;
    [[nodiscard]] std::optional<QString> remoteUrl(const QString &remote) const;
    // Clones url into folder (which must not exist or be empty); throws GitError on failure.
    static Repository clone(const QString &url, const QString &folder);

  private:
    QString root_;
};

// Three-way merge of texts, as git merge-file does it; conflicts are marked in the text.
struct MergeOutcome {
    QString text;
    bool conflicts{false};
};
[[nodiscard]] MergeOutcome mergeTexts(const QString &base, const QString &ours,
                                      const QString &theirs, const QString &oursLabel,
                                      const QString &theirsLabel);

} // namespace peertype::git
