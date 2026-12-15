#include "ui/VideoExportDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QPixmap>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QFileDialog>
#include <QFileInfo>
#include <QLineEdit>
#include <QSpinBox>
#include <QVBoxLayout>

VideoExportDialog::VideoExportDialog(QWidget *parent)
    : VideoExportDialog(static_cast<const ProcessRecorder *>(nullptr), parent)
{
}

VideoExportDialog::VideoExportDialog(const ProcessRecorder &recorder, QWidget *parent)
    : VideoExportDialog(&recorder, parent)
{
}

VideoExportDialog::VideoExportDialog(const ProcessRecorder *recorder, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("videoExportDialog"));
    setWindowTitle(tr("Configurações do vídeo"));
    setMinimumWidth(recorder ? 560 : 420);

    auto *root = new QVBoxLayout(this);
    auto *description = new QLabel(
        tr("Defina a duração, a fluidez, a resolução e a qualidade do arquivo exportado."),
        this);
    description->setWordWrap(true);
    description->setObjectName(QStringLiteral("videoExportDescription"));
    root->addWidget(description);

    if (recorder && recorder->frameCount() > 0) {
        m_recordingFrameCount = recorder->frameCount();
        auto *previewHeading = new QHBoxLayout;
        auto *previewTitle = new QLabel(tr("Amostra da gravação"), this);
        previewTitle->setObjectName(QStringLiteral("videoExportPreviewTitle"));
        previewHeading->addWidget(previewTitle);
        previewHeading->addStretch();

        m_previewStage = new QComboBox(this);
        m_previewStage->setObjectName(QStringLiteral("videoExportPreviewStage"));
        m_previewStage->addItem(tr("Início"), 0);
        m_previewFrameIndices.append(0);
        m_previewFrames.append(recorder->frameAt(0));
        if (recorder->frameCount() > 2) {
            const int middle = recorder->frameCount() / 2;
            m_previewStage->addItem(tr("Meio"), middle);
            m_previewFrameIndices.append(middle);
            m_previewFrames.append(recorder->frameAt(middle));
        }
        if (recorder->frameCount() > 1) {
            const int last = recorder->frameCount() - 1;
            m_previewStage->addItem(tr("Final"), last);
            m_previewFrameIndices.append(last);
            m_previewFrames.append(recorder->frameAt(last));
        }
        previewHeading->addWidget(m_previewStage);
        root->addLayout(previewHeading);

        m_previewImage = new QLabel(this);
        m_previewImage->setObjectName(QStringLiteral("videoExportPreviewImage"));
        m_previewImage->setAlignment(Qt::AlignCenter);
        m_previewImage->setMinimumSize(480, 170);
        m_previewImage->setMaximumHeight(220);
        m_previewImage->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        root->addWidget(m_previewImage);

        m_previewPosition = new QLabel(this);
        m_previewPosition->setObjectName(QStringLiteral("videoExportPreviewPosition"));
        root->addWidget(m_previewPosition);
        connect(m_previewStage, qOverload<int>(&QComboBox::currentIndexChanged),
                this, &VideoExportDialog::updatePreview);
        updatePreview();
    }

    auto *form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

    m_duration = new QSpinBox(this);
    m_duration->setObjectName(QStringLiteral("videoExportDuration"));
    m_duration->setRange(5, 600);
    m_duration->setSingleStep(5);
    const qint64 recordingDurationMs = recorder
        ? qMax<qint64>(0, recorder->durationMs()) : 0;
    const qint64 recordingDurationSeconds = recordingDurationMs / 1000
        + (recordingDurationMs % 1000 == 0 ? 0 : 1);
    const int defaultDuration = recorder
        ? int(qBound<qint64>(qint64(5), recordingDurationSeconds, qint64(600))) : 30;
    m_duration->setValue(defaultDuration);
    m_duration->setSuffix(tr(" s"));
    form->addRow(tr("Duração:"), m_duration);

    m_fps = new QComboBox(this);
    m_fps->setObjectName(QStringLiteral("videoExportFps"));
    m_fps->addItem(tr("24 FPS — cinematográfico"), 24);
    m_fps->addItem(tr("30 FPS — padrão"), 30);
    m_fps->addItem(tr("60 FPS — mais fluido"), 60);
    m_fps->setCurrentIndex(1);
    form->addRow(tr("Taxa de quadros:"), m_fps);

    m_resolution = new QComboBox(this);
    m_resolution->setObjectName(QStringLiteral("videoExportResolution"));
    m_resolution->addItem(tr("Original (até 1280 px)"), 0);
    m_resolution->addItem(tr("960 px — lado maior"), 960);
    m_resolution->addItem(tr("720 px — lado maior"), 720);
    m_resolution->addItem(tr("480 px — lado maior"), 480);
    m_resolution->setCurrentIndex(0);
    form->addRow(tr("Resolução:"), m_resolution);

    m_quality = new QComboBox(this);
    m_quality->setObjectName(QStringLiteral("videoExportQuality"));
    m_quality->addItem(tr("Econômica — arquivo menor"), 60);
    m_quality->addItem(tr("Equilibrada"), 75);
    m_quality->addItem(tr("Alta — melhor qualidade disponível"), 88);
    m_quality->setCurrentIndex(2);
    form->addRow(tr("Qualidade:"), m_quality);

    QLabel *audioNote = nullptr;
    if (recorder) {
        const bool audioEncodingAvailable = ProcessRecorder::supportsH264Export();
        auto *audioRow = new QWidget(this);
        auto *audioLayout = new QHBoxLayout(audioRow);
        audioLayout->setContentsMargins(0, 0, 0, 0);

        m_audioPath = new QLineEdit(audioRow);
        m_audioPath->setObjectName(QStringLiteral("videoExportBackgroundAudioPath"));
        m_audioPath->setReadOnly(true);
        m_audioPath->setPlaceholderText(tr("Sem música de fundo"));
        auto *browseAudio = new QPushButton(tr("Escolher…"), audioRow);
        browseAudio->setObjectName(QStringLiteral("videoExportChooseAudioButton"));
        auto *clearAudio = new QPushButton(tr("Remover"), audioRow);
        clearAudio->setObjectName(QStringLiteral("videoExportClearAudioButton"));
        clearAudio->setEnabled(false);
        browseAudio->setEnabled(audioEncodingAvailable);
        clearAudio->setEnabled(false);
        audioLayout->addWidget(m_audioPath, 1);
        audioLayout->addWidget(browseAudio);
        audioLayout->addWidget(clearAudio);
        form->addRow(tr("Música de fundo:"), audioRow);

        m_audioVolume = new QSpinBox(this);
        m_audioVolume->setObjectName(QStringLiteral("videoExportBackgroundAudioVolume"));
        m_audioVolume->setRange(0, 200);
        m_audioVolume->setValue(70);
        m_audioVolume->setSuffix(QStringLiteral(" %"));
        m_audioVolume->setEnabled(false);
        form->addRow(tr("Volume da música:"), m_audioVolume);

        connect(browseAudio, &QPushButton::clicked, this, [this, clearAudio] {
            const QString selected = QFileDialog::getOpenFileName(
                this, tr("Escolher música de fundo"), QString(),
                tr("Áudio (*.mp3 *.wav *.m4a *.aac *.ogg *.flac *.opus *.wma);;"
                   "Todos os arquivos (*)"));
            if (selected.isEmpty())
                return;
            m_audioFilePath = QFileInfo(selected).absoluteFilePath();
            m_audioPath->setText(QFileInfo(selected).fileName());
            m_audioPath->setToolTip(m_audioFilePath);
            m_audioVolume->setEnabled(true);
            clearAudio->setEnabled(true);
        });
        connect(clearAudio, &QPushButton::clicked, this, [this, clearAudio] {
            m_audioFilePath.clear();
            m_audioPath->clear();
            m_audioPath->setToolTip(QString());
            m_audioVolume->setEnabled(false);
            clearAudio->setEnabled(false);
        });

        audioNote = new QLabel(
            audioEncodingAvailable
                ? tr("A música é repetida até o fim do vídeo e incorporada em MP4/MOV. "
                     "AVI não suporta trilha sonora nesta exportação.")
                : tr("Para incluir música, instale o FFmpeg com suporte a H.264. "
                     "Sem ele, a exportação disponível é AVI, sem áudio."),
            this);
        audioNote->setObjectName(QStringLiteral("videoExportAudioNote"));
        audioNote->setWordWrap(true);
        audioNote->setEnabled(audioEncodingAvailable);
    }

    root->addLayout(form);
    if (audioNote)
        root->addWidget(audioNote);

    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("videoExportSummary"));
    m_summary->setWordWrap(true);
    root->addWidget(m_summary);

    connect(m_duration, qOverload<int>(&QSpinBox::valueChanged),
            this, &VideoExportDialog::updateSummary);
    connect(m_fps, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &VideoExportDialog::updateSummary);
    connect(m_resolution, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &VideoExportDialog::updateSummary);
    connect(m_quality, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &VideoExportDialog::updateSummary);
    updateSummary();

    auto *note = new QLabel(
        tr("A proporção do desenho é preservada. A gravação original já é comprimida; "
           "a opção de qualidade não recupera detalhes que não foram capturados."),
        this);
    note->setWordWrap(true);
    note->setObjectName(QStringLiteral("videoExportNote"));
    root->addWidget(note);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    buttons->setObjectName(QStringLiteral("videoExportButtons"));
    buttons->button(QDialogButtonBox::Save)->setText(tr("Continuar"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);

    setStyleSheet(QStringLiteral(R"(
QDialog#videoExportDialog { background: #20232b; color: #edf1f7; }
QLabel { color: #edf1f7; }
#videoExportDescription { color: #c8d0dc; }
#videoExportPreviewTitle { color: #edf1f7; font-weight: 600; }
#videoExportPreviewImage { background: #151820; border: 1px solid #4a5668; border-radius: 8px; }
#videoExportPreviewPosition { color: #aab3c2; font-size: 10px; }
#videoExportNote { color: #aab3c2; font-size: 10px; }
#videoExportSummary { color: #d8e4f5; background: #303744; border: 1px solid #4a5668; border-radius: 7px; padding: 10px; }
QComboBox, QSpinBox, QLineEdit { background: #303744; color: #edf1f7; border: 1px solid #4a5668; border-radius: 6px; padding: 6px 8px; }
QDialogButtonBox QPushButton { background: #303744; color: #edf1f7; border: 1px solid #4a5668; border-radius: 6px; padding: 7px 16px; }
QDialogButtonBox QPushButton:hover { background: #3d4859; }
)"));
}

VideoExportOptions VideoExportDialog::options() const
{
    VideoExportOptions result;
    result.fps = m_fps ? m_fps->currentData().toInt() : 30;
    result.targetDurationSeconds = m_duration ? m_duration->value() : 30;
    result.maxDimension = m_resolution ? m_resolution->currentData().toInt() : 0;
    result.quality = m_quality ? m_quality->currentData().toInt() : 88;
    result.backgroundAudioPath = m_audioFilePath;
    result.backgroundAudioVolume = m_audioVolume ? m_audioVolume->value() : 70;
    return result;
}

void VideoExportDialog::updatePreview()
{
    if (!m_previewStage || !m_previewImage || !m_previewPosition)
        return;
    const int stage = m_previewStage->currentIndex();
    if (stage < 0 || stage >= m_previewFrames.size())
        return;
    const QImage &frame = m_previewFrames.at(stage);
    if (frame.isNull()) {
        m_previewImage->clear();
        m_previewPosition->setText(tr("O quadro selecionado não está disponível."));
        return;
    }
    const QSize available = QSize(520, 190);
    const QImage fitted = frame.scaled(
        available, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    m_previewImage->setPixmap(QPixmap::fromImage(fitted));
    const int sourceIndex = m_previewFrameIndices.at(stage);
    m_previewImage->setProperty("sourceFrameIndex", sourceIndex);
    m_previewImage->setProperty("sourceFrameSize", frame.size());
    m_previewPosition->setText(
        tr("Quadro %1 de %2 · %3 × %4 px")
            .arg(sourceIndex + 1)
            .arg(m_recordingFrameCount)
            .arg(frame.width())
            .arg(frame.height()));
}

void VideoExportDialog::updateSummary()
{
    if (!m_summary)
        return;
    const VideoExportOptions selected = options();
    const qint64 frameCount = qint64(selected.fps) * selected.targetDurationSeconds;
    const QString resolution = selected.maxDimension > 0
        ? tr("%1 px no lado maior").arg(selected.maxDimension)
        : tr("original (até %1 px)").arg(ProcessRecorder::MaxSide);
    QString quality;
    if (selected.quality <= 60)
        quality = tr("econômica");
    else if (selected.quality <= 75)
        quality = tr("equilibrada");
    else
        quality = tr("alta");
    m_summary->setText(
        tr("Prévia do vídeo: %1 s · %2 FPS · %3 quadros · %4 · qualidade %5.")
            .arg(selected.targetDurationSeconds)
            .arg(selected.fps)
            .arg(frameCount)
            .arg(resolution)
            .arg(quality));
}
