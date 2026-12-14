#pragma once

#include <QDialog>

class Document;
class QListWidget;

// Gerenciador de páginas: miniaturas, ordem, novas páginas e exportação.
class PageDialog : public QDialog {
    Q_OBJECT
public:
    PageDialog(Document &doc, QWidget *parent = nullptr);
    void exportPages();

signals:
    void pageChanged(); // a página aberta ou a ordem mudou

private:
    void refresh();
    void report(const QString &error);

    Document &m_doc;
    QListWidget *m_list;
};
