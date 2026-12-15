#include "ui/Navigator.h"

#include "core/Document.h"
#include "ui/Canvas.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QUndoStack>
#include <QVBoxLayout>

NavigatorView::NavigatorView(Document *document, Canvas *canvas, QWidget *parent)
    : QWidget(parent), m_document(document), m_canvas(canvas)
{
    setObjectName(QStringLiteral("navigatorView"));
    setMinimumHeight(110);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("Clique ou arraste para mover a visão."));
    // A composição é refeita só depois que as mudanças param por um instante.
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(200);
    connect(&m_refreshTimer, &QTimer::timeout, this, &NavigatorView::refresh);
    const auto later = [this] { m_refreshTimer.start(); };
    connect(document->undoStack(), &QUndoStack::indexChanged, this, later);
    connect(document, &Document::layersChanged, this, later);
    connect(document, &Document::replaced, this, later);
    // Pan, zoom e giro sempre repintam a tela: a moldura acompanha.
    canvas->installEventFilter(this);
}

bool NavigatorView::eventFilter(QObject *object, QEvent *event)
{
    if (object == m_canvas && event->type() == QEvent::Paint && isVisible())
        update();
    return false;
}

void NavigatorView::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refresh();
}

void NavigatorView::refresh()
{
    if (!m_document || !isVisible())
        return;
    const QImage art = m_document->composite();
    m_imageSize = art.size();
    m_thumbnail = art.isNull() ? QImage()
        : art.scaled(QSize(520, 360), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    update();
}

QRectF NavigatorView::imageArea() const
{
    if (m_imageSize.isEmpty())
        return {};
    const QSizeF size = QSizeF(m_imageSize).scaled(QSizeF(width() - 12, height() - 12),
                                                   Qt::KeepAspectRatio);
    return QRectF(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size);
}

void NavigatorView::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(20, 19, 28));
    const QRectF area = imageArea();
    if (area.isEmpty() || !m_canvas)
        return;
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.fillRect(area, QColor(230, 230, 236));
    painter.drawImage(area, m_thumbnail);

    // Os cantos da tela, levados para coordenadas do desenho: a matriz da
    // visão é reconstruída a partir de três pontos para incluir giro e espelho.
    const QPointF origin = m_canvas->toWidget(QPointF(0, 0));
    const QPointF x = m_canvas->toWidget(QPointF(1, 0)) - origin;
    const QPointF y = m_canvas->toWidget(QPointF(0, 1)) - origin;
    const QTransform view(x.x(), x.y(), y.x(), y.y(), origin.x(), origin.y());
    QPolygonF visible = view.inverted().map(QPolygonF(QRectF(m_canvas->rect())));
    const qreal scale = area.width() / m_imageSize.width();
    for (QPointF &point : visible)
        point = area.topLeft() + point * scale;
    painter.setClipRect(rect());
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(124, 108, 242), 2));
    painter.drawPolygon(visible);
}

void NavigatorView::goTo(const QPointF &position)
{
    const QRectF area = imageArea();
    if (area.isEmpty() || !m_canvas)
        return;
    const QPointF target = (position - area.topLeft()) * (m_imageSize.width() / area.width());
    m_canvas->centerOn(target);
    update();
}

void NavigatorView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        goTo(event->position());
}

void NavigatorView::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton)
        goTo(event->position());
}

QWidget *makeNavigatorPanel(Document *document, Canvas *canvas, QWidget *parent)
{
    auto *panel = new QWidget(parent);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    layout->addWidget(new NavigatorView(document, canvas, panel), 1);
    auto *row = new QHBoxLayout;
    row->setSpacing(4);
    const auto add = [panel, row](const QString &text, const QString &tip, const char *name) {
        auto *button = new QToolButton(panel);
        button->setObjectName(QLatin1String(name));
        button->setText(text);
        button->setToolTip(tip);
        button->setAccessibleName(tip);
        button->setFocusPolicy(Qt::NoFocus);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        row->addWidget(button);
        return button;
    };
    const auto zoom = [canvas](qreal factor) {
        canvas->zoomBy(factor, QRectF(canvas->rect()).center());
    };
    QObject::connect(add(QStringLiteral("−"), NavigatorView::tr("Afastar"), "navigatorZoomOut"),
                     &QToolButton::clicked, canvas, [zoom] { zoom(0.8); });
    QObject::connect(add(QStringLiteral("+"), NavigatorView::tr("Aproximar"), "navigatorZoomIn"),
                     &QToolButton::clicked, canvas, [zoom] { zoom(1.25); });
    QObject::connect(add(NavigatorView::tr("Ajustar"), NavigatorView::tr("Ajustar à janela"),
                         "navigatorFit"),
                     &QToolButton::clicked, canvas, [canvas] { canvas->resetView(); });
    QObject::connect(add(QStringLiteral("↻"), NavigatorView::tr("Girar a visão"),
                         "navigatorRotate"),
                     &QToolButton::clicked, canvas, [canvas] { canvas->rotateView(15); });
    QObject::connect(add(QStringLiteral("⇋"), NavigatorView::tr("Espelhar a visão"),
                         "navigatorFlip"),
                     &QToolButton::clicked, canvas, [canvas] { canvas->flipView(); });
    layout->addLayout(row);
    return panel;
}
