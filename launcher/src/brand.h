#pragma once

#include <QSize>
#include <QString>
#include <QStringList>

/**
 * qtclient defaults are CipSoft (compile-time). An installed Mod under
 * applicationDirPath()/mods/<id>/ with brand.json (+ optional images/launcher)
 * overrides identity and chrome at runtime — same idea as client --no-mods.
 *
 * Non-CipSoft download channels of a build are enabled by the installed Mods'
 * launcher.json "channels" (see LauncherMods); CipSoft has none.
 */
struct LauncherBrand {
    QString id;
    QString productName = QStringLiteral(TIBIA_PRODUCT_NAME);
    QString productOrg = QStringLiteral(TIBIA_PRODUCT_ORG);
    /// Shown where CIP's texts name CipSoft; productOrg names the data folders.
    QString companyName = QStringLiteral(TIBIA_PRODUCT_ORG);
    QString productUrl = QStringLiteral(TIBIA_PRODUCT_URL);
    QString defaultCdn = QStringLiteral(TIBIA_DEFAULT_CDN);
    QString modRoot; // empty = bare qtclient (qrc chrome)
    bool loaded = false;
    /// `--no-mods`: CipSoft chrome; Play forwards --no-mods to client.
    bool noMods = false;

    /// `"smallScreen": { "actionButton": [w, h], "styleSheet": ["…", …] }`: on a
    /// page too small for CipSoft's window (a phone's browser) the launcher
    /// fills the page. The style sheet is added to CipSoft's there; `%IMG(file)%`
    /// in it is the path of a launcher image. Without the section the window
    /// stays as CipSoft made it.
    struct SmallScreen {
        bool enabled = false;
        QSize actionButton;
        QString styleSheet;
    } smallScreen;

    static LauncherBrand& instance();
    /// Parse argv; scan installed mods/ (or QTCLIENT_MODS_DIR) for brand.json unless --no-mods.
    static void load(int argc, char* argv[]);

    /// Prefer Mod images/launcher/<file>, else CDN URL, else :/images/launcher/<file>.
    QString chromeUrl(const QString& fileName) const;
    QString chromePath(const QString& fileName) const;
    /// CDN URL for launcher chrome (`{defaultCdn|/QTCLIENT_CDN_URL}/images/launcher/<file>`).
    QString chromeCdnUrl(const QString& fileName) const;
    /// Path usable in stylesheets / QPixmap: Mod image if present, else the qrc one.
    /// (QSS cannot load remote URLs — CDN splash is for network Image / /play.)
    QString imagePath(const QString& fileName) const;
};

/// release launcher config: every installed mods/<id>/launcher.json lists the download
/// channels it enables (`"channels": ["<name>", …]`). A build of the launcher
/// configuration publishes a channel as `<name>url` / `<name>versionurl`.
struct LauncherMods {
    QStringList channels;

    static LauncherMods& instance();
    /// Scan installed mods/<id>/launcher.json unless --no-mods.
    static void load(bool noMods);
};
