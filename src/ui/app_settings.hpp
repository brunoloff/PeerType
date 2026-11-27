#pragma once

#include "project/settings_store.hpp"

#include <QObject>
#include <QtQml/qqmlregistration.h>

namespace peertype::ui {

// Settings for the interface: every field of project::Settings as a property. Changes apply
// at once where they can and are saved to the data folder.
class AppSettings : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The workspace has one")
#define PEERTYPE_SETTING(type, field)                                                              \
    Q_PROPERTY(type field READ field WRITE set_##field NOTIFY changed)                             \
  public:                                                                                          \
    [[nodiscard]] type field() const { return settings_.field; }                                   \
    void set_##field(const type &value) {                                                          \
        if (settings_.field == value)                                                              \
            return;                                                                                \
        settings_.field = value;                                                                   \
        save();                                                                                    \
    }                                                                                              \
                                                                                                   \
  private:
    PEERTYPE_SETTING(QString, name)
    PEERTYPE_SETTING(QString, email)
    PEERTYPE_SETTING(int, editorFontSize)
    PEERTYPE_SETTING(bool, wrapLines)
    PEERTYPE_SETTING(bool, authorMargin)
    PEERTYPE_SETTING(bool, cursorNames)
    PEERTYPE_SETTING(bool, cursorsInPages)
    PEERTYPE_SETTING(bool, oneSide)
    PEERTYPE_SETTING(bool, pagesWindow)
    PEERTYPE_SETTING(int, autosaveSeconds)
    PEERTYPE_SETTING(int, quietSeconds)
    PEERTYPE_SETTING(bool, pushOnQuit)
    PEERTYPE_SETTING(QString, bootstrap)
    PEERTYPE_SETTING(QString, discovery)
    PEERTYPE_SETTING(QString, stun)
    PEERTYPE_SETTING(QString, turn)
    PEERTYPE_SETTING(bool, systemFonts)
    PEERTYPE_SETTING(bool, allowDownloads)
#undef PEERTYPE_SETTING
    // Who this device writes as, after the settings and git's configuration.
    Q_PROPERTY(QString shownName READ shownName NOTIFY identityChanged)
    Q_PROPERTY(QString shownEmail READ shownEmail NOTIFY identityChanged)
    Q_PROPERTY(QString deviceKey READ deviceKey CONSTANT)

  public:
    AppSettings(QString folder, QString deviceKey, QObject *parent = nullptr);
    [[nodiscard]] const project::Settings &values() const { return settings_; }
    [[nodiscard]] const QString &folder() const { return folder_; }
    [[nodiscard]] QString shownName() const { return shownName_; }
    [[nodiscard]] QString shownEmail() const { return shownEmail_; }
    [[nodiscard]] QString deviceKey() const { return deviceKey_; }
    void setIdentity(const QString &name, const QString &email);

  signals:
    void changed();
    void identityChanged();

  private:
    void save();
    QString folder_;
    QString deviceKey_;
    project::Settings settings_;
    QString shownName_;
    QString shownEmail_;
};

} // namespace peertype::ui
