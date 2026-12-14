#include "ui/ArtworkViewerDialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QLocale>
#include <QPushButton>
#include <QResizeEvent>
#include <QVBoxLayout>

namespace {

class ArtworkPreview final : public QLabel
{
public:
    explicit ArtworkPreview(const QImage &image, QWidget *parent = nullptr)
        : QLabel(parent), m_image(image)
    {
        setAlignment(Qt::AlignCenter);
        setMinimumSize(480, 320);
        setObjectName(QStringLiteral("artworkViewerPreview"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        if (!m_image.isNull()) {
            setPixmap(QPixmap::fromImage(m_image).scaled(
                size() - QSize(32, 32), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
    }

private:
    QImage m_image;
};

} // namespace

ArtworkViewerDialog::ArtworkViewerDialog(const QString &title, const QImage &artwork,
                                         const QSize &canvasSize, const QDateTime &modified,
                                         bool hasSpeedpaint, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("artworkViewerDialog"));
    setWindowTitle(title + QStringLiteral(" — ArisPaint"));
    setMinimumSize(700, 520);
    resize(1080, 760);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 18, 22, 20);
    root->setSpacing(14);

    auto *headingRow = new QHBoxLayout;
    auto *headingColumn = new QVBoxLayout;
    headingColumn->setSpacing(3);

    auto *heading = new QLabel(title, this);
    heading->setObjectName(QStringLiteral("artworkViewerTitle"));
    auto *details = new QLabel(
        tr("%1 × %2 px   •   Modificado em %3")
            .arg(canvasSize.width()).arg(canvasSize.height())
            .arg(QLocale().toString(modified, QLocale::ShortFormat)), this);
    details->setObjectName(QStringLiteral("artworkViewerDetails"));
    headingColumn->addWidget(heading);
    headingColumn->addWidget(details);
    headingRow->addLayout(headingColumn);
    headingRow->addStretch();

    auto *preview = new ArtworkPreview(artwork, this);

    auto *actions = new QHBoxLayout;
    auto *editButton = new QPushButton(tr("Editar desenho"), this);
    editButton->setObjectName(QStringLiteral("artworkViewerEditButton"));
    auto *playButton = new QPushButton(tr("Reproduzir"), this);
    playButton->setObjectName(QStringLiteral("artworkViewerPlayButton"));
    playButton->setEnabled(hasSpeedpaint);
    playButton->setToolTip(hasSpeedpaint
        ? tr("Assistir ao vídeo de evolução desta ilustração.")
        : tr("Ainda não existe uma gravação salva para este projeto."));
    auto *exportButton = new QPushButton(tr("Salvar vídeo…"), this);
    exportButton->setObjectName(QStringLiteral("artworkViewerExportButton"));
    exportButton->setEnabled(hasSpeedpaint);
    auto *closeButton = new QPushButton(tr("Fechar"), this);
    closeButton->setObjectName(QStringLiteral("artworkViewerCloseButton"));

    editButton->setDefault(true);
    connect(editButton, &QPushButton::clicked, this, [this] {
        m_action = Action::Edit;
        accept();
    });
    connect(playButton, &QPushButton::clicked, this, [this] {
        m_action = Action::PlaySpeedpaint;
        accept();
    });
    connect(exportButton, &QPushButton::clicked, this, [this] {
        m_action = Action::ExportSpeedpaint;
        accept();
    });
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);

    actions->addWidget(playButton);
    actions->addWidget(exportButton);
    actions->addStretch();
    actions->addWidget(editButton);
    actions->addWidget(closeButton);

    root->addLayout(headingRow);
    root->addWidget(preview, 1);
    root->addLayout(actions);

    setStyleSheet(QStringLiteral(R"(
QDialog#artworkViewerDialog { background: #20232b; }
#artworkViewerTitle { color: #f2f4f8; font-size: 20px; font-weight: 700; }
#artworkViewerDetails { color: #aab3c2; font-size: 11px; }
#artworkViewerPreview { background: #151820; border: 1px solid #343b49; border-radius: 10px; }
QPushButton { background: #303744; color: #edf1f7; border: 1px solid #4a5668; border-radius: 7px; padding: 9px 15px; }
QPushButton:hover { background: #3d4859; }
QPushButton:disabled { color: #747d8c; background: #282e38; }
QPushButton#artworkViewerEditButton { background: #376cc0; border-color: #4b80d2; }
QPushButton#artworkViewerEditButton:hover { background: #477ccc; }
)"));
}
