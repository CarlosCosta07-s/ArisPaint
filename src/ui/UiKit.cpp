#include <QToolButton>
#include "ui/UiKit.h"

#include "ui/Theme.h"

#include <QAbstractButton>
#include <QApplication>
#include <QColorDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QSlider>
#include <QStyle>
#include <QStyleFactory>

#include <cmath>

namespace UiKit {

namespace {

// Aplica o padrão a qualquer janela no momento em que ela aparece.
class Standard : public QObject {
public:
    using QObject::QObject;

    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() != QEvent::Show)
            return false;
        if (auto *box = qobject_cast<QDialogButtonBox *>(object)) {
            standardizeButtons(box);
            return false;
        }
        auto *dialog = qobject_cast<QDialog *>(object);
        if (!dialog || qobject_cast<QMessageBox *>(dialog) || qobject_cast<QFileDialog *>(dialog)
            || qobject_cast<QColorDialog *>(dialog))
            return false;
        if (QLayout *layout = dialog->layout()) {
            layout->setContentsMargins(18, 16, 18, 16);
            layout->setSpacing(10);
        }
        dialog->setMinimumWidth(qMax(dialog->minimumWidth(), 360));
        addSliderValues(dialog);
        return false;
    }
};

}

void standardizeButtons(QDialogButtonBox *box)
{
    const auto *dialog = qobject_cast<QDialog *>(box->window());
    const bool question = qobject_cast<const QMessageBox *>(dialog)
        || qobject_cast<const QInputDialog *>(dialog)
        || qobject_cast<const QColorDialog *>(dialog);
    const QFileDialog *files = qobject_cast<const QFileDialog *>(dialog);
    for (QAbstractButton *button : box->buttons()) {
        QString text;
        switch (box->standardButton(button)) {
        case QDialogButtonBox::Ok:
            text = button->property("label").toString();
            if (text.isEmpty())
                text = question ? QStringLiteral("OK") : QStringLiteral("Aplicar");
            break;
        case QDialogButtonBox::Cancel: text = QStringLiteral("Cancelar"); break;
        case QDialogButtonBox::Yes: text = QStringLiteral("Sim"); break;
        case QDialogButtonBox::No: text = QStringLiteral("Não"); break;
        case QDialogButtonBox::Close: text = QStringLiteral("Fechar"); break;
        default: break;
        }
        if (!text.isEmpty() && !files)
            button->setText(text);
        const auto role = box->buttonRole(button);
        button->setProperty("primary", role == QDialogButtonBox::AcceptRole
                                           || role == QDialogButtonBox::YesRole);
        button->style()->unpolish(button);
        button->style()->polish(button);
    }
}

void addSliderValues(QWidget *root)
{
    const auto sliders = root->findChildren<QSlider *>();
    for (QSlider *slider : sliders) {
        QWidget *page = slider->parentWidget();
        if (!page || slider->property("hasValue").toBool())
            continue;
        // O formulário pode estar aninhado em outro layout do mesmo widget.
        QFormLayout *form = nullptr;
        int row = -1;
        QFormLayout::ItemRole role = QFormLayout::FieldRole;
        for (QFormLayout *candidate : page->findChildren<QFormLayout *>()) {
            candidate->getWidgetPosition(slider, &row, &role);
            if (row >= 0) {
                form = candidate;
                break;
            }
        }
        if (!form)
            continue;
        auto *holder = new QWidget;
        delete form->replaceWidget(slider, holder);
        auto *line = new QHBoxLayout(holder);
        line->setContentsMargins(0, 0, 0, 0);
        line->setSpacing(8);
        auto makeStep = [slider](const QString &text, int delta) {
            auto *b = new QToolButton;
            b->setText(text);
            b->setProperty("sliderStep", true);
            b->setAutoRepeat(true);
            b->setFocusPolicy(Qt::NoFocus);
            b->setFixedSize(26, 26);
            QObject::connect(b, &QToolButton::clicked, slider,
                             [slider, delta] { slider->setValue(slider->value() + delta); });
            return b;
        };
        auto *minus = makeStep(QStringLiteral("−"), -1);
        minus->setObjectName(QStringLiteral("sliderMinus"));
        auto *plus = makeStep(QStringLiteral("+"), 1);
        plus->setObjectName(QStringLiteral("sliderPlus"));
        line->addWidget(minus);
        line->addWidget(slider, 1);
        line->addWidget(plus);
        auto *value = new QLabel;
        value->setObjectName(QStringLiteral("sliderValue"));
        value->setMinimumWidth(46);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        line->addWidget(value);
        auto show = [slider, value] {
            const int decimals = slider->property("decimals").toInt();
            const QString number = decimals > 0
                ? QString::number(slider->value() / std::pow(10.0, decimals), 'f', decimals)
                : QString::number(slider->value());
            value->setText(number + slider->property("suffix").toString());
        };
        QObject::connect(slider, &QSlider::valueChanged, value, show);
        show();
        slider->setProperty("hasValue", true);
    }
}

void apply(QApplication &app)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette dark(QColor(70, 73, 80), QColor(39, 41, 45));
    dark.setColor(QPalette::Base, QColor(36, 38, 43));
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
        dark.setColor(role, QColor(225, 225, 230));
    dark.setColor(QPalette::Highlight, QColor(76, 159, 255));
    dark.setColor(QPalette::HighlightedText, Qt::white);
    app.setPalette(dark);
    app.setStyleSheet(arisStyleSheet());
    app.installEventFilter(new Standard(&app));
}

}
