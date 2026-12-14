#include "ui/VectorDialog.h"

#include "core/Document.h"
#include "ui/UiKit.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

VectorView::VectorView(const Document &doc, int layer, const QVector<VectorStroke> &strokes,
                       QWidget *parent)
    : QWidget(parent), m_doc(doc), m_layer(layer), m_strokes(strokes)
{
    setMinimumSize(520, 380);
    compose();
}

QRectF VectorView::pageRect() const
{
    QSizeF size = m_doc.size();
    size.scale(this->size(), Qt::KeepAspectRatio);
    return QRectF(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size);
}

QPointF VectorView::toWidget(const QPointF &image) const
{
    const QRectF page = pageRect();
    return page.topLeft() + image * (page.width() / m_doc.size().width());
}

QPointF VectorView::toImage(const QPointF &widget) const
{
    const QRectF page = pageRect();
    return (widget - page.topLeft()) * (m_doc.size().width() / page.width());
}

void VectorView::compose()
{
    const QImage art = VectorLayer::render(m_doc.size(), m_strokes);
    m_composed = Document::blankImage(m_doc.size());
    m_composed.fill(Qt::white);
    QPainter p(&m_composed);
    composeLayers(p, m_doc.layers(), m_doc.groups(), m_doc.rect(), m_layer, &art);
    update();
}

void VectorView::select(int stroke)
{
    m_selected = stroke >= 0 && stroke < m_strokes.size() ? stroke : -1;
    emit selectionChanged();
    update();
}

void VectorView::setWidth(qreal width)
{
    if (m_selected < 0)
        return;
    VectorStroke &stroke = m_strokes[m_selected];
    const qreal oldWidth = qMax(qreal(0.5), stroke.width);
    const qreal scale = width / oldWidth;
    for (qreal &pointWidth : stroke.widths)
        pointWidth = qBound(qreal(0.5), pointWidth * scale, qreal(500.0));
    stroke.width = qBound(qreal(0.5), width, qreal(500.0));
    compose();
}

void VectorView::setColor(const QColor &color)
{
    if (m_selected < 0)
        return;
    m_strokes[m_selected].color = color;
    compose();
}

void VectorView::setFilled(bool filled)
{
    if (m_selected < 0)
        return;
    VectorStroke &stroke = m_strokes[m_selected];
    if (!stroke.closed || stroke.filled == filled)
        return;
    stroke.filled = filled;
    compose();
}

void VectorView::removeSelected()
{
    if (m_selected < 0)
        return;
    m_strokes.removeAt(m_selected);
    select(-1);
    compose();
}

void VectorView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(30, 30, 33));
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.drawImage(pageRect(), m_composed);
    if (m_selected < 0)
        return;
    const VectorStroke &stroke = m_strokes.at(m_selected);
    QPolygonF line;
    for (const QPointF &point : stroke.points)
        line << toWidget(point);
    p.setPen(QPen(QColor(74, 135, 235), 1.5));
    p.drawPolyline(line);
    p.setBrush(Qt::white);
    for (const QPointF &point : std::as_const(line))
        p.drawEllipse(point, 4.5, 4.5);
}

void VectorView::mousePressEvent(QMouseEvent *e)
{
    const QPointF at = toImage(e->position());
    const qreal reach = 9.0 * m_doc.size().width() / pageRect().width(); // 9 px na tela
    m_point = -1;
    m_body = false;
    m_last = at;
    if (m_selected >= 0) {
        const auto &points = m_strokes.at(m_selected).points;
        qreal best = reach;
        for (int i = 0; i < points.size(); ++i) {
            const qreal d = QLineF(at, points.at(i)).length();
            if (d <= best) {
                best = d;
                m_point = i;
            }
        }
        if (m_point >= 0) {
            // Botão direito apaga o ponto.
            if (e->button() == Qt::RightButton) {
                VectorStroke &stroke = m_strokes[m_selected];
                const int minimumNodes = stroke.closed ? 3 : 2;
                if (points.size() > minimumNodes) {
                    stroke.points.removeAt(m_point);
                    if (stroke.widths.size() == stroke.points.size() + 1)
                        stroke.widths.removeAt(m_point);
                    compose();
                }
                m_point = -1;
            }
            return;
        }
    }
    int hit = -1;
    for (int i = int(m_strokes.size()) - 1; i >= 0 && hit < 0; --i)
        if (VectorLayer::distance(m_strokes.at(i), at) <= reach)
            hit = i;
    select(hit);
    m_body = hit >= 0 && e->button() == Qt::LeftButton;
}

void VectorView::mouseMoveEvent(QMouseEvent *e)
{
    if (m_selected < 0 || (m_point < 0 && !m_body))
        return;
    const QPointF at = toImage(e->position());
    if (m_point >= 0) {
        m_strokes[m_selected].points[m_point] = at;
    } else {
        for (QPointF &point : m_strokes[m_selected].points)
            point += at - m_last;
    }
    m_last = at;
    compose();
}

void VectorView::mouseReleaseEvent(QMouseEvent *)
{
    m_point = -1;
    m_body = false;
}

void VectorView::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton || m_selected < 0) {
        QWidget::mouseDoubleClickEvent(e);
        return;
    }

    auto &points = m_strokes[m_selected].points;
    if (points.size() < 2)
        return;

    const QPointF at = toImage(e->position());
    const qreal reach = 9.0 * m_doc.size().width() / pageRect().width();
    qreal nearestNode = reach;
    for (const QPointF &point : std::as_const(points)) {
        if (QLineF(at, point).length() <= nearestNode) {
            e->accept();
            return; // Duplo clique sobre um nó existente não cria um ponto duplicado.
        }
    }

    qreal bestDistance = reach + m_strokes.at(m_selected).maximumWidth() / 2;
    int insertAt = -1;
    QPointF projected;
    qreal projectedWidth = m_strokes.at(m_selected).width;

    const VectorStroke &selectedStroke = m_strokes.at(m_selected);
    const int segmentCount = points.size() - 1 + (selectedStroke.closed ? 1 : 0);
    for (int i = 0; i < segmentCount; ++i) {
        const int nextIndex = (i + 1) % points.size();
        const QPointF a = points.at(i);
        const QPointF b = points.at(nextIndex);
        const QPointF delta = b - a;
        const qreal lengthSquared = QPointF::dotProduct(delta, delta);
        const qreal t = lengthSquared > 0.000001
            ? qBound(0.0, QPointF::dotProduct(at - a, delta) / lengthSquared, 1.0)
            : 0.0;
        const QPointF candidate = a + delta * t;
        const qreal distance = QLineF(at, candidate).length();
        const qreal startWidth = selectedStroke.widthAt(i);
        const qreal endWidth = selectedStroke.widthAt(nextIndex);
        const qreal localWidth = startWidth + (endWidth - startWidth) * t;
        if (distance <= reach + localWidth / 2 && distance <= bestDistance) {
            bestDistance = distance;
            insertAt = i + 1;
            projected = candidate;
            projectedWidth = localWidth;
        }
    }

    if (insertAt >= 0) {
        const bool hasPressureProfile =
            m_strokes[m_selected].widths.size() == points.size();
        points.insert(insertAt, projected);
        if (hasPressureProfile)
            m_strokes[m_selected].widths.insert(insertAt, projectedWidth);
        m_point = insertAt;
        m_body = false;
        compose();
        e->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(e);
}

VectorDialog::VectorDialog(const Document &doc, int layer, const QVector<VectorStroke> &strokes,
                           QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Editar traços"));
    resize(760, 640);
    auto *layout = new QVBoxLayout(this);
    m_view = new VectorView(doc, layer, strokes);
    m_view->setObjectName(QStringLiteral("vectorView"));
    layout->addWidget(m_view, 1);
    auto *hint = new QLabel(tr("Clique em um traço para escolher. Arraste um ponto ou o traço "
                               "inteiro; dê duplo clique sobre o contorno para inserir um ponto. "
                               "O botão direito apaga um ponto. Formas fechadas também podem ter "
                               "o preenchimento ativado ou desativado."));
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto *form = new QFormLayout;
    m_width = new QSlider(Qt::Horizontal);
    m_width->setObjectName(QStringLiteral("vectorWidth"));
    m_width->setRange(1, 200);
    m_width->setProperty("suffix", QStringLiteral(" px"));
    m_color = new QPushButton;
    m_color->setObjectName(QStringLiteral("vectorColor"));
    m_color->setAutoDefault(false);
    m_fill = new QCheckBox(tr("Preencher interior"));
    m_fill->setObjectName(QStringLiteral("vectorFill"));
    m_remove = new QPushButton(tr("Excluir traço"));
    m_remove->setObjectName(QStringLiteral("vectorRemove"));
    m_remove->setAutoDefault(false);
    form->addRow(tr("Espessura"), m_width);
    form->addRow(tr("Cor"), m_color);
    form->addRow(QString(), m_fill);
    form->addRow(QString(), m_remove);
    layout->addLayout(form);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    UiKit::standardizeButtons(buttons);
    UiKit::addSliderValues(this);

    connect(m_view, &VectorView::selectionChanged, this, &VectorDialog::refresh);
    connect(m_width, &QSlider::valueChanged, m_view, [this](int value) {
        if (!m_refreshing)
            m_view->setWidth(value);
    });
    connect(m_color, &QPushButton::clicked, this, [this] {
        if (m_view->selected() < 0)
            return;
        const QColor picked = QColorDialog::getColor(
            m_view->strokes().at(m_view->selected()).color, this, tr("Cor do traço"),
            QColorDialog::ShowAlphaChannel);
        if (picked.isValid()) {
            m_view->setColor(picked);
            refresh();
        }
    });
    connect(m_fill, &QCheckBox::toggled, m_view, [this](bool filled) {
        if (!m_refreshing)
            m_view->setFilled(filled);
    });
    connect(m_remove, &QPushButton::clicked, m_view, &VectorView::removeSelected);
    refresh();
}

void VectorDialog::refresh()
{
    const int index = m_view->selected();
    for (QWidget *w : {static_cast<QWidget *>(m_width), static_cast<QWidget *>(m_color),
                       static_cast<QWidget *>(m_remove)})
        w->setEnabled(index >= 0);
    m_fill->setEnabled(false);
    m_refreshing = true;
    if (index < 0) {
        m_color->setIcon(QIcon());
        m_fill->setChecked(false);
        m_refreshing = false;
        return;
    }
    const VectorStroke &stroke = m_view->strokes().at(index);
    m_fill->setEnabled(stroke.closed);
    m_fill->setChecked(stroke.closed && stroke.filled);
    // Escolher um traço não altera a espessura dele (que pode ter casas decimais).
    m_width->setValue(qRound(stroke.width));
    m_refreshing = false;
    QPixmap swatch(40, 16);
    swatch.fill(stroke.color);
    m_color->setIcon(QIcon(swatch));
    m_color->setIconSize(swatch.size());
}
