#include "ui/Timeline.h"

#include "core/Animation.h"
#include "core/Document.h"
#include "core/Gif.h"
#include "core/ProcessRecorder.h"
#include "ui/Canvas.h"

#include <QApplication>
#include <QCheckBox>
#include <QDataStream>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIODevice>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

Timeline::Timeline(Document *doc, Canvas *canvas, QWidget *parent)
    : QFrame(parent), m_doc(doc), m_canvas(canvas)
{
    setObjectName(QStringLiteral("timeline"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 6, 12, 6);
    layout->setSpacing(4);
    auto *bar = new QHBoxLayout;
    bar->setSpacing(4);
    auto button = [&](const QString &text, const QString &name, const QString &tip) {
        auto *b = new QToolButton;
        b->setText(text);
        b->setObjectName(name);
        b->setToolTip(tip);
        b->setFocusPolicy(Qt::NoFocus);
        b->setMinimumHeight(30);
        bar->addWidget(b);
        return b;
    };
    m_playButton = button(tr("Reproduzir"), QStringLiteral("playButton"), tr("Reproduzir ou parar"));
    connect(m_playButton, &QToolButton::clicked, this, [this] { setPlaying(!playing()); });
    connect(button(tr("+ Quadro"), QStringLiteral("addFrameButton"), tr("Novo quadro vazio")),
            &QToolButton::clicked, this, &Timeline::addFrame);
    connect(button(tr("Duplicar"), QStringLiteral("duplicateFrameButton"), tr("Duplicar quadro")),
            &QToolButton::clicked, this, &Timeline::duplicateFrame);
    connect(button(tr("Excluir"), QStringLiteral("removeFrameButton"), tr("Excluir quadro")),
            &QToolButton::clicked, this, &Timeline::removeFrame);
    connect(button(QStringLiteral("←"), QStringLiteral("frameLeftButton"), tr("Mover para antes")),
            &QToolButton::clicked, this, [this] { moveFrame(-1); });
    connect(button(QStringLiteral("→"), QStringLiteral("frameRightButton"), tr("Mover para depois")),
            &QToolButton::clicked, this, [this] { moveFrame(1); });
    bar->addStretch();
    bar->addWidget(new QLabel(tr("Quadros/s")));
    m_fps = new QSpinBox;
    m_fps->setObjectName(QStringLiteral("fpsSpin"));
    m_fps->setRange(1, 30);
    bar->addWidget(m_fps);
    m_onion = new QCheckBox(tr("Papel de seda"));
    m_onion->setObjectName(QStringLiteral("onionCheck"));
    m_onion->setToolTip(tr("Mostra o quadro anterior em vermelho e o seguinte em verde."));
    m_onion->setChecked(true);
    m_background = new QCheckBox(tr("Fundo fixo"));
    m_background->setObjectName(QStringLiteral("fixedBackgroundCheck"));
    m_background->setToolTip(tr("A camada ou pasta de baixo aparece em todos os quadros."));
    bar->addWidget(m_onion);
    bar->addWidget(m_background);
    connect(button(tr("Exportar…"), QStringLiteral("exportAnimationButton"),
                   tr("GIF, vídeo AVI ou sequência de imagens")),
            &QToolButton::clicked, this, &Timeline::exportAnimation);
    layout->addLayout(bar);

    m_list = new QListWidget;
    m_list->setObjectName(QStringLiteral("frameList"));
    m_list->setViewMode(QListView::IconMode);
    m_list->setFlow(QListView::LeftToRight);
    m_list->setWrapping(false);
    m_list->setMovement(QListView::Static);
    m_list->setIconSize(QSize(80, 56));
    m_list->setFixedHeight(96);
    m_list->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(m_list);

    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!m_updating && row >= 0)
            selectFrame(row);
    });
    connect(m_fps, &QSpinBox::valueChanged, this, [this](int fps) {
        AnimationSettings s = m_doc->animation();
        s.fps = fps;
        m_doc->setAnimation(s);
    });
    connect(m_background, &QCheckBox::toggled, this, [this](bool on) {
        AnimationSettings s = m_doc->animation();
        s.background = on;
        m_doc->setAnimation(s);
    });
    connect(m_onion, &QCheckBox::toggled, this, [this] { rebuild(); });

    m_refresh.setSingleShot(true);
    m_refresh.setInterval(150);
    connect(&m_refresh, &QTimer::timeout, this, &Timeline::rebuild);
    connect(&m_play, &QTimer::timeout, this, [this] {
        if (m_playback.isEmpty())
            return;
        m_position = (m_position + 1) % m_playback.size();
        m_canvas->setPlaybackImage(m_playback.at(m_position));
        const QSignalBlocker block(m_list);
        m_list->setCurrentRow(m_position);
    });
    auto changed = [this] {
        setPlaying(false);
        sync();
        m_refresh.start();
    };
    connect(m_doc, &Document::layersChanged, this, changed);
    connect(m_doc, &Document::animationChanged, this, changed);
    connect(m_doc, &Document::replaced, this, [this, changed] {
        m_thumbnails.clear();
        changed();
    });
    connect(m_doc, &Document::pixelsChanged, this, [this] {
        if (m_doc->animation().enabled)
            m_refresh.start();
    });
    connect(m_canvas, &Canvas::pressed, this, [this] { setPlaying(false); });
    hide();
}

int Timeline::frameCount() const
{
    return Animation::units(m_doc->layers()).size() - Animation::firstFrame(*m_doc);
}

int Timeline::currentFrame() const
{
    const int unit = Animation::unitOf(Animation::units(m_doc->layers()), m_doc->activeIndex());
    return unit - Animation::firstFrame(*m_doc);
}

void Timeline::selectFrame(int frame)
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = frame + Animation::firstFrame(*m_doc);
    if (frame >= 0 && unit < units.size())
        m_doc->setActiveIndex(units.at(unit).last);
}

void Timeline::sync()
{
    const AnimationSettings settings = m_doc->animation();
    setVisible(settings.enabled);
    if (!settings.enabled) {
        m_canvas->setFrameView({}, QImage());
        return;
    }
    {
        const QSignalBlocker a(m_fps), b(m_background);
        m_fps->setValue(settings.fps);
        m_background->setChecked(settings.background);
    }
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    // O papel de seda antigo sai já; o novo chega com as miniaturas.
    m_canvas->setFrameView(Animation::shownLayers(*m_doc, unit, true), QImage());
}

void Timeline::rebuild()
{
    if (!m_doc->animation().enabled)
        return;
    const auto units = Animation::units(m_doc->layers());
    const int first = Animation::firstFrame(*m_doc);
    const int current = currentFrame();

    m_updating = true;
    QHash<QByteArray, QImage> used;
    while (m_list->count() > units.size() - first)
        delete m_list->takeItem(m_list->count() - 1);
    for (int unit = first; unit < units.size(); ++unit) {
        const QVector<bool> shown = Animation::shownLayers(*m_doc, unit, true);
        QByteArray key;
        QDataStream out(&key, QIODevice::WriteOnly);
        for (int i = 0; i < m_doc->layerCount(); ++i) {
            if (!shown.at(i))
                continue;
            const Layer &l = m_doc->layer(i);
            out << l.image.cacheKey() << l.mask.cacheKey() << l.maskEnabled << l.visible
                << double(l.opacity) << qint32(l.blend) << l.clipping
                << l.adjustments.enabled << qint32(l.adjustments.brightness)
                << qint32(l.adjustments.contrast) << qint32(l.adjustments.hue)
                << qint32(l.adjustments.saturation)
                << qint32(l.adjustments.shadowsCyanRed)
                << qint32(l.adjustments.shadowsMagentaGreen)
                << qint32(l.adjustments.shadowsYellowBlue)
                << qint32(l.adjustments.midtonesCyanRed)
                << qint32(l.adjustments.midtonesMagentaGreen)
                << qint32(l.adjustments.midtonesYellowBlue)
                << qint32(l.adjustments.highlightsCyanRed)
                << qint32(l.adjustments.highlightsMagentaGreen)
                << qint32(l.adjustments.highlightsYellowBlue)
                << l.adjustments.preserveLuminosity << l.adjustmentLayer
                << l.effects.shadowEnabled << l.effects.shadowColor
                << qint32(l.effects.shadowOffsetX) << qint32(l.effects.shadowOffsetY)
                << qint32(l.effects.shadowBlur) << qint32(l.effects.shadowOpacity)
                << l.effects.outlineEnabled << l.effects.outlineColor
                << qint32(l.effects.outlineSize)
                << l.effects.glowEnabled << l.effects.glowColor
                << qint32(l.effects.glowSize) << qint32(l.effects.glowOpacity)
                << l.effects.toneEnabled << l.effects.toneSpacing << l.effects.toneAngle
                << l.effects.tintEnabled << l.effects.tintColor
                << l.adjustments.levelsBlack << l.adjustments.levelsWhite
                << l.adjustments.levelsGamma << l.adjustments.posterize
                << l.adjustments.gradientStrength << l.adjustments.gradientFrom
                << l.adjustments.gradientTo;
        }
        for (const LayerGroup &g : m_doc->groups())
            out << g.id << g.visible << double(g.opacity);
        QImage thumb = m_thumbnails.value(key);
        if (thumb.isNull()) {
            QImage page(m_doc->size(), QImage::Format_ARGB32_Premultiplied);
            page.fill(Qt::white);
            QPainter(&page).drawImage(0, 0, Animation::render(*m_doc, shown));
            thumb = page.scaled(160, 112, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        used.insert(key, thumb);
        const int row = unit - first;
        if (row >= m_list->count())
            new QListWidgetItem(m_list);
        const QPixmap pixmap = QPixmap::fromImage(thumb);
        QIcon icon(pixmap);
        icon.addPixmap(pixmap, QIcon::Selected); // a seleção não tinge a miniatura
        m_list->item(row)->setIcon(icon);
        m_list->item(row)->setText(QString::number(row + 1));
    }
    m_thumbnails = used;
    m_list->setCurrentRow(current);
    if (current >= 0)
        m_list->scrollToItem(m_list->item(current));
    m_updating = false;

    QImage onion;
    if (m_onion->isChecked() && current >= 0) {
        onion = Document::blankImage(m_doc->size());
        QPainter p(&onion);
        auto ghost = [&](int frame, const QColor &tint, qreal opacity) {
            if (frame < 0 || frame >= units.size() - first)
                return;
            QImage art = Animation::render(
                *m_doc, Animation::shownLayers(*m_doc, frame + first, false));
            QPainter colorize(&art);
            colorize.setCompositionMode(QPainter::CompositionMode_SourceIn);
            colorize.fillRect(art.rect(), tint);
            colorize.end();
            p.setOpacity(opacity);
            p.drawImage(0, 0, art);
        };
        ghost(current - 1, QColor(235, 60, 70), 0.32);
        ghost(current + 1, QColor(40, 170, 90), 0.22);
    }
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    m_canvas->setFrameView(Animation::shownLayers(*m_doc, unit, true), onion);
}

void Timeline::addFrame()
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    if (unit < 0 || !m_doc->insertBlankLayer(units.at(unit).last + 1,
                                             tr("Quadro %1").arg(currentFrame() + 2)))
        QMessageBox::information(this, tr("Animação"),
                                 tr("Não há espaço para mais um quadro (limite de camadas ou de memória)."));
}

void Timeline::duplicateFrame()
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    if (unit < 0 || !m_doc->duplicateRange(units.at(unit).first, units.at(unit).last))
        QMessageBox::information(this, tr("Animação"),
                                 tr("Não há espaço para mais um quadro (limite de camadas ou de memória)."));
}

void Timeline::removeFrame()
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    if (unit >= Animation::firstFrame(*m_doc) && frameCount() > 1)
        m_doc->removeRange(units.at(unit).first, units.at(unit).last);
}

void Timeline::moveFrame(int delta)
{
    const auto units = Animation::units(m_doc->layers());
    const int unit = Animation::unitOf(units, m_doc->activeIndex());
    const int other = unit + delta;
    const int first = Animation::firstFrame(*m_doc);
    if (unit < first || other < first || other >= units.size())
        return;
    const auto &low = units.at(qMin(unit, other));
    const auto &high = units.at(qMax(unit, other));
    m_doc->swapRanges(low.first, low.last, high.last);
}

void Timeline::setPlaying(bool on)
{
    if (on == playing())
        return;
    if (!on) {
        m_play.stop();
        m_playback.clear();
        m_playButton->setText(tr("Reproduzir"));
        m_canvas->setPlaybackImage(QImage());
        const QSignalBlocker block(m_list);
        m_list->setCurrentRow(currentFrame());
        return;
    }
    m_canvas->finishInteraction();
    if (frameCount() < 2)
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_playback = Animation::frames(*m_doc);
    QApplication::restoreOverrideCursor();
    m_position = qMax(0, currentFrame());
    m_canvas->setPlaybackImage(m_playback.value(m_position));
    m_playButton->setText(tr("Parar"));
    m_play.start(1000 / m_doc->animation().fps);
}

void Timeline::exportAnimation()
{
    setPlaying(false);
    m_canvas->finishInteraction();
    QString filter;
    QString path = QFileDialog::getSaveFileName(
        this, tr("Exportar animação"), QString(),
        tr("GIF animado (*.gif);;Vídeo AVI (*.avi);;Sequência de imagens PNG (*.png)"), &filter);
    if (path.isEmpty())
        return;
    QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix != QStringLiteral("gif") && suffix != QStringLiteral("avi")
        && suffix != QStringLiteral("png")) {
        suffix = filter.contains(QStringLiteral("*.avi")) ? QStringLiteral("avi")
            : filter.contains(QStringLiteral("*.png")) ? QStringLiteral("png")
                                                       : QStringLiteral("gif");
        path += QLatin1Char('.') + suffix;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const QVector<QImage> frames = Animation::frames(*m_doc);
    const int fps = m_doc->animation().fps;
    QString error;
    bool ok = true;
    if (suffix == QStringLiteral("gif")) {
        ok = Gif::save(frames, fps, path, &error);
    } else if (suffix == QStringLiteral("avi")) {
        ProcessRecorder video(int(frames.size()) + 4);
        for (const QImage &frame : frames) {
            QImage flat(frame.size(), QImage::Format_RGB32);
            flat.fill(Qt::white);
            QPainter(&flat).drawImage(0, 0, frame);
            video.addFrame(flat);
        }
        ok = video.saveAvi(path, fps, &error, 0);
    } else {
        const QFileInfo info(path);
        for (int i = 0; i < frames.size() && ok; ++i) {
            const QString name = info.dir().filePath(QStringLiteral("%1_%2.png")
                .arg(info.completeBaseName()).arg(i + 1, 3, 10, QLatin1Char('0')));
            ok = frames.at(i).save(name, "PNG");
            if (!ok)
                error = tr("Não foi possível gravar %1.").arg(name);
        }
    }
    QApplication::restoreOverrideCursor();
    if (!ok)
        QMessageBox::warning(this, tr("Não foi possível exportar"), error);
}
