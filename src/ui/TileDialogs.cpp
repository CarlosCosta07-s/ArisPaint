#include "ui/TileDialogs.h"

#include "core/Document.h"
#include "core/Tile.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>

namespace TileUi {

bool offsetActiveLayer(QWidget *parent, Document &doc)
{
    const QImage layer = doc.activeLayer().image;
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("tileOffsetDialog"));
    dialog.setWindowTitle(QObject::tr("Deslocar com repetição"));
    auto *form = new QFormLayout(&dialog);
    auto *hint = new QLabel(QObject::tr("O que sai por um lado volta pelo outro. Use metade da tela "
                                        "para levar a emenda ao centro e retocá-la."));
    hint->setWordWrap(true);
    form->addRow(hint);
    auto *x = new QSpinBox;
    x->setObjectName(QStringLiteral("tileOffsetX"));
    x->setRange(-layer.width(), layer.width());
    x->setSuffix(QObject::tr(" px"));
    auto *y = new QSpinBox;
    y->setObjectName(QStringLiteral("tileOffsetY"));
    y->setRange(-layer.height(), layer.height());
    y->setSuffix(QObject::tr(" px"));
    form->addRow(QObject::tr("Horizontal"), x);
    form->addRow(QObject::tr("Vertical"), y);
    auto *half = new QPushButton(QObject::tr("Metade da tela"));
    half->setObjectName(QStringLiteral("tileOffsetHalf"));
    QObject::connect(half, &QPushButton::clicked, &dialog, [=] {
        x->setValue(layer.width() / 2);
        y->setValue(layer.height() / 2);
    });
    form->addRow(half);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    if (dialog.exec() != QDialog::Accepted || (x->value() == 0 && y->value() == 0))
        return false;
    const QImage moved = Tile::offset(layer, x->value(), y->value());
    doc.replacePixels(doc.activeIndex(), QRect(QPoint(), moved.size()), moved,
                      QObject::tr("Deslocar com repetição"));
    return true;
}

void previewRepeat(QWidget *parent, Document &doc)
{
    const QImage tiled = Tile::repeat(doc.composite(), 3, 3);
    auto *dialog = new QDialog(parent);
    dialog->setObjectName(QStringLiteral("tilePreviewDialog"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(QObject::tr("Prévia da repetição 3 × 3"));
    auto *form = new QFormLayout(dialog);
    auto *view = new QLabel;
    view->setObjectName(QStringLiteral("tilePreviewView"));
    view->setPixmap(QPixmap::fromImage(tiled.scaled(640, 640, Qt::KeepAspectRatio,
                                                    Qt::SmoothTransformation)));
    form->addRow(view);
    auto *info = new QLabel(QObject::tr("Diferença nas emendas: %1 (0 = perfeita)")
        .arg(QString::number(Tile::seamError(doc.composite()), 'f', 1)));
    info->setObjectName(QStringLiteral("tileSeamInfo"));
    form->addRow(info);
    dialog->show();
}

}
