#pragma once

// A bare repository standing in for a remote, and a clone of it, in a temporary folder.
#include "git/git.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include <map>
#include <string>

namespace peertype::testing {

class GitFixture : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(temporary.isValid());
        remote = temporary.filePath(QStringLiteral("remote.git"));
        git(temporary.path(),
            {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("--bare"),
             QStringLiteral("-b"), QStringLiteral("main"), remote});
        clone = cloneRemote(QStringLiteral("clone"));
    }

    // Runs git in folder, failing the test if it fails.
    static QByteArray git(const QString &folder, const QStringList &arguments) {
        return git::Repository(folder).run(arguments).out;
    }

    QString cloneRemote(const QString &name) {
        const QString folder = temporary.filePath(name);
        QDir().mkpath(folder);
        git(folder, {QStringLiteral("init"), QStringLiteral("-q"), QStringLiteral("-b"),
                     QStringLiteral("main")});
        git(folder, {QStringLiteral("config"), QStringLiteral("user.name"), name});
        git(folder, {QStringLiteral("config"), QStringLiteral("user.email"),
                     name + QStringLiteral("@example.org")});
        git(folder,
            {QStringLiteral("remote"), QStringLiteral("add"), QStringLiteral("origin"), remote});
        const auto fetched = git::Repository(folder).run(
            {QStringLiteral("fetch"), QStringLiteral("-q"), QStringLiteral("origin")}, {},
            {0, 1, 128});
        if (git::Repository(folder).resolve(QStringLiteral("origin/main")))
            git(folder, {QStringLiteral("reset"), QStringLiteral("-q"), QStringLiteral("--hard"),
                         QStringLiteral("origin/main")});
        Q_UNUSED(fetched);
        return folder;
    }

    // Writes the files into folder's working tree and commits them all; returns the commit.
    static QByteArray commitFiles(const QString &folder,
                                  const std::map<std::string, std::string> &files) {
        for (const auto &[path, content] : files) {
            const QString full = QDir(folder).filePath(QString::fromStdString(path));
            QDir().mkpath(QFileInfo(full).path());
            QFile file(full);
            EXPECT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(QByteArray::fromStdString(content));
        }
        git(folder, {QStringLiteral("add"), QStringLiteral("-A")});
        git(folder, {QStringLiteral("commit"), QStringLiteral("-q"), QStringLiteral("-m"),
                     QStringLiteral("files")});
        return *git::Repository(folder).resolve(QStringLiteral("HEAD"));
    }

    QTemporaryDir temporary;
    QString remote;
    QString clone;
};

} // namespace peertype::testing
