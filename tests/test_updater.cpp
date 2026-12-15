#include "ui/UpdateManager.h"

#include <QtTest>

class UpdateManagerTests final : public QObject
{
    Q_OBJECT

private slots:
    void recognizesNewerPatch();
    void comparesNumericVersionParts();
    void treatsEqualOrOlderVersionsAsCurrent();
    void rejectsPrereleaseAndMalformedTags();
    void acceptsReleaseAssetWithTrustedMetadata();
    void rejectsReleaseAssetsWithUnsafeOrInconsistentMetadata();
};

void UpdateManagerTests::recognizesNewerPatch()
{
    QVERIFY(UpdateManager::isNewerVersion(QStringLiteral("v0.2.6"),
                                          QStringLiteral("0.2.5")));
}

void UpdateManagerTests::comparesNumericVersionParts()
{
    QVERIFY(UpdateManager::isNewerVersion(QStringLiteral("0.10.0"),
                                          QStringLiteral("0.9.9")));
    QVERIFY(UpdateManager::isNewerVersion(QStringLiteral("1.0.0"),
                                          QStringLiteral("0.99.99")));
}

void UpdateManagerTests::treatsEqualOrOlderVersionsAsCurrent()
{
    QVERIFY(!UpdateManager::isNewerVersion(QStringLiteral("0.2.5"),
                                           QStringLiteral("0.2.5")));
    QVERIFY(!UpdateManager::isNewerVersion(QStringLiteral("0.2.4"),
                                           QStringLiteral("0.2.5")));
}

void UpdateManagerTests::rejectsPrereleaseAndMalformedTags()
{
    QVERIFY(!UpdateManager::isNewerVersion(QStringLiteral("0.2.6-rc.1"),
                                           QStringLiteral("0.2.5")));
    QVERIFY(!UpdateManager::isNewerVersion(QStringLiteral("v0.2"),
                                           QStringLiteral("0.2.5")));
    QVERIFY(!UpdateManager::isNewerVersion(QStringLiteral("latest"),
                                           QStringLiteral("0.2.5")));
}

void UpdateManagerTests::acceptsReleaseAssetWithTrustedMetadata()
{
    QJsonObject asset;
    asset.insert(QStringLiteral("name"), QStringLiteral("ArisPaint-Setup.exe"));
    asset.insert(QStringLiteral("size"), 2048.0);
    asset.insert(QStringLiteral("digest"),
                 QStringLiteral("sha256:") + QString(64, QLatin1Char('a')));
    asset.insert(QStringLiteral("browser_download_url"),
        QStringLiteral("https://github.com/CarlosCosta07-s/ArisPaint/releases/download/v0.2.5/ArisPaint-Setup.exe"));

    QVERIFY(UpdateManager::isValidReleaseAsset(
        asset, QStringLiteral("ArisPaint-Setup.exe")));
}

void UpdateManagerTests::rejectsReleaseAssetsWithUnsafeOrInconsistentMetadata()
{
    QJsonObject asset;
    asset.insert(QStringLiteral("name"), QStringLiteral("ArisPaint-Setup.exe"));
    asset.insert(QStringLiteral("size"), 2048.0);
    asset.insert(QStringLiteral("digest"),
                 QStringLiteral("sha256:") + QString(64, QLatin1Char('b')));
    asset.insert(QStringLiteral("browser_download_url"),
        QStringLiteral("https://github.com/CarlosCosta07-s/ArisPaint/releases/download/v0.2.5/ArisPaint-Setup.exe"));

    QVERIFY(!UpdateManager::isValidReleaseAsset(
        asset, QStringLiteral("ArisPaint-Portable.zip")));

    QJsonObject invalid = asset;
    invalid.insert(QStringLiteral("size"), 0.0);
    QVERIFY(!UpdateManager::isValidReleaseAsset(
        invalid, QStringLiteral("ArisPaint-Setup.exe")));

    invalid = asset;
    invalid.insert(QStringLiteral("size"), 1024.0 * 1024.0 * 1024.0 + 1.0);
    QVERIFY(!UpdateManager::isValidReleaseAsset(
        invalid, QStringLiteral("ArisPaint-Setup.exe")));

    invalid = asset;
    invalid.insert(QStringLiteral("digest"), QStringLiteral("sha256:abcd"));
    QVERIFY(!UpdateManager::isValidReleaseAsset(
        invalid, QStringLiteral("ArisPaint-Setup.exe")));

    invalid = asset;
    invalid.insert(QStringLiteral("browser_download_url"),
        QStringLiteral("http://github.com/CarlosCosta07-s/ArisPaint/releases/download/v0.2.5/ArisPaint-Setup.exe"));
    QVERIFY(!UpdateManager::isValidReleaseAsset(
        invalid, QStringLiteral("ArisPaint-Setup.exe")));

    invalid = asset;
    invalid.insert(QStringLiteral("browser_download_url"),
        QStringLiteral("https://github.com.example.invalid/CarlosCosta07-s/ArisPaint/releases/download/v0.2.5/ArisPaint-Setup.exe"));
    QVERIFY(!UpdateManager::isValidReleaseAsset(
        invalid, QStringLiteral("ArisPaint-Setup.exe")));

    invalid = asset;
    invalid.insert(QStringLiteral("browser_download_url"),
        QStringLiteral("https://github.com/CarlosCosta07-s/ArisPaint/releases/download/v0.2.5/Outro.exe"));
    QVERIFY(!UpdateManager::isValidReleaseAsset(
        invalid, QStringLiteral("ArisPaint-Setup.exe")));
}

QTEST_GUILESS_MAIN(UpdateManagerTests)
#include "test_updater.moc"
