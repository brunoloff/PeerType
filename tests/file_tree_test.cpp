#include "project/file_tree.hpp"

#include <gtest/gtest.h>

using peertype::project::fileTree;
using peertype::project::TreeRow;

namespace {

// Rows as "depth:name/" for folders (with "+" if collapsed) and "depth:name" for files.
QStringList shown(const std::vector<TreeRow> &rows) {
    QStringList out;
    for (const TreeRow &row : rows)
        out.append(
            QString::number(row.depth) + QLatin1Char(':') + row.name +
            (row.folder ? (row.open ? QStringLiteral("/") : QStringLiteral("/+")) : QString()));
    return out;
}

const QStringList files{QStringLiteral("main.typ"), QStringLiteral("chapters/b.typ"),
                        QStringLiteral("chapters/A.typ"), QStringLiteral("images/fig/x.png"),
                        QStringLiteral("refs.bib")};

} // namespace

TEST(FileTree, FoldersFirstThenFilesByName) {
    EXPECT_EQ(shown(fileTree(files, {}, {})),
              QStringList({"0:chapters/", "1:A.typ", "1:b.typ", "0:images/", "1:fig/", "2:x.png",
                           "0:main.typ", "0:refs.bib"}));
}

TEST(FileTree, CollapsedFoldersHideTheirContents) {
    const auto rows = fileTree(files, {}, {QStringLiteral("images"), QStringLiteral("chapters")});
    EXPECT_EQ(shown(rows), QStringList({"0:chapters/+", "0:images/+", "0:main.typ", "0:refs.bib"}));
    EXPECT_EQ(rows[1].path, QStringLiteral("images"));
}

TEST(FileTree, EmptyFoldersShowWithTheirParents) {
    const auto rows = fileTree({QStringLiteral("main.typ")}, {QStringLiteral("notes/draft")}, {});
    EXPECT_EQ(shown(rows), QStringList({"0:notes/", "1:draft/", "0:main.typ"}));
    EXPECT_EQ(rows[1].path, QStringLiteral("notes/draft"));
    EXPECT_TRUE(fileTree({}, {}, {}).empty());
}
