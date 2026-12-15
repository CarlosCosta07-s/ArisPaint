#include "core/Pages.h"

#include "core/Document.h"
#include "core/FileIO.h"

#include <QCoreApplication>

namespace Pages {

namespace {

// Metade do limite do arquivo, para o projeto inteiro continuar abrindo.
constexpr qsizetype MaxStoredBytes = 256 * 1024 * 1024;

bool fail(QString *error, const char *text)
{
    if (error && error->isEmpty())
        *error = QCoreApplication::translate("Pages", text);
    return false;
}

// Abre "pages[index]" no documento, mantendo a marca de "não salvo".
bool open(Document &doc, QVector<QByteArray> pages, int index, bool changed, QString *error)
{
    Document candidate;
    if (!FileIO::loadData(candidate, pages.at(index), error))
        return false;
    const bool dirty = changed || !doc.undoStack()->isClean();
    pages[index].clear();
    candidate.setPages(pages, index);
    doc.adopt(candidate);
    if (dirty)
        doc.undoStack()->resetClean();
    return true;
}

// Lista de páginas com a atual também compactada.
bool stored(const Document &doc, QVector<QByteArray> &pages, QString *error)
{
    pages = doc.pages();
    pages[doc.currentPage()] = FileIO::projectData(doc, false, error);
    if (pages.at(doc.currentPage()).isEmpty())
        return false;
    qsizetype total = 0;
    for (const QByteArray &page : std::as_const(pages))
        total += page.size();
    return total <= MaxStoredBytes || fail(error, "As páginas excedem o limite de memória.");
}

}

bool goTo(Document &doc, int page, QString *error)
{
    if (page < 0 || page >= doc.pageCount())
        return false;
    if (page == doc.currentPage())
        return true;
    QVector<QByteArray> pages;
    return stored(doc, pages, error) && open(doc, pages, page, false, error);
}

bool add(Document &doc, bool duplicate, QString *error)
{
    if (doc.pageCount() >= Max)
        return fail(error, "Limite de páginas atingido.");
    QVector<QByteArray> pages;
    if (!stored(doc, pages, error))
        return false;
    QByteArray page = pages.at(doc.currentPage());
    if (!duplicate) {
        Document blank;
        blank.reset(doc.size(), Qt::white);
        page = FileIO::projectData(blank, false, error);
        if (page.isEmpty())
            return false;
    }
    const int index = doc.currentPage() + 1;
    pages.insert(index, page);
    return open(doc, pages, index, true, error);
}

bool addBlank(Document &doc, const QSize &size, QString *error)
{
    if (doc.pageCount() >= Max)
        return fail(error, "Limite de páginas atingido.");
    QVector<QByteArray> pages;
    if (!stored(doc, pages, error))
        return false;
    Document blank;
    blank.reset(size, Qt::white);
    if (blank.size() != size)
        return fail(error, "O tamanho do manuscrito é grande demais para a memória disponível.");
    const QByteArray page = FileIO::projectData(blank, false, error);
    if (page.isEmpty())
        return false;
    const int index = doc.currentPage() + 1;
    pages.insert(index, page);
    return open(doc, pages, index, true, error);
}

bool remove(Document &doc, QString *error)
{
    if (doc.pageCount() <= 1)
        return false;
    QVector<QByteArray> pages = doc.pages();
    pages.removeAt(doc.currentPage());
    const int index = qMin(doc.currentPage(), int(pages.size()) - 1);
    return open(doc, pages, index, true, error);
}

bool move(Document &doc, int delta)
{
    const int from = doc.currentPage(), to = from + delta;
    if (delta == 0 || to < 0 || to >= doc.pageCount())
        return false;
    QVector<QByteArray> pages = doc.pages();
    pages.move(from, to);
    doc.setPages(pages, to);
    doc.undoStack()->resetClean();
    return true;
}

QImage render(const Document &doc, int page)
{
    if (page < 0 || page >= doc.pageCount())
        return QImage();
    if (page == doc.currentPage())
        return doc.composite();
    Document other;
    return FileIO::loadData(other, doc.pages().at(page)) ? other.composite() : QImage();
}

}
