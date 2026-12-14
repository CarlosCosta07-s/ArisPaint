#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QImage>
#include <QString>
#include <QVector>

// Guarda quadros do desenho (em JPEG, na memória) e grava um vídeo AVI (Motion JPEG).
// Quando o limite é atingido, descarta um quadro a cada dois e passa a guardar
// menos quadros dali em diante, para o vídeo continuar cobrindo o processo inteiro.
class ProcessRecorder {
    Q_DECLARE_TR_FUNCTIONS(ProcessRecorder)
public:
    static constexpr int MaxSide = 1280;

    explicit ProcessRecorder(int maxFrames = 1200) : m_maxFrames(qMax(4, maxFrames)) {}

    // O primeiro quadro define o tamanho do vídeo; os seguintes são ajustados a ele.
    void addFrame(const QImage &image);
    void clear();

    int frameCount() const { return m_frames.size(); }
    QSize frameSize() const { return m_size; }
    bool hasFrames() const { return !m_frames.isEmpty(); }
    QImage frameAt(int index) const;

    // Arquivo interno associado ao projeto, usado para reabrir e assistir ao speedpaint.
    bool saveArchive(const QString &path, QString *error = nullptr) const;
    bool loadArchive(const QString &path, QString *error = nullptr);

    // O último quadro permanece na tela por "holdSeconds" no fim do vídeo.
    bool saveAvi(const QString &path, int fps, QString *error = nullptr,
                 int holdSeconds = 2, int targetDurationSeconds = 0) const;

    // MP4/MOV usam FFmpeg quando disponível; AVI continua funcionando sem dependências externas.
    static QString ffmpegExecutable();
    static bool supportsH264Export();
    bool saveVideo(const QString &path, int fps, QString *error = nullptr,
                   int targetDurationSeconds = 0) const;

private:
    QVector<QByteArray> m_frames;
    QSize m_size;
    int m_maxFrames;
    int m_stride = 1;  // guarda 1 a cada "stride" quadros recebidos
    int m_skipped = 0;
};
