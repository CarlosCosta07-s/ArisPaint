#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>

class QNetworkAccessManager;
class QNetworkReply;
class QProgressDialog;
class QSaveFile;

class UpdateManager final : public QObject
{
    Q_OBJECT
public:
    explicit UpdateManager(QObject *parent = nullptr);

    // Verificação automática ao abrir o aplicativo e periodicamente durante a sessão.
    void start();

    // Útil para a ação manual de verificação e para testes.
    void checkNow();

    static bool isNewerVersion(const QString &candidate, const QString &installed);
    static bool isValidReleaseAsset(const QJsonObject &asset, const QString &expectedName);

private:
    void handleReleaseReply(QNetworkReply *reply);
    QJsonObject compatibleAsset(const QJsonArray &assets, const QString &version) const;
    void offerUpdate(const QString &version, const QString &releaseUrl,
                     const QString &notes, const QJsonObject &asset);
    void downloadAsset(const QJsonObject &asset);
    void finishDownload(QNetworkReply *reply);
    void applyDownloadedUpdate();
    bool closeWindowsForUpdate();
    void restoreWindowState();
    void finishApplicationForUpdate();
    void showUpdateError(const QString &message, const QString &releaseUrl = QString());

    QNetworkAccessManager *m_network = nullptr;
    QTimer m_checkTimer;
    QPointer<QNetworkReply> m_checkReply;
    QPointer<QNetworkReply> m_downloadReply;
    QPointer<QProgressDialog> m_progress;
    QSaveFile *m_outputFile = nullptr;

    QString m_latestVersion;
    QString m_releaseUrl;
    QString m_releaseNotes;
    QString m_downloadPath;
    QString m_expectedDigest;
    QString m_downloadName;
    QString m_downloadError;
    qint64 m_expectedSize = 0;
    qint64 m_downloadBytesReceived = 0;
    bool m_downloadCancelled = false;
    bool m_previousQuitOnLastWindowClosed = true;
};
