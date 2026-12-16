#include "ui/ColorSliders.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>
#include <QToolButton>

ColorSliders::ColorSliders(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("colorSliders"));
    auto *root = new QVBoxLayout;
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(6);
    setLayout(root);

    auto *modes = new QHBoxLayout;
    modes->setSpacing(0);
    m_rgbButton = new QToolButton;
    m_rgbButton->setObjectName(QStringLiteral("colorModeRgb"));
    m_rgbButton->setText(tr("RGB"));
    m_hsbButton = new QToolButton;
    m_hsbButton->setObjectName(QStringLiteral("colorModeHsb"));
    m_hsbButton->setText(tr("HSB"));
    for (QToolButton *b : {m_rgbButton, m_hsbButton}) {
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setFocusPolicy(Qt::NoFocus);
        b->setMinimumHeight(28);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        modes->addWidget(b);
    }
    m_rgbButton->setChecked(true);
    root->addLayout(modes);

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(6);
    grid->setVerticalSpacing(4);
    for (int i = 0; i < 4; ++i) {
        m_names[i] = new QLabel;
        m_names[i]->setMinimumWidth(14);
        m_values[i] = new QLabel;
        m_values[i]->setObjectName(QStringLiteral("colorSliderValue%1").arg(i));
        m_values[i]->setMinimumWidth(44);
        m_values[i]->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_sliders[i] = new QSlider(Qt::Horizontal);
        m_sliders[i]->setObjectName(QStringLiteral("colorSlider%1").arg(i));
        auto *minus = new QToolButton;
        minus->setText(QStringLiteral("−"));
        minus->setObjectName(QStringLiteral("colorSliderMinus%1").arg(i));
        auto *plus = new QToolButton;
        plus->setText(QStringLiteral("+"));
        plus->setObjectName(QStringLiteral("colorSliderPlus%1").arg(i));
        for (QToolButton *b : {minus, plus}) {
            b->setAutoRepeat(true);
            b->setFocusPolicy(Qt::NoFocus);
            b->setFixedSize(26, 26);
        }
        connect(minus, &QToolButton::clicked, this, [this, i] {
            m_sliders[i]->setValue(m_sliders[i]->value() - 1);
        });
        connect(plus, &QToolButton::clicked, this, [this, i] {
            m_sliders[i]->setValue(m_sliders[i]->value() + 1);
        });
        connect(m_sliders[i], &QSlider::valueChanged, this, [this] { edited(); });
        grid->addWidget(m_names[i], i, 0);
        grid->addWidget(minus, i, 1);
        grid->addWidget(m_sliders[i], i, 2);
        grid->addWidget(plus, i, 3);
        grid->addWidget(m_values[i], i, 4);
    }
    grid->setColumnStretch(2, 1);
    root->addLayout(grid);

    connect(m_rgbButton, &QToolButton::clicked, this, [this] { setMode(Mode::Rgb); });
    connect(m_hsbButton, &QToolButton::clicked, this, [this] { setMode(Mode::Hsb); });
    refresh();
}

QColor ColorSliders::color() const
{
    return m_color;
}

void ColorSliders::setColor(const QColor &color)
{
    m_color = color;
    refresh();
}

void ColorSliders::setMode(Mode mode)
{
    m_mode = mode;
    {
        QSignalBlocker a(m_rgbButton), b(m_hsbButton);
        m_rgbButton->setChecked(mode == Mode::Rgb);
        m_hsbButton->setChecked(mode == Mode::Hsb);
    }
    refresh();
}

void ColorSliders::refresh()
{
    m_updating = true;
    const bool rgb = m_mode == Mode::Rgb;
    const QStringList names = rgb ? QStringList{tr("R"), tr("G"), tr("B"), tr("A")}
                                  : QStringList{tr("H"), tr("S"), tr("B"), tr("A")};
    int hue = m_color.hsvHue();
    if (hue < 0)
        hue = m_hueMemory;
    else
        m_hueMemory = hue;
    const int values[4] = {rgb ? m_color.red() : hue,
                           rgb ? m_color.green() : qRound(m_color.hsvSaturationF() * 100),
                           rgb ? m_color.blue() : qRound(m_color.valueF() * 100),
                           qRound(m_color.alphaF() * 100)};
    const int maxima[4] = {rgb ? 255 : 359, rgb ? 255 : 100, rgb ? 255 : 100, 100};
    const char *units[4] = {rgb ? "" : "°", rgb ? "" : "%", rgb ? "" : "%", "%"};
    for (int i = 0; i < 4; ++i) {
        m_names[i]->setText(names.at(i));
        m_sliders[i]->setRange(0, maxima[i]);
        m_sliders[i]->setValue(values[i]);
        m_values[i]->setText(QString::number(values[i]) + QString::fromLatin1(units[i]));
    }
    m_updating = false;
}

void ColorSliders::edited()
{
    if (m_updating)
        return;
    QColor c;
    if (m_mode == Mode::Rgb) {
        c = QColor(m_sliders[0]->value(), m_sliders[1]->value(), m_sliders[2]->value());
    } else {
        m_hueMemory = m_sliders[0]->value();
        c = QColor::fromHsvF(m_sliders[0]->value() / 360.0, m_sliders[1]->value() / 100.0,
                             m_sliders[2]->value() / 100.0);
    }
    c.setAlphaF(m_sliders[3]->value() / 100.0);
    m_color = c;
    for (int i = 0; i < 4; ++i)
        m_values[i]->setText(QString::number(m_sliders[i]->value())
                             + (i == 3 || m_mode == Mode::Hsb ? (i == 0 ? QStringLiteral("°")
                                                                         : QStringLiteral("%"))
                                                               : QString()));
    emit colorChanged(c);
}
