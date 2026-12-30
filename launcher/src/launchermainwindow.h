#pragma once

#include "launcherconfigurationhandler.h"

#include <QMainWindow>
#include <QPointF>

#include <map>
#include <memory>
#include <vector>

class QBoxLayout;
class QGroupBox;
class QMessageBox;
class QNetworkAccessManager;
class QStackedLayout;
class QTextEdit;

namespace tibia::shared {
class QTextBrowserWithNetwork;
class TDownloadPool;
}

namespace launcher {

class TClientPackageLayoutItem;
class TCloudflareCdnTrace;
class TInstallationManager;
class TLauncherFilesystemHelper;
class TPackage;
class TPackageInstallation;

/// The launcher window: EULA page, client package tiles, hint box.
/// The frameless window is dragged with the mouse.
class TLauncherMainWindow : public QMainWindow
{
    Q_OBJECT
public:
    TLauncherMainWindow(const std::vector<std::shared_ptr<TPackage>>& packages,
                        TInstallationManager* installationManager, bool showPackageNames,
                        std::shared_ptr<QNetworkAccessManager> networkAccessManager, bool eulaAccepted,
                        std::shared_ptr<tibia::shared::TDownloadPool> downloadPool,
                        std::shared_ptr<TCloudflareCdnTrace> cdnTrace,
                        std::shared_ptr<TLauncherFilesystemHelper> filesystemHelper);
    ~TLauncherMainWindow() override;

    /// qtclient: fits the window to the page it is shown on. It fills a page smaller
    /// than itself when a Mod has a "smallScreen" section; true if it does.
    bool fitPage(const QSize& page);

Q_SIGNALS:
    void defaultChanged(std::shared_ptr<launcher::TPackage> package, bool isDefault);
    void clientPackageButtonClicked(std::shared_ptr<launcher::TPackage> package);
    void eulaAccepted();

public Q_SLOTS:
    void setHint(launcher::THint hint);
    /// qtclient: the hint feed url, for its relative image paths.
    void setHintBaseUrl(const QUrl& url);
    void onDefaultClientPackageCheckboxChanged(std::shared_ptr<launcher::TPackage> package, bool isDefault);
    void setDefault(std::shared_ptr<launcher::TPackage> package, bool isDefault);
    void onInstallationOrUpdateStarted(launcher::TPackageInstallation* installationInProgress);
    void onInstallationOrUpdateFinished(launcher::TPackageInstallation* installationInProgress);
    void onEulaAcceptClicked();
    void onAboutDialogRequested(const QString& link);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    QWidget* createVersionLabel();
    QWidget* createAboutLabel();
    QWidget* createEulaText();
    QWidget* createEulaAcceptButton();
    QWidget* createHintBox();
    QWidget* createCipSoftLogo();
    void setFillsPage(bool fills);
    /// The hint box is as high as its text, or scrolls it.
    void limitHintBoxHeight();
    TClientPackageLayoutItem* itemOf(const TPackage& package) const;
    /// Shows why a download failed, with the CDN trace once it is known.
    void showDownloadFailure(const QString& packageName);

    std::shared_ptr<tibia::shared::TDownloadPool> m_downloadPool;
    std::map<int, TClientPackageLayoutItem*> m_items;
    tibia::shared::QTextBrowserWithNetwork* m_hintBrowser = nullptr;
    std::shared_ptr<TLauncherFilesystemHelper> m_filesystemHelper;
    QGroupBox* m_hintBox = nullptr;
    QMessageBox* m_downloadFailureBox = nullptr;
    QStackedLayout* m_pages = nullptr;
    QTextEdit* m_eulaText = nullptr;
    QBoxLayout* m_mainPage = nullptr;
    QBoxLayout* m_packagesRow = nullptr;
    QWidget* m_cipSoftLogo = nullptr;
    bool m_fillsPage = false;
    int m_defaultPackageType = -1;
    std::shared_ptr<QNetworkAccessManager> m_networkAccessManager;
    std::shared_ptr<TCloudflareCdnTrace> m_cdnTrace;
    QPointF m_dragPosition;
};

} // namespace launcher
