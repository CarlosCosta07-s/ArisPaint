#include "core/AutoSave.h"

#include "core/AtomicFile.h"

#include "core/Document.h"
#include "core/FileIO.h"
#include "core/ProcessRecorder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUuid>

namespace {
QString lockPath(const QString &path) { return path + QStringLiteral(".lock"); }
}

AutoSave::AutoSave(Document *doc, const QString &folder, QObject *parent,
                   ProcessRecorder *recorder)
    : QObject(parent), m_doc(doc), m_recorder(recorder)
{
    QDir().mkpath(folder);
    m_path = QDir(folder).filePath(
        QStringLiteral("recuperacao-%1.aris").arg(QUuid::createUuid().toString(QUuid::Id128)));
    m_lock = std::make_unique<QLockFile>(lockPath(m_path));
    m_lock->setStaleLockTime(0); // só é considerada abandonada se o processo morreu
    m_lockAcquired = m_lock->tryLock(0);

    connect(doc->undoStack(), &QUndoStack::indexChanged, this, [this] { m_changed = true; });
    connect(doc->undoStack(), &QUndoStack::cleanChanged, this, [this](bool clean) {
        if (!clean || !m_doc || m_doc->undoHistoryTrimming())
            return;
        m_changed = false;
        // Um undo pode deixar o desenho limpo, mas o Speedpaint ainda contém
        // operações que precisam sobreviver a uma queda do aplicativo.
        if (!m_recordingChanged && !m_forceSave)
            remove();
    });
    connect(doc, &Document::undoHistoryTrimmed, this, [this](int) {
        // A reconstrução do histórico pode emitir sinais transitórios; só o estado
        // consolidado decide se a cópia de recuperação ainda é necessária.
        if (m_doc && m_doc->undoStack()->isClean()) {
            m_changed = false;
            if (!m_recordingChanged && !m_forceSave)
                remove();
        }
    });
    connect(doc, &Document::replaced, this, [this] { remove(); });
}

void AutoSave::markRecordingChanged()
{
    if (m_recorder)
        m_recordingChanged = true;
}

void AutoSave::markRecoveryChanged()
{
    m_forceSave = true;
    m_changed = true;
}

bool AutoSave::saveNow(QString *error)
{
    if (!m_doc)
        return false;
    const bool documentChanged = m_changed && !m_doc->undoStack()->isClean();
    if (!documentChanged && !m_recordingChanged && !m_forceSave)
        return false;
    if (!m_lockAcquired) {
        if (error)
            *error = tr("Não foi possível proteger o arquivo de recuperação desta sessão.");
        return false;
    }

    const QString archivePath = m_path + QStringLiteral(".speedpaint");
    const QString pendingArchivePath = archivePath + QStringLiteral(".pending");
    const bool hasSpeedpaint = m_recorder && m_recorder->frameCount() > 1;
    if (m_recorder && hasSpeedpaint
        && !m_recorder->saveArchive(pendingArchivePath, error))
        return false;

    // O arquivo auxiliar é preparado antes do projeto. Só depois do projeto
    // estar salvo o auxiliar antigo é substituído pelo novo, evitando que uma
    // falha na escrita do desenho deixe um vídeo parcialmente atualizado.
    if (!FileIO::saveProject(*m_doc, m_path, error)) {
        // Preserve o arquivo completo preparado para uma nova tentativa ou
        // para recuperação, mesmo quando o snapshot do projeto falha.
        return false;
    }

    if (m_recorder) {
        if (hasSpeedpaint) {
            if (!AtomicFile::replaceFromFile(pendingArchivePath, archivePath, error)) {
                // Preserve o arquivo completo preparado: ele pode ser a única
                // cópia válida caso o arquivo principal esteja danificado.
                return false;
            }
        } else {
            if (QFileInfo::exists(pendingArchivePath)
                && !QFile::remove(pendingArchivePath)) {
                if (error)
                    *error = tr("Não foi possível remover o Speedpaint temporário da recuperação.");
                return false;
            }
            if (QFileInfo::exists(archivePath) && !QFile::remove(archivePath)) {
                if (error)
                    *error = tr("Não foi possível remover o Speedpaint antigo da recuperação.");
                return false;
            }
        }
    }

    m_changed = false;
    m_recordingChanged = false;
    m_forceSave = false;
    return true;
}

void AutoSave::remove()
{
    // Nunca remova um arquivo sem possuir a trava correspondente.
    if (m_lockAcquired) {
        QFile::remove(m_path);
        QFile::remove(m_path + QStringLiteral(".speedpaint"));
        QFile::remove(m_path + QStringLiteral(".speedpaint.pending"));
    }
    m_changed = true;
    m_recordingChanged = false;
    m_forceSave = false;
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
    // A lista de órfãos pode ficar desatualizada entre a descoberta e a ação.
    // Reivindique a trava de novo para não apagar uma recuperação recém-assumida.
    QLockFile lock(lockPath(path));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0))
        return;
    QFile::remove(path);
    QFile::remove(path + QStringLiteral(".speedpaint"));
    QFile::remove(path + QStringLiteral(".speedpaint.pending"));
    // O destrutor da trava remove seu próprio arquivo de lock.
}
