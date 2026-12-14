#include "core/AutoSave.h"

#include "core/Document.h"
#include "core/FileIO.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTimer>
#include <QUuid>

namespace {
QString lockPath(const QString &path) { return path + QStringLiteral(".lock"); }
}

AutoSave::AutoSave(Document *doc, const QString &folder, QObject *parent)
    : QObject(parent), m_doc(doc)
{
    QDir().mkpath(folder);
    m_path = QDir(folder).filePath(
        QStringLiteral("recuperacao-%1.aris").arg(QUuid::createUuid().toString(QUuid::Id128)));
    m_lock = std::make_unique<QLockFile>(lockPath(m_path));
    m_lock->setStaleLockTime(0); // só é considerada abandonada se o processo morreu
    m_lock->tryLock(0);

    connect(doc->undoStack(), &QUndoStack::indexChanged, this, [this] { m_changed = true; });
    connect(doc->undoStack(), &QUndoStack::cleanChanged, this, [this](bool clean) {
        if (!clean)
            return;
        // clear() pode marcar a pilha limpa momentaneamente durante a limitação
        // do histórico; confira o estado final depois que a reconstrução terminar.
        QTimer::singleShot(0, this, [this] {
            if (m_doc && m_doc->undoStack()->isClean())
                remove();
        });
    });
    connect(doc, &Document::replaced, this, [this] { remove(); });
}

bool AutoSave::saveNow(QString *error)
{
    if (m_doc->undoStack()->isClean() || !m_changed)
        return false;
    if (!FileIO::saveProject(*m_doc, m_path, error))
        return false;
    m_changed = false;
    return true;
}

void AutoSave::remove()
{
    QFile::remove(m_path);
    m_changed = true;
}

QStringList AutoSave::orphans(const QString &folder)
{
    QStringList result;
    const QFileInfoList files = QDir(folder).entryInfoList(
        {QStringLiteral("recuperacao-*.aris")}, QDir::Files, QDir::Time);
    for (const QFileInfo &file : files) {
        QLockFile lock(lockPath(file.absoluteFilePath()));
        lock.setStaleLockTime(0);
        if (lock.tryLock(0)) // ninguém vivo é dono deste arquivo
            result.append(file.absoluteFilePath());
    }
    return result;
}

void AutoSave::discard(const QString &path)
{
    QFile::remove(path);
    QFile::remove(lockPath(path));
}
