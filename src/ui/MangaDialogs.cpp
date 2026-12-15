#include "ui/MangaDialogs.h"

#include "core/Comic.h"
#include "core/Document.h"
#include "core/Manga.h"
#include "core/Pages.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>

namespace MangaUi {

namespace {

QString tr(const char *text) { return QObject::tr(text); }

QSpinBox *spin(QFormLayout *form, const QString &label, const char *name, int min, int max,
               int value, const QString &suffix = QString())
{
    auto *box = new QSpinBox;
    box->setObjectName(QString::fromLatin1(name));
    box->setRange(min, max);
    box->setValue(value);
    box->setSuffix(suffix);
    form->addRow(label, box);
    return box;
}

QLabel *previewLabel(QFormLayout *form, int side = 260)
{
    auto *label = new QLabel;
    label->setObjectName(QStringLiteral("mangaPreview"));
    label->setAlignment(Qt::AlignCenter);
    label->setMinimumSize(side, side);
    form->addRow(label);
    return label;
}

QDialogButtonBox *okCancel(QDialog &dialog, QFormLayout *form)
{
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    return buttons;
}

// Mostra "image" sobre papel branco dentro de "label".
void show(QLabel *label, const QImage &image)
{
    QImage page(image.size(), QImage::Format_ARGB32_Premultiplied);
    page.fill(Qt::white);
    QPainter(&page).drawImage(0, 0, image);
    label->setPixmap(QPixmap::fromImage(page));
}

bool addLayer(QWidget *parent, Document &doc, const QImage &image, const QString &name)
{
    if (image.isNull())
        return false;
    const int before = doc.layerCount();
    doc.addImageLayer(image, QPoint(), name);
    if (doc.layerCount() == before) {
        QMessageBox::warning(parent, name, tr("Não há memória para mais uma camada."));
        return false;
    }
    return true;
}

}

void populateManuscript(QWidget *parent, Document &doc, const Manga::Manuscript &m, int rows,
                        int columns, bool guides)
{
    const QSize page = doc.size();
    if (rows > 0) {
        const int edge = Manga::mmToPx(m.bleedMm + m.safeMarginMm, m.dpi);
        const int gutter = Manga::mmToPx(4, m.dpi);
        const int border = qMax(2, Manga::mmToPx(0.5, m.dpi));
        const QImage frames = Comic::frames(page, {rows, columns, edge, gutter, border});
        if (!frames.isNull())
            addLayer(parent, doc, frames, tr("Quadros"));
    }
    if (guides && addLayer(parent, doc, Manga::guides(m), tr("Guias do manuscrito")))
        doc.setLayerLocked(doc.activeIndex(), true);
    doc.setActiveIndex(1); // pronta para desenhar, abaixo dos quadros
}

bool newManuscript(QWidget *parent, Document &doc)
{
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("manuscriptDialog"));
    dialog.setWindowTitle(tr("Manuscrito de mangá"));
    auto *form = new QFormLayout(&dialog);
    auto *paper = new QComboBox;
    paper->setObjectName(QStringLiteral("manuscriptPaper"));
    const auto papers = Manga::papers();
    for (const Manga::Paper &p : papers)
        paper->addItem(p.name);
    paper->addItem(tr("Personalizado"));
    paper->setCurrentIndex(2);
    form->addRow(tr("Papel"), paper);
    auto size = [&](const QString &label, const char *name, double value) {
        auto *box = new QDoubleSpinBox;
        box->setObjectName(QString::fromLatin1(name));
        box->setRange(20, 700);
        box->setDecimals(1);
        box->setSuffix(tr(" mm"));
        box->setValue(value);
        form->addRow(label, box);
        return box;
    };
    auto *width = size(tr("Largura do papel"), "manuscriptWidth", papers.at(2).widthMm);
    auto *height = size(tr("Altura do papel"), "manuscriptHeight", papers.at(2).heightMm);
    auto *dpi = new QComboBox;
    dpi->setObjectName(QStringLiteral("manuscriptDpi"));
    for (int v : {150, 300, 350, 600})
        dpi->addItem(tr("%1 dpi").arg(v), v);
    dpi->setCurrentIndex(2);
    form->addRow(tr("Resolução"), dpi);
    auto millimetres = [&](const QString &label, const char *name, double value) {
        auto *box = new QDoubleSpinBox;
        box->setObjectName(QString::fromLatin1(name));
        box->setRange(0, 50);
        box->setDecimals(1);
        box->setSuffix(tr(" mm"));
        box->setValue(value);
        form->addRow(label, box);
        return box;
    };
    auto *bleed = millimetres(tr("Sangria"), "manuscriptBleed", 3);
    auto *safe = millimetres(tr("Margem interna (área segura)"), "manuscriptSafe", 10);
    auto *rows = spin(form, tr("Quadros: linhas"), "manuscriptRows", 0, 12, 3);
    auto *columns = spin(form, tr("Quadros: colunas"), "manuscriptColumns", 1, 12, 2);
    rows->setToolTip(tr("Zero não cria quadros; só as guias."));
    auto *guidesBox = new QCheckBox(tr("Criar guias de corte, sangria e margem"));
    guidesBox->setObjectName(QStringLiteral("manuscriptGuides"));
    guidesBox->setChecked(true);
    form->addRow(guidesBox);
    auto *mode = new QComboBox;
    mode->setObjectName(QStringLiteral("manuscriptMode"));
    mode->addItem(tr("Preto e branco (retícula e traço)"));
    mode->addItem(tr("Tons de cinza"));
    form->addRow(tr("Acabamento"), mode);
    auto *info = new QLabel;
    info->setObjectName(QStringLiteral("manuscriptInfo"));
    info->setWordWrap(true);
    form->addRow(info);
    auto *buttons = okCancel(dialog, form);

    auto read = [&] {
        Manga::Manuscript m;
        m.trimWidthMm = width->value();
        m.trimHeightMm = height->value();
        m.dpi = dpi->currentData().toInt();
        m.bleedMm = bleed->value();
        m.safeMarginMm = safe->value();
        return m;
    };
    auto refresh = [&] {
        const Manga::Manuscript m = read();
        const QSize px = Manga::canvasSize(m);
        const qint64 bytes = qint64(px.width()) * px.height() * 4;
        const bool fits = bytes * 2 <= qint64(Document::MaxDocumentBytes);
        info->setText(tr("Tela de %1 × %2 px com sangria.").arg(px.width()).arg(px.height())
                      + (fits ? QString() : tr(" Grande demais: reduza a resolução.")));
        buttons->button(QDialogButtonBox::Ok)->setEnabled(fits);
    };
    QObject::connect(paper, &QComboBox::currentIndexChanged, &dialog, [&](int i) {
        const bool custom = i >= papers.size();
        width->setEnabled(custom);
        height->setEnabled(custom);
        if (!custom) {
            width->setValue(papers.at(i).widthMm);
            height->setValue(papers.at(i).heightMm);
        }
        refresh();
    });
    for (auto *b : {width, height, bleed, safe})
        QObject::connect(b, &QDoubleSpinBox::valueChanged, &dialog, refresh);
    QObject::connect(dpi, &QComboBox::currentIndexChanged, &dialog, refresh);
    width->setEnabled(false);
    height->setEnabled(false);
    refresh();
    if (dialog.exec() != QDialog::Accepted)
        return false;

    const Manga::Manuscript m = read();
    QString error;
    if (!Pages::addBlank(doc, Manga::canvasSize(m), &error)) {
        QMessageBox::warning(parent, tr("Manuscrito de mangá"), error);
        return false;
    }
    populateManuscript(parent, doc, m, rows->value(), columns->value(), guidesBox->isChecked());
    if (mode->currentIndex() == 1)
        doc.setLayerLabelColor(1, QColor(150, 150, 150));
    return true;
}

bool addTone(QWidget *parent, Document &doc)
{
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("toneDialog"));
    dialog.setWindowTitle(tr("Retícula"));
    auto *form = new QFormLayout(&dialog);
    auto *preview = previewLabel(form);
    auto *shape = new QComboBox;
    shape->setObjectName(QStringLiteral("toneShape"));
    shape->addItems({tr("Pontos"), tr("Linhas"), tr("Grade")});
    form->addRow(tr("Trama"), shape);
    auto *density = spin(form, tr("Densidade"), "toneDensity", 1, 99, 30, QStringLiteral("%"));
    auto *lpi = spin(form, tr("Linhas por polegada"), "toneLpi", 10, 150, 60);
    auto *angle = spin(form, tr("Ângulo"), "toneAngle", 0, 90, 45, QStringLiteral("°"));
    okCancel(dialog, form);

    auto spec = [&](const QSize &, int dpiValue) {
        Manga::Tone t;
        t.shape = Manga::ToneShape(shape->currentIndex());
        t.density = density->value();
        t.lpi = lpi->value();
        t.angle = angle->value();
        t.dpi = dpiValue;
        return t;
    };
    auto refresh = [&] {
        // A prévia mostra o mesmo número de pontos por página, em escala reduzida.
        const QSize small = doc.size().scaled(260, 260, Qt::KeepAspectRatio);
        show(preview, Manga::tone(small, spec(small, qMax(1, 350 * small.width() / doc.size().width()))));
    };
    for (auto *b : {density, lpi, angle})
        QObject::connect(b, &QSpinBox::valueChanged, &dialog, refresh);
    QObject::connect(shape, &QComboBox::currentIndexChanged, &dialog, refresh);
    refresh();
    if (dialog.exec() != QDialog::Accepted)
        return false;
    // A resolução real do projeto não é guardada; 350 dpi é o padrão de manuscrito.
    return addLayer(parent, doc, Manga::tone(doc.size(), spec(doc.size(), 350)),
                    tr("Retícula %1%").arg(density->value()));
}

bool addSpeedLines(QWidget *parent, Document &doc)
{
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("speedLinesDialog"));
    dialog.setWindowTitle(tr("Linhas de movimento"));
    auto *form = new QFormLayout(&dialog);
    auto *preview = previewLabel(form);
    auto *kind = new QComboBox;
    kind->setObjectName(QStringLiteral("speedLinesKind"));
    kind->addItems({tr("Concentração"), tr("Movimento"), tr("Impacto")});
    form->addRow(tr("Tipo"), kind);
    auto *count = spin(form, tr("Quantidade"), "speedLinesCount", 10, 400, 90);
    auto *angle = spin(form, tr("Direção (movimento)"), "speedLinesAngle", 0, 179, 0, QStringLiteral("°"));
    auto *clear = spin(form, tr("Centro livre"), "speedLinesClear", 0, 80, 20, QStringLiteral("%"));
    auto *thick = spin(form, tr("Espessura"), "speedLinesThickness", 10, 400, 100, QStringLiteral("%"));
    auto *cx = spin(form, tr("Centro X"), "speedLinesX", 0, 100, 50, QStringLiteral("%"));
    auto *cy = spin(form, tr("Centro Y"), "speedLinesY", 0, 100, 50, QStringLiteral("%"));
    auto *seed = spin(form, tr("Variação"), "speedLinesSeed", 1, 999, 7);
    okCancel(dialog, form);

    auto spec = [&] {
        Manga::SpeedLines s;
        s.kind = Manga::SpeedLineKind(kind->currentIndex());
        s.count = count->value();
        s.angle = angle->value();
        s.clearRadius = clear->value();
        s.thickness = thick->value();
        s.center = QPointF(cx->value() / 100.0, cy->value() / 100.0);
        s.seed = quint32(seed->value());
        return s;
    };
    auto refresh = [&] {
        const bool motion = kind->currentIndex() == 1;
        angle->setEnabled(motion);
        clear->setEnabled(!motion);
        cx->setEnabled(!motion);
        cy->setEnabled(!motion);
        const QSize small = doc.size().scaled(260, 260, Qt::KeepAspectRatio);
        show(preview, Manga::speedLines(small, spec()));
    };
    for (auto *b : {count, angle, clear, thick, cx, cy, seed})
        QObject::connect(b, &QSpinBox::valueChanged, &dialog, refresh);
    QObject::connect(kind, &QComboBox::currentIndexChanged, &dialog, refresh);
    refresh();
    if (dialog.exec() != QDialog::Accepted)
        return false;
    return addLayer(parent, doc, Manga::speedLines(doc.size(), spec()), tr("Linhas de movimento"));
}

bool dividePanels(QWidget *parent, Document &doc)
{
    const QImage frames = doc.activeLayer().image;
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("divideDialog"));
    dialog.setWindowTitle(tr("Dividir quadro"));
    auto *form = new QFormLayout(&dialog);
    auto *hint = new QLabel(tr("Escolha a camada de quadros e defina o corte."));
    hint->setWordWrap(true);
    form->addRow(hint);
    auto *preview = previewLabel(form);
    auto *angle = spin(form, tr("Ângulo do corte"), "divideAngle", -80, 90, 0, QStringLiteral("°"));
    angle->setToolTip(tr("0° = horizontal, 90° = vertical; valores intermediários cortam na diagonal."));
    auto *x = spin(form, tr("Posição X"), "divideX", 1, 99, 50, QStringLiteral("%"));
    auto *y = spin(form, tr("Posição Y"), "divideY", 1, 99, 50, QStringLiteral("%"));
    // Começa em um ponto que realmente cai dentro de um quadro, o mais perto do centro.
    {
        bool found = false;
        for (int r = 0; r <= 50 && !found; ++r) {
            for (int dy = -r; dy <= r && !found; ++dy) {
                for (int dx = -r; dx <= r && !found; ++dx) {
                    if (qMax(qAbs(dx), qAbs(dy)) != r)
                        continue;
                    const int px = qBound(0, frames.width() * (50 + dx) / 100, frames.width() - 1);
                    const int py = qBound(0, frames.height() * (50 + dy) / 100, frames.height() - 1);
                    if (qAlpha(frames.pixel(px, py)) == 0) {
                        x->setValue(50 + dx);
                        y->setValue(50 + dy);
                        found = true;
                    }
                }
            }
        }
    }
    auto *gutter = spin(form, tr("Espaço entre quadros"), "divideGutter", 2, 400, qMax(4, doc.size().width() / 120));
    auto *border = spin(form, tr("Contorno"), "divideBorder", 0, 100, qMax(2, doc.size().width() / 500));
    auto *only = new QCheckBox(tr("Só o quadro que contém o ponto"));
    only->setObjectName(QStringLiteral("divideOnlyPanel"));
    only->setChecked(true);
    form->addRow(only);
    auto *buttons = okCancel(dialog, form);

    auto spec = [&](qreal scale) {
        Manga::Divide d;
        d.point = QPointF(x->value() / 100.0, y->value() / 100.0);
        d.angle = angle->value();
        d.gutter = qMax(1, qRound(gutter->value() * scale));
        d.border = qRound(border->value() * scale);
        d.onlyPanelAtPoint = only->isChecked();
        return d;
    };
    auto refresh = [&] {
        const QSize small = frames.size().scaled(260, 260, Qt::KeepAspectRatio);
        const qreal scale = qreal(small.width()) / frames.width();
        const QImage reduced = frames.scaled(small, Qt::IgnoreAspectRatio, Qt::FastTransformation);
        QImage shown(small, QImage::Format_ARGB32_Premultiplied);
        shown.fill(QColor(150, 190, 235));
        const QImage result = Manga::dividePanels(reduced, spec(scale));
        QPainter(&shown).drawImage(0, 0, result.isNull() ? reduced : result);
        preview->setPixmap(QPixmap::fromImage(shown));
        buttons->button(QDialogButtonBox::Ok)->setEnabled(!result.isNull());
        hint->setText(result.isNull() ? tr("O corte não atinge nenhum quadro vazio dessa camada.")
                                      : tr("Pronto: o corte será desenhado na camada ativa."));
    };
    for (auto *b : {angle, x, y, gutter, border})
        QObject::connect(b, &QSpinBox::valueChanged, &dialog, refresh);
    QObject::connect(only, &QCheckBox::toggled, &dialog, refresh);
    refresh();
    if (dialog.exec() != QDialog::Accepted)
        return false;
    const QImage result = Manga::dividePanels(frames, spec(1.0));
    if (result.isNull())
        return false;
    doc.replacePixels(doc.activeIndex(), QRect(QPoint(), result.size()), result, tr("Dividir quadro"));
    return true;
}

}
