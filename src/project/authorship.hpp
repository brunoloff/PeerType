#pragma once

#include "doc/project_doc.hpp"

#include <QString>

#include <map>
#include <vector>

namespace peertype::project {

// A person as commits and sessions name them.
struct Person {
    QString name;
    QString email;
    bool operator==(const Person &) const = default;
};

// The colour index (0..7) of a person: the same on every device, from their email (or name).
[[nodiscard]] int personColor(const QString &name, const QString &email);

// Who last wrote each line of the project's text files: what git blame says of the commit the
// session started from, then every change since, by whoever made it. Lines nobody is known to
// have written have no author (-1).
class Authorship {
  public:
    // The index of a person, added if new.
    int person(const Person &who);
    [[nodiscard]] const std::vector<Person> &people() const { return people_; }

    // Starts a file over: each line written by the person blame gives it (-1 for none).
    void reset(const QString &path, const QString &text, const std::vector<int> &linePeople);
    void clear() { files_.clear(); }
    // A change to the text, made by person (or -1 when unknown).
    void apply(const doc::FileChange &change, int person);

    // For each line of the file's current text, the person who last changed it, or -1.
    [[nodiscard]] std::vector<int> lineAuthors(const QString &path, const QString &text) const;

  private:
    struct Mark {
        int person{-1};
        quint64 order{0}; // later changes have higher orders; blame's lines have 0
    };
    std::vector<Person> people_;
    std::map<QString, std::vector<Mark>> files_; // one mark per UTF-16 unit
    quint64 next_{1};
};

} // namespace peertype::project
