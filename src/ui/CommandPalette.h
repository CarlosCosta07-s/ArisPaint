#pragma once

#include <QDialog>
#include <QStringList>

class QAction;
class QLineEdit;
class QListWidget;
class QMenu;

// Busca rápida (Ctrl+K) por qualquer comando dos menus, sem acentos e por partes da frase.
class CommandPalette final : public QDialog
{
    Q_OBJECT
public:
    explicit CommandPalette(QMenu *root, const QStringList &recent, QWidget *parent = nullptr);
    QStringList recent() const { return m_recent; }
    // Ações visíveis na lista no momento (para testes).
    int visibleCount() const;

    static QString fold(const QString &text); // minúsculas e sem acentos

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void recentChanged(const QStringList &recent);

private:
    struct Entry {
        QAction *action;
        QString path;
        QString key; // texto dobrado usado na busca
    };
    void collect(QMenu *menu, const QString &path);
    void refill();
    void run(int row);

    QList<Entry> m_entries;
    QStringList m_recent;
    QLineEdit *m_search;
    QListWidget *m_list;
};
