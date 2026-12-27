#pragma once

#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QString>
#include <QtGlobal>

namespace AtomicFile {

// Replace a destination with a prepared file without deleting the previous
// destination until the replacement has been fully written and committed.
inline bool replaceFromFile(const QString &preparedPath, const QString &destinationPath,
                            QString *error = nullptr)
{
    const QFileInfo preparedInfo(preparedPath);
    const QFileInfo destinationInfo(destinationPath);
    const QString preparedCanonicalPath = preparedInfo.canonicalFilePath();
    const QString destinationCanonicalPath = destinationInfo.canonicalFilePath();
#ifdef Q_OS_WIN
    constexpr Qt::CaseSensitivity pathCaseSensitivity = Qt::CaseInsensitive;
#else
    constexpr Qt::CaseSensitivity pathCaseSensitivity = Qt::CaseSensitive;
#endif
    if (!preparedCanonicalPath.isEmpty() && !destinationCanonicalPath.isEmpty()
        && QString::compare(preparedCanonicalPath, destinationCanonicalPath,
                            pathCaseSensitivity) == 0) {
        if (error) {
            *error = QStringLiteral(
                "O arquivo preparado e o destino não podem ser o mesmo arquivo.");
        }
        return false;
    }

    QFile source(preparedPath);
    if (!source.open(QIODevice::ReadOnly)) {
        if (error)
            *error = source.errorString();
        return false;
    }

    const qint64 expectedBytes = source.size();
    if (expectedBytes <= 0) {
        if (error)
            *error = QStringLiteral("O arquivo preparado está vazio ou tem tamanho inválido.");
        return false;
    }

    QSaveFile destination(destinationPath);
    if (!destination.open(QIODevice::WriteOnly)) {
        if (error)
            *error = destination.errorString();
        return false;
    }

    qint64 copiedBytes = 0;
    while (copiedBytes < expectedBytes) {
        const QByteArray block = source.read(qMin<qint64>(
            1024 * 1024, expectedBytes - copiedBytes));
        if (block.isEmpty()) {
            if (error) {
                *error = source.errorString().isEmpty()
                    ? QStringLiteral("O arquivo preparado foi interrompido.")
                    : source.errorString();
            }
            destination.cancelWriting();
            return false;
        }

        qint64 writtenBytes = 0;
        while (writtenBytes < block.size()) {
            const qint64 written = destination.write(
                block.constData() + writtenBytes, block.size() - writtenBytes);
            if (written <= 0) {
                if (error)
                    *error = destination.errorString();
                destination.cancelWriting();
                return false;
            }
            writtenBytes += written;
        }
        copiedBytes += block.size();
    }

    if (!destination.commit()) {
        if (error)
            *error = destination.errorString();
        return false;
    }

    source.close();
    QFile::remove(preparedPath);
    return true;
}

} // namespace AtomicFile
