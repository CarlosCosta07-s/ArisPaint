#include "ui/UpdateManager.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProgressDialog>
#include <QPushButton>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTemporaryFile>
#include <QUrl>
#include <QVersionNumber>
#include <QWidget>

namespace {

constexpr auto ReleaseApi =
    "https://api.github.com/repos/CarlosCosta07-s/ArisPaint/releases/latest";
constexpr auto ReleaseDownloadPrefix =
    "https://github.com/CarlosCosta07-s/ArisPaint/releases/download/";

QString applicationDataDirectory()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (path.isEmpty())
        path = QDir::temp().filePath(QStringLiteral("ArisPaint"));
    QDir().mkpath(path);
    return path;
}

QString updateCacheDirectory()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (path.isEmpty())
        path = QDir(applicationDataDirectory()).filePath(QStringLiteral("cache"));
    path = QDir(path).filePath(QStringLiteral("updates"));
    QDir().mkpath(path);
    return path;
}

bool writeTextFile(const QString &path, const QString &contents,
                   QFileDevice::Permissions permissions = QFileDevice::ReadOwner
                       | QFileDevice::WriteOwner)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    const QByteArray bytes = contents.toUtf8();
    if (file.write(bytes) != bytes.size()) {
        file.cancelWriting();
        return false;
    }
    if (!file.commit())
        return false;
    return QFile::setPermissions(path, permissions);
}

bool directoryIsWritable(const QString &directory)
{
    QTemporaryFile probe(QDir(directory).filePath(
        QStringLiteral(".arispaint-update-test-XXXXXX")));
    return probe.open();
}

QString normalizedVersion(QString version)
{
    version = version.trimmed();
    if (version.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        version.remove(0, 1);
    return version;
}

} // namespace

UpdateManager::UpdateManager(QObject *parent)
    : QObject(parent),
      m_network(new QNetworkAccessManager(this))
{
    m_checkTimer.setInterval(6 * 60 * 60 * 1000);
    connect(&m_checkTimer, &QTimer::timeout, this, &UpdateManager::checkNow);
}

void UpdateManager::start()
{
    // Evita consultas repetidas em cada abertura sem deixar o aplicativo preso
    // a uma versão antiga: verifica no início e, depois, a cada seis horas.
    QTimer::singleShot(2500, this, [this] {
        QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        const qint64 lastCheck = settings.value(
            QStringLiteral("updates/lastCheck"), qint64(0)).toLongLong();
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        if (lastCheck == 0 || now - lastCheck >= 6 * 60 * 60)
            checkNow();
    });
    m_checkTimer.start();
}

bool UpdateManager::isNewerVersion(const QString &candidate, const QString &installed)
{
    static const QRegularExpression semanticVersion(
        QStringLiteral(R"(^\d+\.\d+\.\d+$)"));
    const QString candidateText = normalizedVersion(candidate);
    const QString installedText = normalizedVersion(installed);
    if (!semanticVersion.match(candidateText).hasMatch()
        || !semanticVersion.match(installedText).hasMatch())
        return false;

    const QVersionNumber candidateVersion = QVersionNumber::fromString(candidateText);
    const QVersionNumber installedVersion = QVersionNumber::fromString(installedText);
    return !candidateVersion.isNull() && !installedVersion.isNull()
        && QVersionNumber::compare(candidateVersion, installedVersion) > 0;
}

bool UpdateManager::isValidReleaseAsset(const QJsonObject &asset,
                                        const QString &expectedName)
{
    if (expectedName.isEmpty()
        || asset.value(QStringLiteral("name")).toString() != expectedName
        || !asset.value(QStringLiteral("size")).isDouble())
        return false;

    bool sizeOk = false;
    const qint64 size = asset.value(QStringLiteral("size"))
        .toVariant().toLongLong(&sizeOk);
    if (!sizeOk || size <= 0 || size > qint64(1024) * 1024 * 1024)
        return false;

    static const QRegularExpression sha256(
        QStringLiteral(R"(^sha256:[0-9a-fA-F]{64}$)"));
    if (!sha256.match(asset.value(QStringLiteral("digest")).toString()).hasMatch())
        return false;

    const QUrl url(asset.value(QStringLiteral("browser_download_url")).toString());
    const QString expectedPrefix =
        QStringLiteral("/CarlosCosta07-s/ArisPaint/releases/download/");
    return url.isValid()
        && url.scheme() == QStringLiteral("https")
        && url.host() == QStringLiteral("github.com")
        && url.userInfo().isEmpty()
        && (url.port() == -1 || url.port() == 443)
        && url.path().startsWith(expectedPrefix)
        && url.path().section(QLatin1Char('/'), -1) == expectedName;
}

void UpdateManager::checkNow()
{
    if (m_checkReply || m_downloadReply)
        return;

    QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                       QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
    settings.setValue(QStringLiteral("updates/lastCheck"),
                      QDateTime::currentSecsSinceEpoch());

    QNetworkRequest request(QUrl(QString::fromLatin1(ReleaseApi)));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    request.setRawHeader("User-Agent",
                         QByteArray("ArisPaint-Updater/") + ARISPAINT_VERSION);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);

    m_checkReply = m_network->get(request);
    connect(m_checkReply, &QNetworkReply::finished, this, [this] {
        QNetworkReply *reply = m_checkReply;
        m_checkReply = nullptr;
        if (reply)
            handleReleaseReply(reply);
        if (reply)
            reply->deleteLater();
    });
}

QJsonObject UpdateManager::compatibleAsset(const QJsonArray &assets,
                                           const QString &version) const
{
    QString expectedName;
#ifdef Q_OS_WIN
    const QString appDirectory = QCoreApplication::applicationDirPath();
    const bool installedWithSetup = QFileInfo(
        QDir(appDirectory).filePath(QStringLiteral("unins000.exe"))).isFile();
    expectedName = installedWithSetup
        ? QStringLiteral("ArisPaint-Setup.exe")
        : QStringLiteral("ArisPaint-Portable.zip");
#elif defined(Q_OS_LINUX)
    const QString architecture = QSysInfo::currentCpuArchitecture().toLower();
    if (architecture != QStringLiteral("x86_64")
        && architecture != QStringLiteral("amd64"))
        return {};

    expectedName = QStringLiteral("ArisPaint-%1-Linux-x86_64.tar.gz")
        .arg(normalizedVersion(version));

    const QFileInfo appDirectory(QCoreApplication::applicationDirPath());
    static const QRegularExpression packageDirectory(
        QStringLiteral(R"(^ArisPaint-\d+\.\d+\.\d+-Linux-x86_64$)"));
    if (!packageDirectory.match(appDirectory.fileName()).hasMatch()
        || !QFileInfo(QDir(appDirectory.absoluteFilePath()).filePath(
                QStringLiteral("LEIA-ME.txt"))).isFile())
        return {};
#else
    Q_UNUSED(assets);
    Q_UNUSED(version);
    return {};
#endif

    for (const QJsonValue &value : assets) {
        if (!value.isObject())
            continue;
        const QJsonObject asset = value.toObject();
        if (asset.value(QStringLiteral("name")).toString() == expectedName)
            return asset;
    }
    return {};
}

void UpdateManager::handleReleaseReply(QNetworkReply *reply)
{
    if (reply->error() != QNetworkReply::NoError)
        return; // Falha de rede: não interrompe o trabalho do usuário.

    const int status = reply->attribute(
        QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 200)
        return;

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(
        reply->readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return;

    const QJsonObject release = document.object();
    const QString version = release.value(QStringLiteral("tag_name")).toString();
    if (!isNewerVersion(version, QCoreApplication::applicationVersion()))
        return;

    const QString releaseUrl = release.value(QStringLiteral("html_url")).toString();
    if (!QUrl(releaseUrl).isValid()
        || !releaseUrl.startsWith(QStringLiteral(
            "https://github.com/CarlosCosta07-s/ArisPaint/releases/")))
        return;

    const QJsonObject asset = compatibleAsset(
        release.value(QStringLiteral("assets")).toArray(), version);
    offerUpdate(normalizedVersion(version), releaseUrl,
                release.value(QStringLiteral("body")).toString(), asset);
}

void UpdateManager::offerUpdate(const QString &version, const QString &releaseUrl,
                                const QString &notes, const QJsonObject &asset)
{
    m_latestVersion = version;
    m_releaseUrl = releaseUrl;
    m_releaseNotes = notes;
    m_downloadName = asset.value(QStringLiteral("name")).toString();
    m_expectedSize = asset.value(QStringLiteral("size")).toVariant().toLongLong();
    m_expectedDigest = asset.value(QStringLiteral("digest")).toString();

    const bool validAsset = isValidReleaseAsset(asset, m_downloadName);

    QMessageBox dialog(QApplication::activeWindow());
    dialog.setIcon(QMessageBox::Information);
    dialog.setWindowTitle(tr("Atualização do ArisPaint"));
    dialog.setText(tr("Uma nova versão do ArisPaint está disponível."));
    dialog.setInformativeText(
        tr("Versão instalada: %1\nNova versão: %2")
            .arg(QCoreApplication::applicationVersion(),
                 QStringLiteral("v") + version));

    if (validAsset) {
        dialog.setDetailedText(notes.trimmed().isEmpty()
            ? tr("Esta versão não inclui notas adicionais.")
            : notes);
        QPushButton *updateButton = dialog.addButton(
            tr("Baixar e instalar"), QMessageBox::AcceptRole);
        dialog.addButton(tr("Agora não"), QMessageBox::RejectRole);
        dialog.exec();
        if (dialog.clickedButton() == static_cast<QAbstractButton *>(updateButton))
            downloadAsset(asset);
        return;
    }

    dialog.setInformativeText(
        tr("A release existe, mas ainda não oferece um pacote compatível "
           "com esta instalação e uma verificação SHA-256 válida. "
           "A página da release será aberta para consulta."));
    QPushButton *openButton = dialog.addButton(
        tr("Abrir página da versão"), QMessageBox::AcceptRole);
    dialog.addButton(tr("Fechar"), QMessageBox::RejectRole);
    dialog.exec();
    if (dialog.clickedButton() == static_cast<QAbstractButton *>(openButton))
        QDesktopServices::openUrl(QUrl(releaseUrl));
}

void UpdateManager::downloadAsset(const QJsonObject &asset)
{
    const QString browserUrl = asset.value(
        QStringLiteral("browser_download_url")).toString();
    const QUrl url(browserUrl);
    if (!url.isValid() || url.scheme() != QStringLiteral("https")
        || !browserUrl.startsWith(QString::fromLatin1(ReleaseDownloadPrefix))) {
        showUpdateError(tr("O endereço do pacote de atualização não é confiável."),
                        m_releaseUrl);
        return;
    }

    m_downloadPath = QDir(updateCacheDirectory()).filePath(
        QStringLiteral("ArisPaint-%1-update-%2")
            .arg(m_latestVersion, m_downloadName));
    m_downloadCancelled = false;
    m_downloadError.clear();
    m_downloadBytesReceived = 0;

    m_outputFile = new QSaveFile(m_downloadPath, this);
    if (!m_outputFile->open(QIODevice::WriteOnly)) {
        delete m_outputFile;
        m_outputFile = nullptr;
        showUpdateError(tr("Não foi possível preparar o arquivo de atualização."));
        return;
    }

    m_progress = new QProgressDialog(
        tr("Baixando o ArisPaint v%1…").arg(m_latestVersion),
        tr("Cancelar"), 0, 100, QApplication::activeWindow());
    m_progress->setWindowTitle(tr("Atualização do ArisPaint"));
    m_progress->setWindowModality(Qt::WindowModal);
    m_progress->setMinimumDuration(250);
    m_progress->setAutoClose(false);
    m_progress->setAutoReset(false);
    m_progress->setValue(0);

    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/octet-stream");
    request.setRawHeader("User-Agent",
                         QByteArray("ArisPaint-Updater/") + ARISPAINT_VERSION);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);

    m_downloadReply = m_network->get(request);
    connect(m_progress, &QProgressDialog::canceled, this, [this] {
        m_downloadCancelled = true;
        if (m_downloadReply)
            m_downloadReply->abort();
    });
    connect(m_downloadReply, &QIODevice::readyRead, this, [this] {
        if (!m_downloadReply || !m_outputFile)
            return;
        constexpr qint64 ChunkSize = 64 * 1024;
        while (m_downloadReply && m_outputFile
               && m_downloadReply->bytesAvailable() > 0) {
            const QByteArray bytes = m_downloadReply->read(
                qMin(ChunkSize, m_downloadReply->bytesAvailable()));
            if (bytes.isEmpty())
                break;
            if (bytes.size() > m_expectedSize - m_downloadBytesReceived) {
                m_downloadError = tr("O servidor enviou mais dados do que o tamanho anunciado para o pacote.");
                m_downloadReply->abort();
                return;
            }
            if (m_outputFile->write(bytes) != bytes.size()) {
                m_downloadError = tr("Não foi possível gravar o pacote baixado.");
                m_downloadReply->abort();
                return;
            }
            m_downloadBytesReceived += bytes.size();
        }
    });
    connect(m_downloadReply, &QNetworkReply::downloadProgress, this,
            [this](qint64 received, qint64 total) {
        if (m_expectedSize > 0 && received > m_expectedSize) {
            m_downloadError = tr("O servidor enviou mais dados do que o tamanho anunciado para o pacote.");
            if (m_downloadReply)
                m_downloadReply->abort();
            return;
        }
        if (!m_progress)
            return;
        if (total > 0) {
            const qreal ratio = qreal(received) / qreal(total);
            m_progress->setValue(qBound(0, qRound(ratio * 100.0), 100));
        } else {
            m_progress->setRange(0, 0);
        }
    });
    connect(m_downloadReply, &QNetworkReply::finished, this, [this] {
        QNetworkReply *reply = m_downloadReply;
        m_downloadReply = nullptr;
        if (reply)
            finishDownload(reply);
        if (reply)
            reply->deleteLater();
    });
}

void UpdateManager::finishDownload(QNetworkReply *reply)
{
    if (m_progress) {
        m_progress->close();
        m_progress->deleteLater();
        m_progress = nullptr;
    }

    if (m_outputFile) {
        if (reply->error() == QNetworkReply::NoError
            && m_downloadError.isEmpty()) {
            constexpr qint64 ChunkSize = 64 * 1024;
            while (reply->bytesAvailable() > 0 && m_downloadError.isEmpty()) {
                const QByteArray remaining = reply->read(
                    qMin(ChunkSize, reply->bytesAvailable()));
                if (remaining.isEmpty())
                    break;
                if (remaining.size() > m_expectedSize - m_downloadBytesReceived) {
                    m_downloadError = tr("O servidor enviou mais dados do que o tamanho anunciado para o pacote.");
                    break;
                }
                if (m_outputFile->write(remaining) != remaining.size()) {
                    m_downloadError = tr("Não foi possível concluir a gravação do pacote.");
                    break;
                }
                m_downloadBytesReceived += remaining.size();
            }
        }
        if (reply->error() != QNetworkReply::NoError || !m_downloadError.isEmpty()
            || !m_outputFile->commit()) {
            m_outputFile->cancelWriting();
            QFile::remove(m_downloadPath);
            delete m_outputFile;
            m_outputFile = nullptr;
            if (!m_downloadCancelled)
                showUpdateError(m_downloadError.isEmpty()
                    ? tr("O download da atualização falhou: %1").arg(reply->errorString())
                    : m_downloadError, m_releaseUrl);
            return;
        }
        delete m_outputFile;
        m_outputFile = nullptr;
    }

    if (m_downloadCancelled) {
        QFile::remove(m_downloadPath);
        return;
    }

    QFile downloaded(m_downloadPath);
    if (!downloaded.open(QIODevice::ReadOnly)
        || downloaded.size() != m_expectedSize) {
        QFile::remove(m_downloadPath);
        showUpdateError(tr("O pacote baixado está incompleto ou tem tamanho inesperado."),
                        m_releaseUrl);
        return;
    }

    QCryptographicHash hasher(QCryptographicHash::Sha256);
    while (!downloaded.atEnd()) {
        const QByteArray chunk = downloaded.read(1024 * 1024);
        if (chunk.isEmpty() && downloaded.error() != QFile::NoError) {
            downloaded.close();
            QFile::remove(m_downloadPath);
            showUpdateError(tr("Não foi possível ler o pacote para verificar sua integridade."),
                            m_releaseUrl);
            return;
        }
        hasher.addData(chunk);
    }
    const QByteArray digest = hasher.result().toHex();
    const QByteArray expected = m_expectedDigest.mid(7).toLatin1().toLower();
    downloaded.close();
    if (digest.toLower() != expected) {
        QFile::remove(m_downloadPath);
        showUpdateError(tr("A verificação SHA-256 do pacote falhou. "
                           "A atualização foi bloqueada."),
                        m_releaseUrl);
        return;
    }

    applyDownloadedUpdate();
}

bool UpdateManager::closeWindowsForUpdate()
{
    m_previousQuitOnLastWindowClosed = QApplication::quitOnLastWindowClosed();
    QApplication::setQuitOnLastWindowClosed(false);
    QCoreApplication::instance()->setProperty("arispaint/updateShutdown", true);
    QApplication::closeAllWindows();
    QCoreApplication::processEvents();

    // Ao fechar o editor vindo da biblioteca, a galeria é mostrada novamente.
    // Ela não contém alterações pendentes e também deve ser fechada para que
    // o auxiliar possa aguardar a saída completa do processo.
    for (QWidget *window : QApplication::topLevelWidgets()) {
        if (window && window->isVisible()
            && QByteArray(window->metaObject()->className()) == "LibraryWindow")
            window->close();
    }
    QCoreApplication::processEvents();

    for (QWidget *window : QApplication::topLevelWidgets()) {
        if (window && window->isVisible()) {
            restoreWindowState();
            QMessageBox::information(
                QApplication::activeWindow(), tr("Atualização adiada"),
                tr("Uma janela permaneceu aberta. Salve ou feche o desenho "
                   "para concluir a atualização."));
            return false;
        }
    }
    return true;
}

void UpdateManager::restoreWindowState()
{
    QCoreApplication::instance()->setProperty("arispaint/updateShutdown", false);
    QApplication::setQuitOnLastWindowClosed(m_previousQuitOnLastWindowClosed);
}

void UpdateManager::finishApplicationForUpdate()
{
    restoreWindowState();
    QApplication::quit();
}

void UpdateManager::applyDownloadedUpdate()
{
    const QString appDirectory = QCoreApplication::applicationDirPath();
    QStringList helperArguments;
    QString program;

#ifdef Q_OS_WIN
    const bool installedWithSetup = QFileInfo(
        QDir(appDirectory).filePath(QStringLiteral("unins000.exe"))).isFile();

    QString helperPath;

    if (installedWithSetup) {
        // O instalador fecha e substitui os arquivos; o próprio pacote inicia
        // novamente o aplicativo depois que a instalação silenciosa termina.
        program = m_downloadPath;
        helperArguments = {
            QStringLiteral("/VERYSILENT"),
            QStringLiteral("/SUPPRESSMSGBOXES"),
            QStringLiteral("/NORESTART"),
            QStringLiteral("/CLOSEAPPLICATIONS"),
            QStringLiteral("/DIR=\"%1\"").arg(QDir::toNativeSeparators(appDirectory))
        };
    } else {
        if (!directoryIsWritable(QFileInfo(appDirectory).absolutePath())) {
            showUpdateError(tr("A pasta da versão portátil não permite gravação. "
                               "Atualize manualmente na página da release."),
                            m_releaseUrl);
            return;
        }
        const QString script = QString::fromLatin1(R"PS(
param([int]$ParentProcessId, [string]$Archive, [string]$Target, [string]$Version)
$ErrorActionPreference = 'Stop'
$Target = [IO.Path]::GetFullPath($Target)
$Parent = Split-Path -Parent $Target
$stage = Join-Path $Parent ('.arispaint-update-' + [guid]::NewGuid().ToString('N'))
$backup = $Target + '.backup-' + (Get-Date -Format 'yyyyMMdd-HHmmss')
$targetMoved = $false
$logDirectory = Join-Path $env:LOCALAPPDATA 'ArisPaint'
$logPath = Join-Path $logDirectory 'update.log'
try {
    $process = Get-Process -Id $ParentProcessId -ErrorAction SilentlyContinue
    if ($process) { $process.WaitForExit() }
    New-Item -ItemType Directory -Path $stage | Out-Null
    Expand-Archive -LiteralPath $Archive -DestinationPath $stage -Force
    if (!(Test-Path -LiteralPath (Join-Path $stage 'ArisPaint.exe'))) {
        throw 'O pacote não contém ArisPaint.exe na raiz.'
    }
    if (!(Test-Path -LiteralPath $Target)) {
        throw 'A pasta da versão portátil não foi encontrada.'
    }
    Rename-Item -LiteralPath $Target -NewName (Split-Path -Leaf $backup)
    $targetMoved = $true
    try {
        Move-Item -LiteralPath $stage -Destination $Target
        $stage = $null
    } catch {
        if ($targetMoved -and !(Test-Path -LiteralPath $Target)) {
            Move-Item -LiteralPath $backup -Destination $Target
            $targetMoved = $false
        }
        throw
    }
    try {
        Start-Process -FilePath (Join-Path $Target 'ArisPaint.exe')
    } catch {
        $failed = $Target + '.failed-' + (Get-Date -Format 'yyyyMMdd-HHmmss')
        Move-Item -LiteralPath $Target -Destination $failed
        Move-Item -LiteralPath $backup -Destination $Target
        $targetMoved = $false
        throw
    }
} catch {
    New-Item -ItemType Directory -Force -Path $logDirectory | Out-Null
    ('Falha ao atualizar para ' + $Version + ': ' + $_.Exception.Message) |
        Out-File -LiteralPath $logPath -Append -Encoding utf8
    try {
        Add-Type -AssemblyName System.Windows.Forms
        [System.Windows.Forms.MessageBox]::Show(
            ('O ArisPaint não pôde ser atualizado automaticamente. ' +
             'A instalação anterior foi preservada quando possível. ' +
             [Environment]::NewLine + $_.Exception.Message),
            'Atualização do ArisPaint',
            [System.Windows.Forms.MessageBoxButtons]::OK,
            [System.Windows.Forms.MessageBoxIcon]::Warning) | Out-Null
    } catch {}
} finally {
    if ($stage -and (Test-Path -LiteralPath $stage)) {
        Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
    }
}

)PS");
        helperPath = QDir(applicationDataDirectory()).filePath(
            QStringLiteral("ApplyArisPaintUpdate.ps1"));
        if (!writeTextFile(helperPath, script)) {
            showUpdateError(tr("Não foi possível preparar o auxiliar de atualização."));
            return;
        }
        program = QStringLiteral("powershell.exe");
        helperArguments = {
            QStringLiteral("-NoProfile"),
            QStringLiteral("-NonInteractive"),
            QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"),
            QStringLiteral("-WindowStyle"), QStringLiteral("Hidden"),
            QStringLiteral("-File"), helperPath,
            QString::number(QCoreApplication::applicationPid()),
            m_downloadPath, appDirectory, m_latestVersion
        };
    }
#elif defined(Q_OS_LINUX)
    const QFileInfo appInfo(appDirectory);
    static const QRegularExpression packageDirectory(
        QStringLiteral(R"(^ArisPaint-\d+\.\d+\.\d+-Linux-x86_64$)"));
    if (!packageDirectory.match(appInfo.fileName()).hasMatch()
        || !QFileInfo(QDir(appDirectory).filePath(
                QStringLiteral("LEIA-ME.txt"))).isFile()) {
        showUpdateError(
            tr("A atualização automática do Linux só é compatível com o pacote "
               "extraído oficial. Abra a release para atualizar esta instalação."),
            m_releaseUrl);
        return;
    }
    if (!directoryIsWritable(appDirectory)) {
        showUpdateError(
            tr("A pasta do ArisPaint não permite gravação para esta conta. "
               "Mantenha seus desenhos e atualize o pacote manualmente na pasta "
               "de instalação."),
            m_releaseUrl);
        return;
    }

    const QString script = QString::fromLatin1(R"SH(
#!/bin/sh
set -eu
PID="$1"
ARCHIVE="$2"
TARGET="$3"
VERSION="$4"
PARENT="$(dirname "$TARGET")"
LOG_DIR="${XDG_STATE_HOME:-$HOME/.local/state}/ArisPaint"
LOG="$LOG_DIR/update.log"
STAGE=""
fail() {
    mkdir -p "$LOG_DIR"
    printf '%s\n' "Falha ao atualizar ArisPaint $VERSION: $1" >> "$LOG"
    if command -v zenity >/dev/null 2>&1; then
        zenity --error --title="Atualização do ArisPaint" --text="$1" >/dev/null 2>&1 || true
    elif command -v kdialog >/dev/null 2>&1; then
        kdialog --error "$1" --title "Atualização do ArisPaint" >/dev/null 2>&1 || true
    fi
    exit 1
}
while kill -0 "$PID" 2>/dev/null; do sleep 0.25; done
STAGE="$(mktemp -d "$PARENT/.arispaint-update.XXXXXX")" || fail "Não foi possível criar a pasta temporária ao lado da instalação."
trap 'rm -rf "$STAGE"' EXIT
tar -xzf "$ARCHIVE" -C "$STAGE" || fail "O pacote baixado não pôde ser extraído."
ROOT="$(find "$STAGE" -mindepth 1 -maxdepth 1 -type d -name 'ArisPaint-*-Linux-x86_64' -print -quit)"
[ -n "$ROOT" ] || fail "A estrutura do pacote Linux é inválida."
[ -x "$ROOT/ArisPaint" ] || fail "O executável não foi encontrado no pacote."
[ -f "$ROOT/LEIA-ME.txt" ] || fail "O pacote não contém o marcador de instalação."
BACKUP="${TARGET}.backup-$(date +%Y%m%d-%H%M%S)-$$"
mv "$TARGET" "$BACKUP" || fail "Não foi possível guardar a instalação anterior."
if ! mv "$ROOT" "$TARGET"; then
    mv "$BACKUP" "$TARGET" || true
    fail "A nova versão não pôde ser colocada no lugar da anterior."
fi
if ! chmod +x "$TARGET/ArisPaint"; then
    mv "$TARGET" "${TARGET}.failed" || true
    mv "$BACKUP" "$TARGET" || true
    fail "Não foi possível preparar o executável atualizado; a instalação anterior foi restaurada."
fi
nohup "$TARGET/ArisPaint" >/dev/null 2>&1 &

)SH");
    const QString helperPath = QDir(applicationDataDirectory()).filePath(
        QStringLiteral("apply-arispaint-update.sh"));
    if (!writeTextFile(helperPath, script, QFileDevice::ReadOwner
                       | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
        showUpdateError(tr("Não foi possível preparar o auxiliar de atualização."));
        return;
    }
    program = QStringLiteral("/bin/sh");
    helperArguments = {
        helperPath,
        QString::number(QCoreApplication::applicationPid()),
        m_downloadPath, appDirectory, m_latestVersion
    };
#else
    showUpdateError(tr("Esta plataforma ainda não possui instalação automática."),
                    m_releaseUrl);
    return;
#endif

    if (!closeWindowsForUpdate())
        return;

    const bool started = QProcess::startDetached(program, helperArguments);
    if (!started) {
        restoreWindowState();
        showUpdateError(tr("Não foi possível iniciar o instalador auxiliar. "
                           "A versão atual foi mantida."),
                        m_releaseUrl);
        return;
    }
    finishApplicationForUpdate();
}

void UpdateManager::showUpdateError(const QString &message,
                                    const QString &releaseUrl)
{
    QMessageBox dialog(QApplication::activeWindow());
    dialog.setIcon(QMessageBox::Warning);
    dialog.setWindowTitle(tr("Atualização do ArisPaint"));
    dialog.setText(message);
    if (!releaseUrl.isEmpty()) {
        QPushButton *openButton = dialog.addButton(
            tr("Abrir página da versão"), QMessageBox::ActionRole);
        dialog.addButton(tr("Fechar"), QMessageBox::RejectRole);
        dialog.exec();
        if (dialog.clickedButton() == static_cast<QAbstractButton *>(openButton))
            QDesktopServices::openUrl(QUrl(releaseUrl));
    } else {
        dialog.setStandardButtons(QMessageBox::Ok);
        dialog.exec();
    }
}
