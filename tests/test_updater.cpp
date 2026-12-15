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

QTEST_GUILESS_MAIN(UpdateManagerTests)
#include "test_updater.moc"
