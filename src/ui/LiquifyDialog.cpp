#include "ui/LiquifyDialog.h"

#include "core/Document.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

LiquifyView::LiquifyView(const Document &doc, const QImage &coverage, QWidget *parent)
    : QWidget(parent)
    , m_doc(doc)
    , m_coverage(coverage)
    , m_liquify(doc.activeLayer().image)
    , m_layer(m_liquify.source())
    , m_composed(Document::blankImage(doc.size()))
{
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    setMinimumSize(640, 440);
    m_hold.setInterval(30);
    connect(&m_hold, &QTimer::timeout, this, [this] { stroke(m_cursor, m_cursor); });
    compose(m_doc.rect());
}

void LiquifyView::reset()
{
    m_liquify.reset();
    m_layer = m_liquify.source();
    compose(m_doc.rect());
    update();
    emit changed();
}

QRectF LiquifyView::pageRect() const
{
    const QSizeF page = QSizeF(m_doc.size()).scaled(size(), Qt::KeepAspectRatio);
    return QRectF(QPointF((width() - page.width()) / 2, (height() - page.height()) / 2), page);
}

QPointF LiquifyView::toImage(const QPointF &widget) const
{
    const QRectF page = pageRect();
    return (widget - page.topLeft()) * (m_doc.size().width() / page.width());
}

QPointF LiquifyView::toWidget(const QPointF &image) const
{
    const QRectF page = pageRect();
    return page.topLeft() + image * (page.width() / m_doc.size().width());
}

void LiquifyView::compose(const QRect &area)
{
    if (area.isEmpty())
        return;
    {
        QPainter p(&m_layer);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.drawImage(area.topLeft(), m_liquify.result(), area);
        if (!m_coverage.isNull()) {
            // original × (1 − seleção) + deformado × seleção
            QImage inside = m_liquify.result().copy(area);
            QPainter mask(&inside);
            mask.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            mask.drawImage(QPoint(0, 0), m_coverage, area);
            mask.end();
            p.drawImage(area.topLeft(), m_liquify.source(), area);
            p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
            p.drawImage(area.topLeft(), m_coverage, area);
            p.setCompositionMode(QPainter::CompositionMode_Plus);
            p.drawImage(area.topLeft(), inside);
        }
    }
    QPainter p(&m_composed);
    p.setClipRect(area);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(area, Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.translate(area.topLeft());
    const QImage part = m_layer.copy(area); // composeLayers espera só o recorte
    composeLayers(p, m_doc.layers(), m_doc.groups(), area, m_doc.activeIndex(), &part);
}

void LiquifyView::stroke(const QPointF &from, const QPointF &to)
{
    const QRect dirty = m_liquify.apply(m_mode, toImage(from), toImage(to), m_radius, m_strength);
    if (dirty.isEmpty())
        return;
    compose(dirty);
    update();
    emit changed();
}

void LiquifyView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(120, 124, 130));
    const QRectF page = pageRect();
    p.fillRect(page, Qt::white);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(page, m_composed);
    if (m_hovering) {
        const qreal radius = m_radius * page.width() / m_doc.size().width();
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(0, 0, 0, 180), 2.5));
        p.drawEllipse(m_cursor, radius, radius);
        p.setPen(QPen(Qt::white, 1));
        p.drawEllipse(m_cursor, radius, radius);
    }
}

void LiquifyView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    m_down = true;
    m_last = m_cursor = event->position();
    if (m_mode != Liquify::Mode::Push) {
        stroke(m_cursor, m_cursor);
        m_hold.start();
    }
}

void LiquifyView::mouseMoveEvent(QMouseEvent *event)
{
    m_cursor = event->position();
    m_hovering = true;
    if (m_down && m_mode == Liquify::Mode::Push)
        stroke(m_last, m_cursor);
    m_last = m_cursor;
    update();
}

void LiquifyView::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    m_down = false;
    m_hold.stop();
}

void LiquifyView::leaveEvent(QEvent *)
{
    m_hovering = false;
    update();
}

LiquifyDialog::LiquifyDialog(const Document &doc, const QImage &coverage, QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("liquifyDialog"));
    setWindowTitle(tr("Liquefazer"));
    auto *layout = new QVBoxLayout(this);
    m_view = new LiquifyView(doc, coverage);

    auto *modes = new QHBoxLayout;
    auto *group = new QButtonGroup(this);
    const std::pair<QString, Liquify::Mode> entries[] = {
        {tr("Empurrar"), Liquify::Mode::Push},
        {tr("Inflar"), Liquify::Mode::Bloat},
        {tr("Encolher"), Liquify::Mode::Pinch},
        {tr("Girar à direita"), Liquify::Mode::TwirlRight},
        {tr("Girar à esquerda"), Liquify::Mode::TwirlLeft},
        {tr("Restaurar"), Liquify::Mode::Restore},
    };
    for (const auto &[name, mode] : entries) {
        auto *button = new QPushButton(name);
        button->setCheckable(true);
        button->setAutoDefault(false);
        button->setChecked(mode == Liquify::Mode::Push);
        group->addButton(button);
        modes->addWidget(button);
        connect(button, &QPushButton::clicked, m_view,
                [view = m_view, mode = mode] { view->setMode(mode); });
    }
    modes->addStretch();
    layout->addLayout(modes);
    layout->addWidget(m_view, 1);

    auto *form = new QFormLayout;
    auto *size = new QSlider(Qt::Horizontal);
    size->setProperty("suffix", tr(" px"));
    size->setRange(5, qBound(50, qMax(doc.size().width(), doc.size().height()) / 3, 1000));
    size->setValue(qMin(size->maximum(), qMax(doc.size().width(), doc.size().height()) / 12));
    m_view->setRadius(size->value());
    connect(size, &QSlider::valueChanged, m_view, &LiquifyView::setRadius);
    form->addRow(tr("Tamanho"), size);
    auto *strength = new QSlider(Qt::Horizontal);
    strength->setRange(5, 100);
    strength->setValue(60);
    strength->setProperty("suffix", QStringLiteral("%"));
    connect(strength, &QSlider::valueChanged, m_view,
            [view = m_view](int value) { view->setStrength(value / 100.0); });
    form->addRow(tr("Intensidade"), strength);
    layout->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *reset = buttons->addButton(tr("Recomeçar"), QDialogButtonBox::ResetRole);
    connect(reset, &QPushButton::clicked, m_view, &LiquifyView::reset);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    resize(900, 680);
}
