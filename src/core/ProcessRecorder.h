#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QImage>
#include <QString>
#include <QVector>
#include <functional>

// Guarda quadros do desenho (em JPEG, na memória) e grava vídeos do processo.
struct ProcessTimelineMarker {
    qint64 timestampMs = 0;
    QString label;
    quint32 colorRgba = 0xFF5B9CFF;
    QString group;
    QString shortcut;
};

struct VideoExportOptions {
    int fps = 30;
    int targetDurationSeconds = 30;
    int maxDimension = 0; // 0 mantém a resolução original da gravação.
    int quality = 88;     // Qualidade JPEG para AVI e predefinição equivalente em H.264.
    QString backgroundAudioPath; // Música de fundo opcional; suportada em MP4/MOV.
    int backgroundAudioVolume = 70; // Volume da música em porcentagem (0 a 200).
};

// Guarda quadros do desenho (em JPEG, na memória) e grava um vídeo AVI (Motion JPEG).
// Quando o limite é atingido, descarta um quadro a cada dois e passa a guardar
// menos quadros dali em diante, para o vídeo continuar cobrindo o processo inteiro.
class ProcessRecorder {
    Q_DECLARE_TR_FUNCTIONS(ProcessRecorder)
public:
    // Retorna false para interromper a exportação sem deixar um arquivo parcial.
    using ProgressCallback = std::function<bool(int)>;
    static constexpr int MaxSide = 1280;

    explicit ProcessRecorder(int maxFrames = 1200,
                             qint64 maxBytes = 240LL * 1024 * 1024)
        : m_maxFrames(qMax(4, maxFrames)),
          m_maxBytes(qMax<qint64>(1024, maxBytes)) {}

    // O primeiro quadro define o tamanho do vídeo; os seguintes são ajustados a ele.
    // timestampMs é o tempo ativo da sessão, sem contar pausas entre gestos.
    // -1 mantém a cadência sintética de 125 ms para chamadas legadas/testes.
    // preserveFrame ignora a amostragem adaptativa nos limites de uma operação concluída.
    void addFrame(const QImage &image, qint64 timestampMs = -1,
                  bool preserveFrame = false);
    // Guarda estados editáveis do projeto em pontos concluídos do processo.
    bool addProjectSnapshot(const QByteArray &projectData, qint64 timestampMs = -1);
    QByteArray projectSnapshotAtTime(qint64 timestampMs) const;
    bool hasProjectSnapshotAtTime(qint64 timestampMs) const;
    QVector<int> projectSnapshotFrameIndices() const;
    int projectSnapshotCount() const { return m_projectSnapshots.size(); }

    bool addTimelineMarker(qint64 timestampMs, const QString &label,
                            quint32 colorRgba = 0xFF5B9CFF);
    bool renameTimelineMarker(qint64 timestampMs, const QString &label);
    bool setTimelineMarkerColor(qint64 timestampMs, quint32 colorRgba);
    bool setTimelineMarkerGroup(qint64 timestampMs, const QString &group);
    bool setTimelineMarkerShortcut(qint64 timestampMs, const QString &shortcut);
    bool renameTimelineGroup(const QString &currentGroup, const QString &newGroup);
    bool ungroupTimelineGroup(const QString &group);
    bool removeTimelineMarker(qint64 timestampMs);
    QVector<ProcessTimelineMarker> timelineMarkers() const { return m_timelineMarkers; }
    void clear();

    int frameCount() const { return m_frames.size(); }
    qint64 recordedBytes() const { return m_totalBytes; }
    QSize frameSize() const { return m_size; }
    bool hasFrames() const { return !m_frames.isEmpty(); }
    QImage frameAt(int index) const;
    qint64 timestampAt(int index) const;
    qint64 durationMs() const;
    int frameIndexAtTime(qint64 timestampMs) const;
    // Retorna amostras distribuídas pelo tempo decorrido, sempre incluindo início e fim.
    QVector<int> frameIndicesForTimeRange(int maxFrames) const;

    // Arquivo interno associado ao projeto, usado para reabrir e assistir ao speedpaint.
    bool saveArchive(const QString &path, QString *error = nullptr) const;
    bool loadArchive(const QString &path, QString *error = nullptr);

    // O último quadro permanece na tela por "holdSeconds" no fim do vídeo.
    bool saveAvi(const QString &path, int fps, QString *error = nullptr,
                 int holdSeconds = 2, int targetDurationSeconds = 0,
                 int maxDimension = 0, int quality = 88,
                 const ProgressCallback &progress = {}) const;

    // MP4/MOV usam FFmpeg quando disponível; AVI continua funcionando sem dependências externas.
    static QString ffmpegExecutable();
    static bool supportsH264Export();
    bool saveVideo(const QString &path, int fps, QString *error = nullptr,
                   int targetDurationSeconds = 0) const;
    bool saveVideo(const QString &path, const VideoExportOptions &options,
                   QString *error = nullptr,
                   const ProgressCallback &progress = {}) const;

private:
    struct ProjectSnapshot {
        QByteArray data;
        qint64 timestampMs = 0;
    };

    void compactFrames();
    void compactProjectSnapshots();

    QVector<QByteArray> m_frames;
    QVector<ProjectSnapshot> m_projectSnapshots;
    QVector<ProcessTimelineMarker> m_timelineMarkers;
    qint64 m_projectSnapshotBytes = 0;
    QVector<qint64> m_timestampsMs;
    qint64 m_timestampOriginMs = -1;
    QSize m_size;
    int m_maxFrames;
    qint64 m_maxBytes;
    qint64 m_totalBytes = 0;
    int m_stride = 1;  // guarda 1 a cada "stride" quadros recebidos
    int m_skipped = 0;
};
