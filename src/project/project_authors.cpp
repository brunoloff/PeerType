// Project: the margin's authorship, from git blame and from edits since.
#include "project/async.hpp"
#include "project/project.hpp"
#include "project/publish.hpp"
#include "text/line_diff.hpp"

namespace peertype::project {
namespace {

struct Blamed {
    QByteArray commit;
    doc::Texts texts;                                     // the commit's texts
    std::map<QString, std::vector<git::Signature>> lines; // blame per file
};

// Blame's people for the current text: lines kept from the commit keep their author; lines
// changed since go to addedBy.
std::vector<int> mapLines(Authorship &authorship, const std::vector<git::Signature> &blame,
                          const QString &committed, const QString &now, int addedBy) {
    std::vector<int> people;
    for (const text::DiffLine &line : text::diffLines(committed, now)) {
        if (line.kind == text::DiffLine::Kind::Removed)
            continue;
        const auto index = static_cast<std::size_t>(line.oldLine - 1);
        if (line.kind == text::DiffLine::Kind::Same && index < blame.size())
            people.push_back(authorship.person({blame[index].name, blame[index].email}));
        else
            people.push_back(line.kind == text::DiffLine::Kind::Added ? addedBy : -1);
    }
    return people;
}

} // namespace

std::vector<int> Project::lineAuthors(const QString &path) const {
    return authorship_.lineAuthors(path, doc_->text(path).value_or(QString()));
}

void Project::refreshAuthorship(const QByteArray &commit, int addedBy) {
    if (!repository_ || commit.isEmpty()) {
        for (const auto &[path, text] : doc_->texts())
            authorship_.reset(
                path, text,
                std::vector<int>(static_cast<std::size_t>(text.count(QLatin1Char('\n')) + 1),
                                 addedBy));
        emit authorshipChanged();
        return;
    }
    const Target target{*repository_, prefix_, {}, {}, commit, {}};
    runAsync(
        this,
        [target, commit]() {
            Blamed blamed{commit, {}, {}};
            try {
                blamed.texts = textsAt(target, commit);
                const QString folder =
                    target.prefix.isEmpty() ? QString() : target.prefix + QLatin1Char('/');
                for (const auto &[path, text] : blamed.texts)
                    blamed.lines[path] = target.repository.blame(commit, folder + path);
            } catch (const std::exception &error) {
                qWarning("PeerType could not read git blame: %s", error.what());
            }
            return blamed;
        },
        [this, addedBy](const Blamed &blamed) {
            for (const auto &[path, now] : doc_->texts()) {
                const auto committed = blamed.texts.find(path);
                const auto lines = blamed.lines.find(path);
                if (committed == blamed.texts.end() || lines == blamed.lines.end())
                    authorship_.reset(
                        path, now,
                        std::vector<int>(static_cast<std::size_t>(now.count(QLatin1Char('\n')) + 1),
                                         addedBy));
                else
                    authorship_.reset(
                        path, now,
                        mapLines(authorship_, lines->second, committed->second, now, addedBy));
            }
            emit authorshipChanged();
        });
}

} // namespace peertype::project
