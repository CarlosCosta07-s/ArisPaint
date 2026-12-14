#include "ui/PageDialog.h"

#include "core/Document.h"
#include "core/Pages.h"

#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

PageDialog::PageDialog(Document &doc, QWidget *parent) : QDialog(parent), m_doc(doc)
{
    setWindowTitle(tr("Páginas"));
    resize(640, 460);
    auto *layout = new QVBoxLayout(this);
    m_list = new QListWidget;
    m_list->setObjectName(QStringLiteral("pageList"));
    m_list->setViewMode(QListView::IconMode);
    m_list->setResizeMode(QListView::Adjust);
    m_list->setMovement(QListView::Static);
    m_list->setIconSize(QSize(120, 160));
    m_list->setSpacing(8);
    layout->addWidget(m_list, 1);
    auto *note = new QLabel(tr("Clique duas vezes para abrir. O desfazer vale só para a página "
                               "aberta e recomeça ao trocar de página."));
    note->setWordWrap(true);
    layout->addWidget(note);

    auto *bar = new QHBoxLayout;
    auto button = [&](const QString &text, const char *name) {
        auto *b = new QPushButton(text);
        b->setObjectName(QLatin1String(name));
        b->setAutoDefault(false);
        bar->addWidget(b);
        return b;
    };
    connect(button(tr("Nova"), "addPageButton"), &QPushButton::clicked, this, [this] {
        QString error;
        Pages::add(m_doc, false, &error);
        report(error);
    });
    connect(button(tr("Duplicar"), "duplicatePageButton"), &QPushButton::clicked, this, [this] {
        QString error;
        Pages::add(m_doc, true, &error);
        report(error);
    });
    connect(button(tr("Excluir"), "removePageButton"), &QPushButton::clicked, this, [this] {
        if (m_doc.pageCount() <= 1
            || QMessageBox::question(this, tr("Excluir página"),
                                     tr("Excluir a página %1? Não é possível desfazer.")
                                         .arg(m_doc.currentPage() + 1))
                != QMessageBox::Yes)
            return;
        QString error;
        Pages::remove(m_doc, &error);
        report(error);
    });
    connect(button(QStringLiteral("←"), "pageLeftButton"), &QPushButton::clicked, this, [this] {
        Pages::move(m_doc, -1);
        report(QString());
    });
    connect(button(QStringLiteral("→"), "pageRightButton"), &QPushButton::clicked, this, [this] {
        Pages::move(m_doc, 1);
        report(QString());
    });
    bar->addStretch();
    connect(button(tr("Exportar todas…"), "exportPagesButton"), &QPushButton::clicked, this,
            &PageDialog::exportPages);
    connect(button(tr("Fechar"), "closePagesButton"), &QPushButton::clicked, this,
            &QDialog::accept);
    layout->addLayout(bar);

    // Um clique abre a página; dois cliques abrem e fecham a janela.
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row < 0 || row == m_doc.currentPage())
            return;
        QString error;
        Pages::goTo(m_doc, row, &error);
        if (!error.isEmpty())
            QMessageBox::warning(this, tr("Páginas"), error);
        emit pageChanged();
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this, &QDialog::accept);
    refresh();
}

void PageDialog::refresh()
{
    const QSignalBlocker block(m_list);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_list->clear();
    for (int i = 0; i < m_doc.pageCount(); ++i) {
        const QImage art = Pages::render(m_doc, i);
        QImage page(art.isNull() ? m_doc.size() : art.size(), QImage::Format_ARGB32_Premultiplied);
        page.fill(Qt::white);
        QPainter(&page).drawImage(0, 0, art);
        const QPixmap thumb = QPixmap::fromImage(
            page.scaled(240, 320, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        QIcon icon(thumb);
        icon.addPixmap(thumb, QIcon::Selected);
        new QListWidgetItem(icon, QString::number(i + 1), m_list);
    }
    m_list->setCurrentRow(m_doc.currentPage());
    QApplication::restoreOverrideCursor();
}

void PageDialog::report(const QString &error)
{
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("Páginas"), error);
    refresh();
    emit pageChanged();
}

void PageDialog::exportPages()
{
    QString path = QFileDialog::getSaveFileName(this, tr("Exportar todas as páginas"), QString(),
                                                tr("PNG (*.png)"));
    if (path.isEmpty())
        return;
    const QFileInfo info(path);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString failed;
    for (int i = 0; i < m_doc.pageCount() && failed.isEmpty(); ++i) {
        const QString name = info.dir().filePath(QStringLiteral("%1_%2.png")
            .arg(info.completeBaseName()).arg(i + 1, 3, 10, QLatin1Char('0')));
        const QImage art = Pages::render(m_doc, i);
        if (art.isNull() || !art.save(name, "PNG"))
            failed = name;
    }
    QApplication::restoreOverrideCursor();
    if (!failed.isEmpty())
        QMessageBox::warning(this, tr("Páginas"), tr("Não foi possível gravar %1.").arg(failed));
}
