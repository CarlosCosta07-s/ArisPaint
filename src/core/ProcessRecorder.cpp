#include "core/ProcessRecorder.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDataStream>
#include <QFile>
#include <QPainter>
#include <QSaveFile>
#include <QImageReader>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>
#include <algorithm>
#include <iterator>
#include <limits>
#include <utility>

namespace {
constexpr quint32 ArchiveMagic = 0x53504452; // "SPDR"
constexpr quint32 ArchiveChecksumVersion = 8;
constexpr quint32 ArchiveVersion = ArchiveChecksumVersion;
constexpr int ArchiveChecksumBytes = 32; // SHA-256
constexpr quint32 TimelineMarkerArchiveVersion = 4;
constexpr quint32 TimelineMarkerColorArchiveVersion = 5;
constexpr quint32 TimelineMarkerGroupArchiveVersion = 6;
constexpr quint32 TimelineMarkerShortcutArchiveVersion = 7;
constexpr quint32 ProjectSnapshotArchiveVersion = 3;
constexpr quint32 TimestampedArchiveVersion = 2;
constexpr quint32 LegacyArchiveVersion = 1;
constexpr qint64 LegacyFrameIntervalMs = 125;
constexpr qint64 MaxArchiveBytes = 256LL * 1024 * 1024;
constexpr qint64 MaxArchiveSafetyMarginBytes = 1024LL * 1024;
constexpr qint64 MaxProjectSnapshotBytes = 16LL * 1024 * 1024;
constexpr qint64 MaxSingleProjectSnapshotBytes = 8LL * 1024 * 1024;
constexpr int MaxProjectSnapshots = 64;
constexpr int MaxFrameBytes = 8 * 1024 * 1024;
constexpr int MaxTimelineMarkers = 256;
constexpr int MaxTimelineMarkerLabelLength = 64;
constexpr int MaxTimelineMarkerLabelBytes = 256;
constexpr int MaxTimelineMarkerGroupLength = 48;
constexpr int MaxTimelineMarkerGroupBytes = 192;
constexpr int MaxTimelineMarkerShortcutLength = 64;
constexpr int MaxTimelineMarkerShortcutBytes = 128;

bool normalizeTimelineMarkerGroup(const QString &group, QString *normalized)
{
    if (!normalized)
        return false;
    *normalized = group.trimmed();
    if (normalized->size() > MaxTimelineMarkerGroupLength
        || normalized->toUtf8().size() > MaxTimelineMarkerGroupBytes) {
        return false;
    }
    for (QChar character : *normalized) {
        if (!character.isPrint())
            return false;
    }
    return true;
}

bool normalizeTimelineMarkerShortcut(const QString &shortcut, QString *normalized)
{
    if (!normalized)
        return false;
    *normalized = shortcut.trimmed();
    if (normalized->size() > MaxTimelineMarkerShortcutLength
        || normalized->toUtf8().size() > MaxTimelineMarkerShortcutBytes) {
        return false;
    }
    for (QChar character : *normalized) {
        if (!character.isPrint())
            return false;
    }
    return true;
}

QString normalizedTimelineMarkerLabel(const QString &label)
{
    const QString normalized = label.trimmed();
    if (normalized.isEmpty() || normalized.size() > MaxTimelineMarkerLabelLength
        || normalized.toUtf8().size() > MaxTimelineMarkerLabelBytes) {
        return {};
    }
    for (QChar character : normalized) {
        if (!character.isPrint())
            return {};
    }
    return normalized;
}

QByteArray archivePayloadChecksum(const QByteArray &payload, qint64 timestampMs)
{
    QByteArray timestampBytes;
    QDataStream timestampStream(&timestampBytes, QIODevice::WriteOnly);
    timestampStream.setVersion(QDataStream::Qt_6_4);
    timestampStream << timestampMs;

    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(payload);
    hash.addData(timestampBytes);
    return hash.result();
}

bool fail(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}
}

void ProcessRecorder::addFrame(const QImage &image, qint64 timestampMs, bool preserveFrame)
{
    if (image.isNull())
        return;
    // A compactação reduz o custo de capturas periódicas, mas não pode descartar
    // o estado exato que conclui um traço ou outra operação do usuário.
    if (!preserveFrame && !m_frames.isEmpty() && ++m_skipped < m_stride)
        return;
    m_skipped = 0;

    const bool firstFrame = m_frames.isEmpty();
    QSize frameSize = m_size;
    if (firstFrame) {
        frameSize = image.size();
        if (frameSize.width() > MaxSide || frameSize.height() > MaxSide)
            frameSize.scale(MaxSide, MaxSide, Qt::KeepAspectRatio);
        // Muitos reprodutores exigem dimensões pares.
        frameSize = QSize(qMax(2, frameSize.width() & ~1),
                          qMax(2, frameSize.height() & ~1));
    }

    QImage frame(frameSize, QImage::Format_RGB32);
    frame.fill(Qt::white);
    const QImage scaled = image.scaled(frameSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPainter p(&frame);
    p.drawImage((frameSize.width() - scaled.width()) / 2,
               (frameSize.height() - scaled.height()) / 2, scaled);
    p.end();

    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    buffer.open(QIODevice::WriteOnly);
    if (!frame.save(&buffer, "JPG", 88))
        return;
    // Um único quadro também precisa caber no orçamento, caso contrário não
    // existe compactação capaz de tornar a gravação válida.
    if (jpeg.size() > m_maxBytes)
        return;
    // Capturas periódicas idênticas não acrescentam informação visual.
    // Nos limites explícitos de uma operação, porém, o quadro repetido ancora
    // o snapshot editável daquela etapa em um timestamp próprio.
    if (!preserveFrame && !m_frames.isEmpty() && m_frames.constLast() == jpeg)
        return;

    if (firstFrame)
        m_size = frameSize;

    if (m_timestampsMs.isEmpty()) {
        // Os tempos recebidos podem usar o relógio da sessão; o arquivo guarda
        // uma linha do tempo relativa ao primeiro quadro.
        m_timestampOriginMs = timestampMs >= 0 ? timestampMs : 0;
        timestampMs = 0;
    } else if (timestampMs < 0) {
        const qint64 previous = m_timestampsMs.constLast();
        if (previous > std::numeric_limits<qint64>::max() - LegacyFrameIntervalMs)
            return;
        timestampMs = previous + LegacyFrameIntervalMs;
    } else {
        timestampMs = qMax<qint64>(0, timestampMs - m_timestampOriginMs);
    }
    if (!m_timestampsMs.isEmpty() && timestampMs <= m_timestampsMs.constLast()) {
        const qint64 previous = m_timestampsMs.constLast();
        if (previous == std::numeric_limits<qint64>::max())
            return;
        timestampMs = previous + 1;
    }

    m_frames.append(jpeg);
    m_timestampsMs.append(timestampMs);
    m_totalBytes += jpeg.size();
    compactProjectSnapshots();

    if (m_frames.size() >= m_maxFrames || m_totalBytes > m_maxBytes)
        compactFrames();
}

bool ProcessRecorder::addProjectSnapshot(const QByteArray &projectData, qint64 timestampMs)
{
    if (projectData.isEmpty() || projectData.size() > MaxSingleProjectSnapshotBytes
        || m_frames.isEmpty() || m_timestampOriginMs < 0) {
        return false;
    }

    qint64 relativeTimestamp = timestampMs < 0
        ? m_timestampsMs.constLast()
        : qMax<qint64>(0, timestampMs - m_timestampOriginMs);
    relativeTimestamp = qMin(relativeTimestamp, m_timestampsMs.constLast());

    if (!m_projectSnapshots.isEmpty()) {
        const qint64 lastTimestamp = m_projectSnapshots.constLast().timestampMs;
        if (relativeTimestamp < lastTimestamp)
            return false;
        if (relativeTimestamp == lastTimestamp) {
            m_projectSnapshotBytes -= m_projectSnapshots.last().data.size();
            m_projectSnapshots.last().data = projectData;
            m_projectSnapshotBytes += projectData.size();
            compactProjectSnapshots();
            return !m_projectSnapshots.isEmpty()
                && m_projectSnapshots.constLast().timestampMs == relativeTimestamp;
        }
    }

    ProjectSnapshot snapshot;
    snapshot.data = projectData;
    snapshot.timestampMs = relativeTimestamp;
    m_projectSnapshots.append(std::move(snapshot));
    m_projectSnapshotBytes += projectData.size();
    compactProjectSnapshots();
    return !m_projectSnapshots.isEmpty()
        && m_projectSnapshots.constLast().timestampMs == relativeTimestamp;
}

QByteArray ProcessRecorder::projectSnapshotAtTime(qint64 timestampMs) const
{
    if (m_projectSnapshots.isEmpty()
        || timestampMs < m_projectSnapshots.constFirst().timestampMs) {
        return {};
    }

    const auto it = std::upper_bound(
        m_projectSnapshots.cbegin(), m_projectSnapshots.cend(), timestampMs,
        [](qint64 time, const ProjectSnapshot &snapshot) {
            return time < snapshot.timestampMs;
        });
    if (it == m_projectSnapshots.cbegin())
        return {};
    return std::prev(it)->data;
}

bool ProcessRecorder::hasProjectSnapshotAtTime(qint64 timestampMs) const
{
    if (m_projectSnapshots.isEmpty()
        || timestampMs < m_projectSnapshots.constFirst().timestampMs) {
        return false;
    }

    const auto it = std::upper_bound(
        m_projectSnapshots.cbegin(), m_projectSnapshots.cend(), timestampMs,
        [](qint64 time, const ProjectSnapshot &snapshot) {
            return time < snapshot.timestampMs;
        });
    return it != m_projectSnapshots.cbegin();
}

QVector<int> ProcessRecorder::projectSnapshotFrameIndices() const
{
    QVector<int> frameIndices;
    frameIndices.reserve(m_projectSnapshots.size());
    for (const ProjectSnapshot &snapshot : m_projectSnapshots) {
        const int frameIndex = frameIndexAtTime(snapshot.timestampMs);
        if (frameIndex >= 0
            && (frameIndices.isEmpty() || frameIndices.constLast() != frameIndex)) {
            frameIndices.append(frameIndex);
        }
    }
    return frameIndices;
}

bool ProcessRecorder::addTimelineMarker(
    qint64 timestampMs, const QString &label, quint32 colorRgba)
{
    const QString normalized = normalizedTimelineMarkerLabel(label);
    if (normalized.isEmpty() || m_frames.isEmpty() || timestampMs < 0
        || timestampMs > m_timestampsMs.constLast()
        || m_timelineMarkers.size() >= MaxTimelineMarkers) {
        return false;
    }

    const auto it = std::lower_bound(
        m_timelineMarkers.cbegin(), m_timelineMarkers.cend(), timestampMs,
        [](const ProcessTimelineMarker &marker, qint64 timestamp) {
            return marker.timestampMs < timestamp;
        });
    if (it != m_timelineMarkers.cend() && it->timestampMs == timestampMs)
        return false;

    const int index = int(std::distance(m_timelineMarkers.cbegin(), it));
    m_timelineMarkers.insert(
        index, ProcessTimelineMarker{timestampMs, normalized, colorRgba});
    return true;
}

bool ProcessRecorder::renameTimelineMarker(qint64 timestampMs, const QString &label)
{
    const QString normalized = normalizedTimelineMarkerLabel(label);
    if (normalized.isEmpty())
        return false;

    const auto it = std::lower_bound(
        m_timelineMarkers.begin(), m_timelineMarkers.end(), timestampMs,
        [](const ProcessTimelineMarker &marker, qint64 timestamp) {
            return marker.timestampMs < timestamp;
        });
    if (it == m_timelineMarkers.end() || it->timestampMs != timestampMs)
        return false;
    it->label = normalized;
    return true;
}

bool ProcessRecorder::setTimelineMarkerColor(qint64 timestampMs, quint32 colorRgba)
{
    const auto it = std::lower_bound(
        m_timelineMarkers.begin(), m_timelineMarkers.end(), timestampMs,
        [](const ProcessTimelineMarker &marker, qint64 timestamp) {
            return marker.timestampMs < timestamp;
        });
    if (it == m_timelineMarkers.end() || it->timestampMs != timestampMs)
        return false;
    it->colorRgba = colorRgba;
    return true;
}

bool ProcessRecorder::setTimelineMarkerGroup(qint64 timestampMs, const QString &group)
{
    QString normalized;
    if (!normalizeTimelineMarkerGroup(group, &normalized))
        return false;

    const auto it = std::lower_bound(
        m_timelineMarkers.begin(), m_timelineMarkers.end(), timestampMs,
        [](const ProcessTimelineMarker &marker, qint64 timestamp) {
            return marker.timestampMs < timestamp;
        });
    if (it == m_timelineMarkers.end() || it->timestampMs != timestampMs)
        return false;
    it->group = normalized;
    return true;
}

bool ProcessRecorder::setTimelineMarkerShortcut(
    qint64 timestampMs, const QString &shortcut)
{
    QString normalized;
    if (!normalizeTimelineMarkerShortcut(shortcut, &normalized))
        return false;

    const auto it = std::lower_bound(
        m_timelineMarkers.begin(), m_timelineMarkers.end(), timestampMs,
        [](const ProcessTimelineMarker &marker, qint64 timestamp) {
            return marker.timestampMs < timestamp;
        });
    if (it == m_timelineMarkers.end() || it->timestampMs != timestampMs)
        return false;

    if (!normalized.isEmpty()) {
        for (auto marker = m_timelineMarkers.cbegin();
             marker != m_timelineMarkers.cend(); ++marker) {
            if (marker != it && marker->shortcut == normalized)
                return false;
        }
    }
    it->shortcut = normalized;
    return true;
}

bool ProcessRecorder::renameTimelineGroup(
    const QString &currentGroup, const QString &newGroup)
{
    QString normalizedCurrent;
    QString normalizedNew;
    if (!normalizeTimelineMarkerGroup(currentGroup, &normalizedCurrent)
        || !normalizeTimelineMarkerGroup(newGroup, &normalizedNew)
        || normalizedCurrent.isEmpty() || normalizedNew.isEmpty()
        || normalizedCurrent == normalizedNew) {
        return false;
    }

    bool foundCurrent = false;
    for (const ProcessTimelineMarker &marker : std::as_const(m_timelineMarkers)) {
        if (marker.group == normalizedCurrent)
            foundCurrent = true;
        else if (marker.group == normalizedNew)
            return false;
    }
    if (!foundCurrent)
        return false;

    for (ProcessTimelineMarker &marker : m_timelineMarkers) {
        if (marker.group == normalizedCurrent)
            marker.group = normalizedNew;
    }
    return true;
}

bool ProcessRecorder::ungroupTimelineGroup(const QString &group)
{
    QString normalized;
    if (!normalizeTimelineMarkerGroup(group, &normalized) || normalized.isEmpty())
        return false;

    bool found = false;
    for (ProcessTimelineMarker &marker : m_timelineMarkers) {
        if (marker.group == normalized) {
            marker.group.clear();
            found = true;
        }
    }
    return found;
}

bool ProcessRecorder::removeTimelineMarker(qint64 timestampMs)
{
    const auto it = std::lower_bound(
        m_timelineMarkers.begin(), m_timelineMarkers.end(), timestampMs,
        [](const ProcessTimelineMarker &marker, qint64 timestamp) {
            return marker.timestampMs < timestamp;
        });
    if (it == m_timelineMarkers.end() || it->timestampMs != timestampMs)
        return false;
    m_timelineMarkers.erase(it);
    return true;
}

void ProcessRecorder::compactProjectSnapshots()
{
    const qint64 availableForSnapshots = MaxArchiveBytes
        - m_totalBytes - MaxArchiveSafetyMarginBytes;
    const qint64 budget = qMax<qint64>(
        0, qMin(MaxProjectSnapshotBytes, availableForSnapshots));

    while (!m_projectSnapshots.isEmpty()
           && (m_projectSnapshots.size() > MaxProjectSnapshots
               || m_projectSnapshotBytes > budget)) {
        if (m_projectSnapshots.size() == 1) {
            if (m_projectSnapshotBytes > budget) {
                m_projectSnapshots.clear();
                m_projectSnapshotBytes = 0;
            }
            break;
        }

        QVector<ProjectSnapshot> kept;
        kept.reserve(m_projectSnapshots.size() / 2 + 1);
        for (int i = 0; i < m_projectSnapshots.size(); i += 2)
            kept.append(m_projectSnapshots.at(i));
        if ((m_projectSnapshots.size() % 2) == 0)
            kept.append(m_projectSnapshots.constLast());

        qint64 keptBytes = 0;
        for (const ProjectSnapshot &snapshot : std::as_const(kept))
            keptBytes += snapshot.data.size();

        if (keptBytes > budget) {
            const ProjectSnapshot latest = m_projectSnapshots.constLast();
            if (latest.data.size() <= budget) {
                kept = {latest};
                keptBytes = latest.data.size();
            } else {
                kept.clear();
                keptBytes = 0;
            }
        }

        if (kept.size() == m_projectSnapshots.size())
            break;
        m_projectSnapshots = std::move(kept);
        m_projectSnapshotBytes = keptBytes;
    }
}

void ProcessRecorder::compactFrames()
{
    if (m_frames.size() < 2)
        return;

    // Snapshots editáveis e capítulos precisam continuar apontando para o
    // quadro visual correspondente, sem deslocar seus marcadores para trás.
    QVector<bool> protectedFrames(m_frames.size(), false);
    for (const ProjectSnapshot &snapshot : std::as_const(m_projectSnapshots)) {
        const int frameIndex = frameIndexAtTime(snapshot.timestampMs);
        if (frameIndex >= 0)
            protectedFrames[frameIndex] = true;
    }
    for (const ProcessTimelineMarker &marker : std::as_const(m_timelineMarkers)) {
        const int frameIndex = frameIndexAtTime(marker.timestampMs);
        if (frameIndex >= 0)
            protectedFrames[frameIndex] = true;
    }

    QVector<QByteArray> kept;
    QVector<qint64> keptTimestamps;
    const int protectedReferenceCount = m_projectSnapshots.size()
        + m_timelineMarkers.size();
    kept.reserve(m_frames.size() / 2 + protectedReferenceCount + 1);
    keptTimestamps.reserve(m_timestampsMs.size() / 2 + protectedReferenceCount + 1);
    for (int i = 0; i < m_frames.size(); ++i) {
        if ((i % 2) != 0 && !protectedFrames.at(i))
            continue;
        kept.append(m_frames.at(i));
        keptTimestamps.append(m_timestampsMs.at(i));
    }

    // Preserva o primeiro e o mais recente sempre que ambos couberem.
    if (m_frames.size() % 2 == 0
        && (keptTimestamps.isEmpty()
            || keptTimestamps.constLast() != m_timestampsMs.constLast())) {
        kept.append(m_frames.constLast());
        keptTimestamps.append(m_timestampsMs.constLast());
    }

    qint64 keptBytes = 0;
    for (const QByteArray &frame : std::as_const(kept))
        keptBytes += frame.size();

    // Se a primeira amostragem não reduzir o conjunto, compacta somente
    // quadros sem referência a snapshot ou capítulo, preservando os pontos
    // protegidos e as extremidades da gravação.
    if (kept.size() == m_frames.size()) {
        kept.clear();
        keptTimestamps.clear();
        int unprotectedFrameIndex = 0;
        for (int i = 0; i < m_frames.size(); ++i) {
            const bool protectedFrame = protectedFrames.at(i);
            const bool edgeFrame = i == 0 || i == m_frames.size() - 1;
            const bool sampledFrame = !protectedFrame
                && (unprotectedFrameIndex++ % 2 == 0);
            if (!protectedFrame && !edgeFrame && !sampledFrame)
                continue;
            kept.append(m_frames.at(i));
            keptTimestamps.append(m_timestampsMs.at(i));
        }

        keptBytes = 0;
        for (const QByteArray &frame : std::as_const(kept))
            keptBytes += frame.size();
    }

    // Se nem a redução dos quadros sem snapshot couber no orçamento,
    // prioriza a captura mais recente para manter a gravação válida.
    if (kept.size() == m_frames.size() || keptBytes > m_maxBytes) {
        kept.clear();
        keptTimestamps.clear();
        kept.append(m_frames.constLast());
        keptTimestamps.append(m_timestampsMs.constLast());
        keptBytes = kept.constLast().size();
    }

    // O formato de arquivo exige que o primeiro quadro tenha tempo zero.
    // Ao preservar apenas o quadro mais recente, rebase a linha do tempo e
    // ajuste a origem para que os próximos timestamps continuem coerentes.
    const qint64 timestampOffset = keptTimestamps.constFirst();
    if (timestampOffset > 0) {
        for (qint64 &timestamp : keptTimestamps)
            timestamp -= timestampOffset;
        if (m_timestampOriginMs >= 0) {
            m_timestampOriginMs = timestampOffset
                    > std::numeric_limits<qint64>::max() - m_timestampOriginMs
                ? std::numeric_limits<qint64>::max()
                : m_timestampOriginMs + timestampOffset;
        }
    }

    if (timestampOffset > 0) {
        QVector<ProjectSnapshot> rebased;
        rebased.reserve(m_projectSnapshots.size());
        qint64 rebasedBytes = 0;
        for (ProjectSnapshot snapshot : std::as_const(m_projectSnapshots)) {
            if (snapshot.timestampMs < timestampOffset)
                continue;
            snapshot.timestampMs -= timestampOffset;
            rebasedBytes += snapshot.data.size();
            rebased.append(std::move(snapshot));
        }
        m_projectSnapshots = std::move(rebased);
        m_projectSnapshotBytes = rebasedBytes;

        // Os capítulos pertencem à mesma linha do tempo dos quadros. Quando
        // o início é descartado, capítulos anteriores ao primeiro quadro
        // preservado deixam de ter referência e os restantes precisam ser
        // expressos na nova origem.
        QVector<ProcessTimelineMarker> rebasedMarkers;
        rebasedMarkers.reserve(m_timelineMarkers.size());
        for (ProcessTimelineMarker marker : std::as_const(m_timelineMarkers)) {
            if (marker.timestampMs < timestampOffset)
                continue;
            marker.timestampMs -= timestampOffset;
            rebasedMarkers.append(std::move(marker));
        }
        m_timelineMarkers = std::move(rebasedMarkers);
    }

    m_frames = std::move(kept);
    m_timestampsMs = std::move(keptTimestamps);
    m_totalBytes = keptBytes;
    compactProjectSnapshots();

    // Aumenta o intervalo entre capturas após cada compactação.
    if (m_stride <= std::numeric_limits<int>::max() / 2)
        m_stride *= 2;
}

void ProcessRecorder::clear()
{
    m_frames.clear();
    m_timestampsMs.clear();
    m_projectSnapshots.clear();
    m_timelineMarkers.clear();
    m_projectSnapshotBytes = 0;
    m_timestampOriginMs = -1;
    m_size = QSize();
    m_totalBytes = 0;
    m_stride = 1;
    m_skipped = 0;
}

QImage ProcessRecorder::frameAt(int index) const
{
    if (index < 0 || index >= m_frames.size())
        return {};
    return QImage::fromData(m_frames.at(index), "JPG");
}

qint64 ProcessRecorder::timestampAt(int index) const
{
    if (index < 0 || index >= m_timestampsMs.size())
        return -1;
    return m_timestampsMs.at(index);
}

qint64 ProcessRecorder::durationMs() const
{
    if (m_timestampsMs.size() < 2)
        return 0;
    return m_timestampsMs.constLast() - m_timestampsMs.constFirst();
}

int ProcessRecorder::frameIndexAtTime(qint64 timestampMs) const
{
    if (m_timestampsMs.isEmpty())
        return -1;
    const auto it = std::upper_bound(m_timestampsMs.cbegin(), m_timestampsMs.cend(),
                                     timestampMs);
    const int index = int(std::distance(m_timestampsMs.cbegin(), it)) - 1;
    return qBound(0, index, m_timestampsMs.size() - 1);
}

QVector<int> ProcessRecorder::frameIndicesForTimeRange(int maxFrames) const
{
    QVector<int> indices;
    const int totalFrames = m_frames.size();
    if (totalFrames <= 0 || maxFrames <= 0)
        return indices;

    if (totalFrames <= maxFrames || maxFrames == 1) {
        const int count = qMin(totalFrames, maxFrames);
        indices.reserve(count);
        for (int i = 0; i < count; ++i)
            indices.append(i);
        return indices;
    }

    // A captura adaptativa e os quadros protegidos podem deixar os índices
    // irregularmente espaçados. Distribui as amostras no relógio da sessão.
    const qint64 firstTimestamp = m_timestampsMs.constFirst();
    const qint64 duration = m_timestampsMs.constLast() - firstTimestamp;
    const qint64 intervals = qint64(maxFrames - 1);
    const qint64 quotient = duration / intervals;
    const qint64 remainder = duration % intervals;
    indices.reserve(maxFrames);

    for (int i = 0; i < maxFrames; ++i) {
        const qint64 step = qint64(i);
        // Decomposição evita multiplicar a duração inteira pelo índice.
        const qint64 elapsed = quotient * step
            + (remainder * step) / intervals;
        const int frameIndex = frameIndexAtTime(firstTimestamp + elapsed);
        if (frameIndex >= 0
            && (indices.isEmpty() || indices.constLast() != frameIndex)) {
            indices.append(frameIndex);
        }
    }

    // O último quadro é sempre parte do resultado, mesmo com timestamps
    // muito concentrados em um trecho da gravação.
    if (indices.isEmpty() || indices.constLast() != totalFrames - 1)
        indices.append(totalFrames - 1);
    return indices;
}

bool ProcessRecorder::saveArchive(const QString &path, QString *error) const
{
    if (m_frames.isEmpty())
        return fail(error, tr("Não há quadros de speedpaint para salvar."));
    if (m_frames.size() != m_timestampsMs.size()
        || m_size.width() < 2 || m_size.height() < 2
        || m_size.width() > MaxSide || m_size.height() > MaxSide
        || m_timestampsMs.constFirst() != 0)
        return fail(error, tr("A gravação contém uma linha do tempo ou dimensões inválidas."));

    qint64 payloadSize = sizeof(qint32); // contagem dos estados editáveis
    qint64 frameBytes = 0;
    qint64 previousTimestamp = -1;
    for (int i = 0; i < m_frames.size(); ++i) {
        const QByteArray &frame = m_frames.at(i);
        const qint64 timestamp = m_timestampsMs.at(i);
        if (frame.isEmpty() || frame.size() > MaxFrameBytes
            || timestamp < 0 || timestamp <= previousTimestamp)
            return fail(error, tr("A gravação contém um quadro ou timestamp inválido."));
        frameBytes += frame.size();
        if (frameBytes > m_maxBytes)
            return fail(error, tr("A gravação excede o limite de memória configurado."));
        payloadSize += frame.size() + 4 + qint64(sizeof(qint64))
            + ArchiveChecksumBytes;
        if (payloadSize > MaxArchiveBytes - 20)
            return fail(error, tr("A gravação excede o limite de 256 MiB."));
        previousTimestamp = timestamp;
    }

    qint64 previousSnapshotTimestamp = -1;
    qint64 snapshotBytes = 0;
    for (const ProjectSnapshot &snapshot : std::as_const(m_projectSnapshots)) {
        if (snapshot.data.isEmpty()
            || snapshot.data.size() > MaxSingleProjectSnapshotBytes
            || snapshot.timestampMs < 0
            || snapshot.timestampMs <= previousSnapshotTimestamp
            || snapshot.timestampMs > m_timestampsMs.constLast()) {
            return fail(error, tr("O histórico editável contém um estado ou timestamp inválido."));
        }
        snapshotBytes += snapshot.data.size();
        payloadSize += snapshot.data.size() + 4 + qint64(sizeof(qint64))
            + ArchiveChecksumBytes;
        if (snapshotBytes > MaxProjectSnapshotBytes
            || payloadSize > MaxArchiveBytes - 20) {
            return fail(error, tr("O histórico editável excede o limite de armazenamento."));
        }
        previousSnapshotTimestamp = snapshot.timestampMs;
    }

    payloadSize += sizeof(qint32); // contagem dos capítulos
    qint64 previousMarkerTimestamp = -1;
    QStringList assignedShortcuts;
    for (const ProcessTimelineMarker &marker : std::as_const(m_timelineMarkers)) {
        const QByteArray labelBytes = marker.label.toUtf8();
        if (normalizedTimelineMarkerLabel(marker.label) != marker.label
            || labelBytes.isEmpty() || labelBytes.size() > MaxTimelineMarkerLabelBytes
            || marker.timestampMs < 0
            || marker.timestampMs <= previousMarkerTimestamp
            || marker.timestampMs > m_timestampsMs.constLast()) {
            return fail(error, tr("A gravação contém um marcador de capítulo inválido."));
        }
        QString normalizedGroup;
        if (!normalizeTimelineMarkerGroup(marker.group, &normalizedGroup)
            || normalizedGroup != marker.group) {
            return fail(error, tr("A gravação contém um grupo de capítulos inválido."));
        }
        const QByteArray groupBytes = marker.group.toUtf8();
        QString normalizedShortcut;
        if (!normalizeTimelineMarkerShortcut(marker.shortcut, &normalizedShortcut)
            || normalizedShortcut != marker.shortcut) {
            return fail(error, tr("A gravação contém um atalho de capítulo inválido."));
        }
        if (!marker.shortcut.isEmpty()) {
            if (assignedShortcuts.contains(marker.shortcut))
                return fail(error, tr("Dois capítulos não podem usar o mesmo atalho."));
            assignedShortcuts.append(marker.shortcut);
        }
        const QByteArray shortcutBytes = marker.shortcut.toUtf8();
        payloadSize += labelBytes.size() + 4 + qint64(sizeof(qint64))
            + qint64(sizeof(quint32)) + groupBytes.size() + 4
            + shortcutBytes.size() + 4;
        if (payloadSize > MaxArchiveBytes - 20
            || m_timelineMarkers.size() > MaxTimelineMarkers) {
            return fail(error, tr("Os marcadores excedem o limite do arquivo de speedpaint."));
        }
        previousMarkerTimestamp = marker.timestampMs;
    }

    if (m_timelineMarkers.size() > MaxTimelineMarkers)
        return fail(error, tr("A gravação contém marcadores demais."));

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return fail(error, file.errorString());

    QDataStream out(&file);
    out.setVersion(QDataStream::Qt_6_4);
    out << ArchiveMagic << ArchiveVersion << m_size << qint32(m_frames.size());
    for (int i = 0; i < m_frames.size(); ++i) {
        const QByteArray &frame = m_frames.at(i);
        const qint64 timestamp = m_timestampsMs.at(i);
        out << frame << timestamp;
        const QByteArray checksum = archivePayloadChecksum(frame, timestamp);
        if (out.writeRawData(checksum.constData(), checksum.size()) != checksum.size())
            return fail(error, tr("Não foi possível gravar a verificação de integridade do quadro."));
    }
    out << qint32(m_projectSnapshots.size());
    for (const ProjectSnapshot &snapshot : std::as_const(m_projectSnapshots)) {
        out << snapshot.data << snapshot.timestampMs;
        const QByteArray checksum = archivePayloadChecksum(
            snapshot.data, snapshot.timestampMs);
        if (out.writeRawData(checksum.constData(), checksum.size()) != checksum.size())
            return fail(error, tr("Não foi possível gravar a verificação do estado editável."));
    }
    out << qint32(m_timelineMarkers.size());
    for (const ProcessTimelineMarker &marker : std::as_const(m_timelineMarkers)) {
        const QByteArray labelBytes = marker.label.toUtf8();
        out << marker.timestampMs << marker.colorRgba << qint32(labelBytes.size());
        if (out.writeRawData(labelBytes.constData(), labelBytes.size()) != labelBytes.size())
            return fail(error, tr("Não foi possível gravar os marcadores do speedpaint."));
        const QByteArray groupBytes = marker.group.toUtf8();
        out << qint32(groupBytes.size());
        if (!groupBytes.isEmpty()
            && out.writeRawData(groupBytes.constData(), groupBytes.size()) != groupBytes.size()) {
            return fail(error, tr("Não foi possível gravar os grupos do speedpaint."));
        }
        const QByteArray shortcutBytes = marker.shortcut.toUtf8();
        out << qint32(shortcutBytes.size());
        if (!shortcutBytes.isEmpty()
            && out.writeRawData(shortcutBytes.constData(), shortcutBytes.size())
                != shortcutBytes.size()) {
            return fail(error, tr("Não foi possível gravar os atalhos dos capítulos."));
        }
    }

    if (out.status() != QDataStream::Ok || !file.commit())
        return fail(error, file.errorString());
    return true;
}

bool ProcessRecorder::loadArchive(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail(error, file.errorString());
    if (file.size() < 20 || file.size() > MaxArchiveBytes)
        return fail(error, tr("O arquivo de speedpaint tem um tamanho inválido."));

    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_4);
    quint32 magic = 0;
    quint32 version = 0;
    QSize size;
    qint32 count = 0;
    in >> magic >> version >> size >> count;

    if (in.status() != QDataStream::Ok || magic != ArchiveMagic
        || version < LegacyArchiveVersion || version > ArchiveVersion
        || size.width() < 2 || size.height() < 2
        || size.width() > MaxSide || size.height() > MaxSide
        || count < 1 || count > m_maxFrames)
        return fail(error, tr("O arquivo de speedpaint não é válido ou é incompatível."));

    QVector<QByteArray> frames;
    QVector<qint64> timestamps;
    frames.reserve(count);
    timestamps.reserve(count);
    qint64 totalBytes = 0;
    qint64 previousTimestamp = -1;
    for (int i = 0; i < count; ++i) {
        quint32 frameLength = 0;
        qint64 timestamp = qint64(i) * LegacyFrameIntervalMs;
        in >> frameLength;

        // Valida o comprimento e os bytes disponíveis antes de alocar o quadro.
        // Isso evita que um arquivo truncado ou adulterado provoque uma grande
        // alocação de memória apenas por declarar um QByteArray enorme.
        const qint64 timestampBytes = version >= TimestampedArchiveVersion
            ? qint64(sizeof(qint64)) : 0;
        const qint64 checksumBytes = version >= ArchiveChecksumVersion
            ? ArchiveChecksumBytes : 0;
        const qint64 requiredTrailingBytes = timestampBytes + checksumBytes;
        const qint64 remainingBytes = file.bytesAvailable();
        if (in.status() != QDataStream::Ok || frameLength == 0
            || frameLength > MaxFrameBytes || remainingBytes < requiredTrailingBytes
            || qint64(frameLength) > remainingBytes - requiredTrailingBytes)
            return fail(error, tr("O arquivo de speedpaint contém um quadro inválido."));
        const qint64 nextTotalBytes = totalBytes + qint64(frameLength);
        if (nextTotalBytes > m_maxBytes)
            return fail(error, tr("A gravação excede o limite de memória configurado."));
        if (nextTotalBytes > MaxArchiveBytes)
            return fail(error, tr("A gravação excede o limite de 256 MiB."));

        QByteArray jpeg;
        jpeg.resize(int(frameLength));
        if (in.readRawData(jpeg.data(), int(frameLength)) != int(frameLength))
            return fail(error, tr("O arquivo de speedpaint está incompleto."));
        if (version >= TimestampedArchiveVersion)
            in >> timestamp;
        if (in.status() != QDataStream::Ok)
            return fail(error, tr("O arquivo de speedpaint contém um quadro inválido."));
        if (timestamp < 0 || (i == 0 && timestamp != 0)
            || (i > 0 && timestamp <= previousTimestamp))
            return fail(error, tr("O arquivo de speedpaint contém tempos inválidos."));
        if (version >= ArchiveChecksumVersion) {
            char storedChecksum[ArchiveChecksumBytes];
            if (in.readRawData(storedChecksum, ArchiveChecksumBytes)
                != ArchiveChecksumBytes) {
                return fail(error, tr("A verificação de integridade de um quadro está incompleta."));
            }
            if (QByteArray(storedChecksum, ArchiveChecksumBytes)
                != archivePayloadChecksum(jpeg, timestamp)) {
                return fail(error, tr("A integridade de um quadro do speedpaint foi comprometida."));
            }
        }

        totalBytes = nextTotalBytes;

        QBuffer frameBuffer(&jpeg);
        frameBuffer.open(QIODevice::ReadOnly);
        QImageReader reader(&frameBuffer, "JPG");
        const QSize decodedSize = reader.size();
        if (!decodedSize.isValid() || decodedSize != size
            || decodedSize.width() > MaxSide || decodedSize.height() > MaxSide)
            return fail(error, tr("Um quadro do speedpaint tem dimensões inválidas."));
        const QImage decoded = reader.read();
        if (decoded.isNull())
            return fail(error, tr("Não foi possível decodificar um quadro do speedpaint."));
        frames.append(jpeg);
        timestamps.append(timestamp);
        previousTimestamp = timestamp;
    }

    QVector<ProjectSnapshot> projectSnapshots;
    qint64 projectSnapshotBytes = 0;
    if (version >= ProjectSnapshotArchiveVersion) {
        qint32 snapshotCount = 0;
        in >> snapshotCount;
        if (in.status() != QDataStream::Ok
            || snapshotCount < 0 || snapshotCount > MaxProjectSnapshots) {
            return fail(error, tr("O arquivo de speedpaint contém uma contagem inválida de estados editáveis."));
        }

        projectSnapshots.reserve(snapshotCount);
        qint64 previousSnapshotTimestamp = -1;
        for (int i = 0; i < snapshotCount; ++i) {
            quint32 snapshotLength = 0;
            in >> snapshotLength;
            const qint64 remainingBytes = file.bytesAvailable();
            const qint64 timestampBytes = qint64(sizeof(qint64));
            const qint64 checksumBytes = version >= ArchiveChecksumVersion
                ? ArchiveChecksumBytes : 0;
            const qint64 requiredTrailingBytes = timestampBytes + checksumBytes;
            if (in.status() != QDataStream::Ok || snapshotLength == 0
                || snapshotLength > MaxSingleProjectSnapshotBytes
                || remainingBytes < requiredTrailingBytes
                || qint64(snapshotLength) > remainingBytes - requiredTrailingBytes) {
                return fail(error, tr("Um estado editável do speedpaint está incompleto."));
            }

            const qint64 nextSnapshotBytes = projectSnapshotBytes + snapshotLength;
            if (nextSnapshotBytes > MaxProjectSnapshotBytes)
                return fail(error, tr("O histórico editável excede o limite de armazenamento."));

            QByteArray snapshotData;
            snapshotData.resize(int(snapshotLength));
            if (in.readRawData(snapshotData.data(), int(snapshotLength))
                != int(snapshotLength)) {
                return fail(error, tr("Um estado editável do speedpaint está incompleto."));
            }
            qint64 timestamp = -1;
            in >> timestamp;
            if (in.status() != QDataStream::Ok || timestamp < 0
                || timestamp <= previousSnapshotTimestamp
                || timestamp > timestamps.constLast()) {
                return fail(error, tr("O histórico editável contém tempos inválidos."));
            }
            if (version >= ArchiveChecksumVersion) {
                char storedChecksum[ArchiveChecksumBytes];
                if (in.readRawData(storedChecksum, ArchiveChecksumBytes)
                    != ArchiveChecksumBytes) {
                    return fail(error, tr("A verificação de integridade de um estado editável está incompleta."));
                }
                if (QByteArray(storedChecksum, ArchiveChecksumBytes)
                    != archivePayloadChecksum(snapshotData, timestamp)) {
                    return fail(error, tr("A integridade de um estado editável do speedpaint foi comprometida."));
                }
            }

            ProjectSnapshot snapshot;
            snapshot.data = std::move(snapshotData);
            snapshot.timestampMs = timestamp;
            projectSnapshots.append(std::move(snapshot));
            projectSnapshotBytes = nextSnapshotBytes;
            previousSnapshotTimestamp = timestamp;
        }
    }

    QVector<ProcessTimelineMarker> timelineMarkers;
    if (version >= TimelineMarkerArchiveVersion) {
        qint32 markerCount = 0;
        in >> markerCount;
        if (in.status() != QDataStream::Ok
            || markerCount < 0 || markerCount > MaxTimelineMarkers) {
            return fail(error, tr("O arquivo de speedpaint contém uma contagem inválida de capítulos."));
        }

        timelineMarkers.reserve(markerCount);
        qint64 previousMarkerTimestamp = -1;
        for (int i = 0; i < markerCount; ++i) {
            qint64 timestamp = -1;
            quint32 colorRgba = 0xFF5B9CFF;
            qint32 labelLength = 0;
            in >> timestamp;
            if (version >= TimelineMarkerColorArchiveVersion)
                in >> colorRgba;
            in >> labelLength;
            const qint64 remainingBytes = file.bytesAvailable();
            if (in.status() != QDataStream::Ok || labelLength < 1
                || labelLength > MaxTimelineMarkerLabelBytes
                || remainingBytes < labelLength) {
                return fail(error, tr("Um capítulo do speedpaint está incompleto."));
            }

            QByteArray labelBytes;
            labelBytes.resize(labelLength);
            if (in.readRawData(labelBytes.data(), labelLength) != labelLength)
                return fail(error, tr("Um capítulo do speedpaint está incompleto."));

            const QString label = QString::fromUtf8(labelBytes.constData(), labelBytes.size());
            QString group;
            if (version >= TimelineMarkerGroupArchiveVersion) {
                qint32 groupLength = -1;
                in >> groupLength;
                if (in.status() != QDataStream::Ok || groupLength < 0
                    || groupLength > MaxTimelineMarkerGroupBytes
                    || file.bytesAvailable() < groupLength) {
                    return fail(error, tr("Um grupo de capítulos está incompleto."));
                }
                QByteArray groupBytes;
                groupBytes.resize(groupLength);
                if (groupLength > 0
                    && in.readRawData(groupBytes.data(), groupLength) != groupLength) {
                    return fail(error, tr("Um grupo de capítulos está incompleto."));
                }
                group = QString::fromUtf8(groupBytes.constData(), groupBytes.size());
                QString normalizedGroup;
                if (group.toUtf8() != groupBytes
                    || !normalizeTimelineMarkerGroup(group, &normalizedGroup)
                    || normalizedGroup != group) {
                    return fail(error, tr("O arquivo de speedpaint contém um grupo inválido."));
                }
            }

            QString shortcut;
            if (version >= TimelineMarkerShortcutArchiveVersion) {
                qint32 shortcutLength = -1;
                in >> shortcutLength;
                if (in.status() != QDataStream::Ok || shortcutLength < 0
                    || shortcutLength > MaxTimelineMarkerShortcutBytes
                    || file.bytesAvailable() < shortcutLength) {
                    return fail(error, tr("Um atalho de capítulo está incompleto."));
                }

                QByteArray shortcutBytes;
                shortcutBytes.resize(shortcutLength);
                if (shortcutLength > 0
                    && in.readRawData(shortcutBytes.data(), shortcutLength) != shortcutLength) {
                    return fail(error, tr("Um atalho de capítulo está incompleto."));
                }
                shortcut = QString::fromUtf8(
                    shortcutBytes.constData(), shortcutBytes.size());
                QString normalizedShortcut;
                if (shortcut.toUtf8() != shortcutBytes
                    || !normalizeTimelineMarkerShortcut(shortcut, &normalizedShortcut)
                    || normalizedShortcut != shortcut) {
                    return fail(error, tr("O arquivo de speedpaint contém um atalho inválido."));
                }
                if (!shortcut.isEmpty()) {
                    for (const ProcessTimelineMarker &existing : std::as_const(timelineMarkers)) {
                        if (existing.shortcut == shortcut)
                            return fail(error, tr("O arquivo de speedpaint repete um atalho de capítulo."));
                    }
                }
            }

            if (in.status() != QDataStream::Ok || label.toUtf8() != labelBytes
                || normalizedTimelineMarkerLabel(label) != label
                || timestamp < 0 || timestamp <= previousMarkerTimestamp
                || timestamp > timestamps.constLast()) {
                return fail(error, tr("O arquivo de speedpaint contém um capítulo inválido."));
            }

            timelineMarkers.append(ProcessTimelineMarker{timestamp, label, colorRgba, group, shortcut});
            previousMarkerTimestamp = timestamp;
        }
    }

    if (in.status() != QDataStream::Ok || !file.atEnd())
        return fail(error, tr("O arquivo de speedpaint está incompleto ou contém dados extras."));

    m_frames = frames;
    m_timestampsMs = timestamps;
    m_projectSnapshots = std::move(projectSnapshots);
    m_timelineMarkers = std::move(timelineMarkers);
    m_projectSnapshotBytes = projectSnapshotBytes;
    m_timestampOriginMs = 0;
    m_size = size;
    m_totalBytes = totalBytes;
    m_stride = 1;
    m_skipped = 0;
    return true;
}

bool ProcessRecorder::saveAvi(const QString &path, int fps, QString *error,
                                int holdSeconds, int targetDurationSeconds,
                                int maxDimension, int quality, const ProgressCallback &progress) const
{
    if (m_frames.isEmpty())
        return fail(error, tr("Nada foi gravado ainda."));
    if (progress && !progress(0))
        return fail(error, tr("Exportação cancelada pelo usuário."));
    fps = qBound(1, fps, 60);
    quality = qBound(40, quality, 88);

    QSize outputSize = m_size;
    if (maxDimension > 0 && qMax(outputSize.width(), outputSize.height()) > maxDimension)
        outputSize.scale(maxDimension, maxDimension, Qt::KeepAspectRatio);
    outputSize.setWidth(qMax(2, outputSize.width() & ~1));
    outputSize.setHeight(qMax(2, outputSize.height() & ~1));

    // A duração escolhida redimensiona a linha do tempo, mas preserva a
    // proporção dos intervalos reais entre quadros.
    QVector<int> order;
    if (targetDurationSeconds > 0) {
        const int duration = qBound(1, targetDurationSeconds, 600);
        const int outputFrames = fps * duration;
        const qint64 sourceDuration = qMax<qint64>(1, durationMs());
        order.reserve(outputFrames);
        const qint64 intervals = qMax<qint64>(1, qint64(outputFrames - 1));
        const qint64 durationQuotient = sourceDuration / intervals;
        const qint64 durationRemainder = sourceDuration % intervals;
        for (int i = 0; i < outputFrames; ++i) {
            // Evita sourceDuration * i, que pode transbordar qint64 em
            // arquivos válidos com linhas do tempo muito longas.
            const qint64 step = qint64(i);
            const qint64 elapsed = durationQuotient * step
                + (durationRemainder * step) / intervals;
            order.append(frameIndexAtTime(m_timestampsMs.constFirst() + elapsed));
        }
    } else {
        for (int i = 0; i < m_frames.size(); ++i)
            order.append(i);
        for (int i = 0; i < fps * qBound(0, holdSeconds, 10); ++i)
            order.append(m_frames.size() - 1);
    }

    auto encodeFrame = [this, &outputSize, quality](int index, QByteArray *jpeg) {
        if (outputSize == m_size && quality >= 88) {
            *jpeg = m_frames.at(index);
            return true;
        }
        const QImage source = QImage::fromData(m_frames.at(index), "JPG");
        if (source.isNull())
            return false;
        const QImage scaled = source.scaled(
            outputSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QImage frame(outputSize, QImage::Format_RGB32);
        frame.fill(Qt::white);
        QPainter painter(&frame);
        painter.drawImage((outputSize.width() - scaled.width()) / 2,
                          (outputSize.height() - scaled.height()) / 2, scaled);
        painter.end();

        QBuffer buffer(jpeg);
        return buffer.open(QIODevice::WriteOnly) && frame.save(&buffer, "JPG", quality);
    };

    // Só guarda os tamanhos no primeiro passe. Os quadros são codificados
    // novamente durante a escrita para não manter o vídeo inteiro na RAM.
    QVector<quint32> frameSizes;
    frameSizes.reserve(order.size());
    quint32 largest = 0;
    qint64 movieSize = 4; // "movi"
    for (int i = 0; i < order.size(); ++i) {
        QByteArray jpeg;
        if (!encodeFrame(order.at(i), &jpeg))
            return fail(error, tr("Um quadro da gravação não pôde ser preparado para exportação."));
        const quint32 frameSize = quint32(jpeg.size());
        frameSizes.append(frameSize);
        largest = qMax(largest, frameSize);
        movieSize += 8 + frameSize + (frameSize & 1);
        if (progress && !progress(5 + ((i + 1) * 30) / order.size()))
            return fail(error, tr("Exportação cancelada pelo usuário."));
    }
    if (progress && !progress(35))
        return fail(error, tr("Exportação cancelada pelo usuário."));

    const quint32 count = frameSizes.size();
    constexpr quint32 HeaderList = 192;
    const qint64 riffSize = 4 + (8 + HeaderList) + (8 + movieSize) + (8 + 16 * qint64(count));
    if (riffSize > 0x7fffffff)
        return fail(error, tr("O vídeo ficaria grande demais (mais de 2 GB)."));

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return fail(error, file.errorString());
    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    auto tag = [&out](const char *name) { out.writeRawData(name, 4); };
    const quint32 width = outputSize.width();
    const quint32 height = outputSize.height();

    tag("RIFF"); out << quint32(riffSize); tag("AVI ");

    tag("LIST"); out << HeaderList; tag("hdrl");
    tag("avih"); out << quint32(56)
        << quint32(1000000 / fps) << quint32(largest * fps) << quint32(0)
        << quint32(0x10)
        << count << quint32(0) << quint32(1) << largest << width << height
        << quint32(0) << quint32(0) << quint32(0) << quint32(0);
    tag("LIST"); out << quint32(116); tag("strl");
    tag("strh"); out << quint32(56);
    tag("vids"); tag("MJPG");
    out << quint32(0) << quint32(0) << quint32(0)
        << quint32(1) << quint32(fps) << quint32(0) << count << largest
        << quint32(0xffffffff) << quint32(0)
        << quint16(0) << quint16(0) << quint16(width) << quint16(height);
    tag("strf"); out << quint32(40)
        << quint32(40) << width << height << quint16(1) << quint16(24);
    tag("MJPG");
    out << quint32(width * height * 3) << quint32(0) << quint32(0) << quint32(0) << quint32(0);

    tag("LIST"); out << quint32(movieSize); tag("movi");
    for (int i = 0; i < order.size(); ++i) {
        QByteArray jpeg;
        if (!encodeFrame(order.at(i), &jpeg)) {
            file.cancelWriting();
            return fail(error, tr("Um quadro da gravação não pôde ser codificado."));
        }
        tag("00dc"); out << quint32(jpeg.size());
        out.writeRawData(jpeg.constData(), jpeg.size());
        if (jpeg.size() & 1)
            out << quint8(0);
        if (progress && !progress(35 + ((i + 1) * 60) / order.size())) {
            file.cancelWriting();
            return fail(error, tr("Exportação cancelada pelo usuário."));
        }
    }

    tag("idx1"); out << quint32(16 * count);
    quint32 offset = 4;
    for (quint32 i = 0; i < count; ++i) {
        const quint32 frameSize = frameSizes.at(int(i));
        tag("00dc"); out << quint32(0x10) << offset << frameSize;
        offset += 8 + frameSize + (frameSize & 1);
        if ((i % 128 == 127 || i + 1 == count) && progress
            && !progress(95 + int((i + 1) * 4 / count))) {
            file.cancelWriting();
            return fail(error, tr("Exportação cancelada pelo usuário."));
        }
    }

    if (out.status() != QDataStream::Ok || !file.commit())
        return fail(error, file.errorString());
    if (progress)
        progress(100);
    return true;
}

QString ProcessRecorder::ffmpegExecutable()
{
#ifdef Q_OS_WIN
    const QString bundledName = QStringLiteral("ffmpeg.exe");
#else
    const QString bundledName = QStringLiteral("ffmpeg");
#endif
    const QString bundled = QDir(QCoreApplication::applicationDirPath())
        .filePath(bundledName);
    if (QFileInfo::exists(bundled) && QFileInfo(bundled).isExecutable())
        return bundled;

    QString executable = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
#ifdef Q_OS_WIN
    if (executable.isEmpty())
        executable = QStandardPaths::findExecutable(QStringLiteral("ffmpeg.exe"));
#endif
    return executable;
}

bool ProcessRecorder::supportsH264Export()
{
    const QString ffmpeg = ffmpegExecutable();
    if (ffmpeg.isEmpty())
        return false;

    QProcess probe;
    probe.setProgram(ffmpeg);
    probe.setArguments({QStringLiteral("-hide_banner"), QStringLiteral("-encoders")});
    probe.setProcessChannelMode(QProcess::SeparateChannels);
    probe.start();
    if (!probe.waitForStarted(3000))
        return false;
    if (!probe.waitForFinished(7000)) {
        probe.kill();
        probe.waitForFinished();
        return false;
    }
    if (probe.exitStatus() != QProcess::NormalExit || probe.exitCode() != 0)
        return false;

    const QByteArray output = probe.readAllStandardOutput()
        + probe.readAllStandardError();
    return output.contains("libx264");
}

bool ProcessRecorder::saveVideo(const QString &path, int fps, QString *error,
                                int targetDurationSeconds) const
{
    VideoExportOptions options;
    options.fps = fps;
    options.targetDurationSeconds = targetDurationSeconds;
    return saveVideo(path, options, error);
}

bool ProcessRecorder::saveVideo(const QString &path, const VideoExportOptions &requestedOptions,
                                QString *error, const ProgressCallback &progress) const
{
    VideoExportOptions options = requestedOptions;
    options.fps = qBound(1, options.fps, 60);
    if (options.targetDurationSeconds > 0)
        options.targetDurationSeconds = qBound(1, options.targetDurationSeconds, 600);
    options.quality = qBound(40, options.quality, 88);
    if (options.maxDimension < 0)
        options.maxDimension = 0;

    const QString suffix = QFileInfo(path).suffix().toLower();
    const QString audioPath = options.backgroundAudioPath.trimmed();
    if (suffix == QStringLiteral("avi")) {
        if (!audioPath.isEmpty()) {
            return fail(error, tr("A música de fundo está disponível em MP4 e MOV. "
                                  "O AVI desta exportação não suporta trilha sonora."));
        }
        return saveAvi(path, options.fps, error, 0, options.targetDurationSeconds,
                       options.maxDimension, options.quality, progress);
    }

    if (suffix != QStringLiteral("mp4") && suffix != QStringLiteral("mov"))
        return fail(error, tr("Formato de vídeo não suportado. Use AVI, MP4 ou MOV."));

    if (m_frames.isEmpty())
        return fail(error, tr("Nada foi gravado ainda."));

    if (!audioPath.isEmpty()) {
        const QFileInfo audioInfo(audioPath);
        if (!audioInfo.isFile() || !audioInfo.isReadable() || audioInfo.size() <= 0) {
            return fail(error, tr("O arquivo de música não existe, está vazio ou não pode ser lido."));
        }
    }

    const QString ffmpeg = ffmpegExecutable();
    if (ffmpeg.isEmpty())
        return fail(error, tr("Para exportar em MP4 ou MOV, instale o FFmpeg ou coloque ffmpeg ao lado do ArisPaint. A exportação AVI continua disponível sem ele."));
    if (!supportsH264Export())
        return fail(error, tr("O FFmpeg encontrado não oferece o codificador H.264 libx264. Instale uma versão com suporte a libx264 ou exporte em AVI."));

    QTemporaryDir temporaryDirectory;
    if (!temporaryDirectory.isValid())
        return fail(error, tr("Não foi possível criar a pasta temporária para a exportação."));

    const QString inputPath = temporaryDirectory.filePath(QStringLiteral("speedpaint.avi"));
    int lastProgress = -1;
    auto notifyProgress = [&progress, &lastProgress](int value) {
        value = qBound(0, value, 100);
        if (value <= lastProgress)
            return true;
        lastProgress = value;
        return !progress || progress(value);
    };
    if (!notifyProgress(0))
        return fail(error, tr("Exportação cancelada pelo usuário."));

    if (!saveAvi(inputPath, options.fps, error, 0, options.targetDurationSeconds,
                 options.maxDimension, options.quality,
                 [&notifyProgress](int value) { return notifyProgress(value * 55 / 100); }))
        return false;
    if (!notifyProgress(55))
        return fail(error, tr("Exportação cancelada pelo usuário."));

    const int crf = options.quality >= 85 ? 18 : (options.quality >= 70 ? 23 : 28);
    const QString encodedPath = temporaryDirectory.filePath(
        QStringLiteral("speedpaint.") + suffix);
    const int outputDurationSeconds = options.targetDurationSeconds > 0
        ? options.targetDurationSeconds
        : qMax(1, (m_frames.size() + options.fps - 1) / options.fps);
    const bool hasBackgroundAudio = !audioPath.isEmpty();

    QStringList arguments{
        QStringLiteral("-hide_banner"),
        QStringLiteral("-loglevel"), QStringLiteral("error"),
        QStringLiteral("-nostdin"), QStringLiteral("-y"),
        QStringLiteral("-progress"), QStringLiteral("pipe:1"),
        QStringLiteral("-nostats"),
        QStringLiteral("-i"), inputPath
    };
    if (hasBackgroundAudio) {
        const qreal gain = qBound(0, options.backgroundAudioVolume, 200) / 100.0;
        arguments << QStringLiteral("-stream_loop") << QStringLiteral("-1")
                  << QStringLiteral("-i") << audioPath
                  << QStringLiteral("-map") << QStringLiteral("0:v:0")
                  << QStringLiteral("-map") << QStringLiteral("1:a:0")
                  << QStringLiteral("-filter:a")
                  << QStringLiteral("volume=%1").arg(gain, 0, 'f', 2);
    } else {
        arguments << QStringLiteral("-an");
    }
    arguments << QStringLiteral("-c:v") << QStringLiteral("libx264")
              << QStringLiteral("-preset") << QStringLiteral("medium")
              << QStringLiteral("-crf") << QString::number(crf)
              << QStringLiteral("-pix_fmt") << QStringLiteral("yuv420p");
    if (hasBackgroundAudio) {
        arguments << QStringLiteral("-c:a") << QStringLiteral("aac")
                  << QStringLiteral("-b:a") << QStringLiteral("192k")
                  << QStringLiteral("-shortest");
    }
    arguments << QStringLiteral("-t") << QString::number(outputDurationSeconds)
              << QStringLiteral("-movflags") << QStringLiteral("+faststart")
              << QStringLiteral("-f") << suffix << encodedPath;

    QProcess process;
    process.setProgram(ffmpeg);
    process.setArguments(arguments);
    process.setProcessChannelMode(QProcess::SeparateChannels);

    QEventLoop eventLoop;
    QByteArray progressBuffer;
    QByteArray diagnosticData;
    const qint64 expectedDurationUs = qint64(outputDurationSeconds) * 1000000;
    const qint64 expectedFrames = options.targetDurationSeconds > 0
        ? qint64(options.targetDurationSeconds) * options.fps : m_frames.size();
    bool cancellationRequested = false;
    auto consumeProgress = [&] {
        progressBuffer += process.readAllStandardOutput();
        while (true) {
            const qsizetype newline = progressBuffer.indexOf('\n');
            if (newline < 0)
                break;
            const QByteArray line = progressBuffer.left(newline).trimmed();
            progressBuffer.remove(0, newline + 1);
            qint64 current = -1;
            qint64 total = expectedDurationUs;
            if (line.startsWith("out_time_us=")) {
                bool ok = false;
                current = line.mid(12).toLongLong(&ok);
                if (!ok)
                    current = -1;
            } else if (line.startsWith("out_time_ms=")) {
                bool ok = false;
                current = line.mid(12).toLongLong(&ok);
                if (!ok)
                    current = -1;
            } else if (line.startsWith("frame=")) {
                bool ok = false;
                const qint64 frame = line.mid(6).trimmed().toLongLong(&ok);
                if (ok && expectedFrames > 0) {
                    const int percent = int(qBound(qint64(0), frame * 100 / expectedFrames,
                                                     qint64(100)));
                    if (!notifyProgress(55 + percent * 35 / 100)) {
                        cancellationRequested = true;
                        process.kill();
                        return;
                    }
                }
            } else if (line == "progress=end") {
                if (!notifyProgress(90)) {
                    cancellationRequested = true;
                    process.kill();
                    return;
                }
            }
            if (current >= 0 && total > 0) {
                const int percent = int(qBound(qint64(0), current * 100 / total,
                                                 qint64(100)));
                if (!notifyProgress(55 + percent * 35 / 100)) {
                    cancellationRequested = true;
                    process.kill();
                    return;
                }
            }
        }
    };
    QObject::connect(&process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
                     &eventLoop, &QEventLoop::quit);
    QObject::connect(&process, &QProcess::errorOccurred, &eventLoop,
                     [&eventLoop](QProcess::ProcessError) { eventLoop.quit(); });
    QObject::connect(&process, &QProcess::readyReadStandardOutput, &eventLoop,
                     consumeProgress);
    QObject::connect(&process, &QProcess::readyReadStandardError, &eventLoop,
                     [&process, &diagnosticData] {
        diagnosticData += process.readAllStandardError();
    });
    process.start();
    if (!process.waitForStarted(5000))
        return fail(error, tr("Não foi possível iniciar o FFmpeg: %1").arg(process.errorString()));

    if (process.state() != QProcess::NotRunning)
        eventLoop.exec();
    consumeProgress();
    diagnosticData += process.readAllStandardError();

    if (cancellationRequested)
        return fail(error, tr("Exportação cancelada pelo usuário."));
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString diagnostic = QString::fromLocal8Bit(diagnosticData).trimmed();
        const QString reason = diagnostic.isEmpty()
            ? process.errorString() : diagnostic;
        return fail(error, tr("O FFmpeg não conseguiu gerar o vídeo: %1").arg(reason));
    }
    if (!notifyProgress(90))
        return fail(error, tr("Exportação cancelada pelo usuário."));

    QFile encodedFile(encodedPath);
    if (!encodedFile.open(QIODevice::ReadOnly) || encodedFile.size() <= 0)
        return fail(error, tr("O FFmpeg terminou sem produzir um arquivo de vídeo válido."));

    QSaveFile destination(path);
    if (!destination.open(QIODevice::WriteOnly))
        return fail(error, destination.errorString());
    qint64 copiedBytes = 0;
    const qint64 encodedSize = encodedFile.size();
    while (!encodedFile.atEnd()) {
        const QByteArray chunk = encodedFile.read(1024 * 1024);
        if (chunk.isEmpty()) {
            destination.cancelWriting();
            const QString reason = encodedFile.error() == QFile::NoError
                ? tr("O arquivo temporário de vídeo terminou antes do esperado.")
                : encodedFile.errorString();
            return fail(error, reason);
        }

        // QIODevice pode aceitar menos bytes do que os solicitados. Continue
        // escrevendo o restante do bloco antes de avançar o progresso.
        qsizetype writtenBytes = 0;
        while (writtenBytes < chunk.size()) {
            const qint64 written = destination.write(
                chunk.constData() + writtenBytes, chunk.size() - writtenBytes);
            if (written <= 0) {
                destination.cancelWriting();
                return fail(error, destination.errorString());
            }
            writtenBytes += qsizetype(written);
        }

        copiedBytes += chunk.size();
        const int percent = encodedSize > 0
            ? int(copiedBytes * 9 / encodedSize) : 9;
        if (!notifyProgress(90 + percent)) {
            destination.cancelWriting();
            return fail(error, tr("Exportação cancelada pelo usuário."));
        }
    }
    if (copiedBytes != encodedSize) {
        destination.cancelWriting();
        return fail(error, tr("O vídeo temporário foi copiado de forma incompleta."));
    }
    if (!destination.commit())
        return fail(error, destination.errorString());
    notifyProgress(100);
    return true;
}

