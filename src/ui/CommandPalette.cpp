#include "ui/CommandPalette.h"

#include <QAction>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QVBoxLayout>

#include <algorithm>

QString CommandPalette::fold(const QString &text)
{
    QString out;
    for (const QChar ch : text.normalized(QString::NormalizationForm_D))
        if (ch.category() != QChar::Mark_NonSpacing)
            out.append(ch.toCaseFolded());
    return out;
}

CommandPalette::CommandPalette(QMenu *root, const QStringList &recent, QWidget *parent)
    : QDialog(parent, Qt::Popup | Qt::FramelessWindowHint), m_recent(recent)
{
    setObjectName(QStringLiteral("commandPalette"));
    setAttribute(Qt::WA_DeleteOnClose);
    setMinimumWidth(560);
    setStyleSheet(QStringLiteral(
        "#commandPalette { background: #2b2d33; border: 1px solid #5f7f9a; border-radius: 12px; }"
        "#commandPaletteList { background: #24262b; border: none; border-radius: 8px; }"
        "#commandPaletteList::item { padding: 6px 8px; border-radius: 6px; }"
        "#commandPaletteList::item:selected { background: #2f5f93; }"
        "#commandPaletteHint { color: #a9adb6; }"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);
    m_search = new QLineEdit;
    m_search->setObjectName(QStringLiteral("commandPaletteSearch"));
    m_search->setPlaceholderText(tr("Buscar comando… (Enter executa, Esc fecha)"));
    m_search->setMinimumHeight(36);
    layout->addWidget(m_search);
    m_list = new QListWidget;
    m_list->setObjectName(QStringLiteral("commandPaletteList"));
    m_list->setMinimumHeight(320);
    m_list->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(m_list, 1);
    auto *hint = new QLabel(tr("Ctrl+K abre esta busca em qualquer momento"));
    hint->setObjectName(QStringLiteral("commandPaletteHint"));
    layout->addWidget(hint);

    if (root)
        collect(root, QString());
    connect(m_search, &QLineEdit::textChanged, this, [this] { refill(); });
    connect(m_list, &QListWidget::itemActivated, this, [this](QListWidgetItem *) {
        run(m_list->currentRow());
    });
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem *) {
        run(m_list->currentRow());
    });
    m_search->installEventFilter(this);
    refill();
    m_search->setFocus();
}

bool CommandPalette::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_search && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Down || key == Qt::Key_Up) {
            const int count = m_list->count();
            if (count > 0) {
                const int next = (m_list->currentRow() + (key == Qt::Key_Down ? 1 : count - 1)) % count;
                m_list->setCurrentRow(next);
            }
            return true;
        }
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            run(m_list->currentRow());
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

int CommandPalette::visibleCount() const
{
    return m_list->count();
}

void CommandPalette::collect(QMenu *menu, const QString &path)
{
    for (QAction *action : menu->actions()) {
        if (action->isSeparator())
            continue;
        QString text = action->text();
        text.remove(QLatin1Char('&'));
        if (QMenu *sub = action->menu()) {
            collect(sub, path.isEmpty() ? text : path + QStringLiteral(" › ") + text);
            continue;
        }
        if (text.isEmpty() || action->property("paletteHidden").toBool())
            continue;
        Entry entry{action, path, QString()};
        entry.key = fold(text + QLatin1Char(' ') + path);
        m_entries.append(entry);
    }
}

void CommandPalette::refill()
{
    m_list->clear();
    const QStringList words = fold(m_search->text()).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    struct Hit { int index; int score; };
    QList<Hit> hits;
    for (int i = 0; i < m_entries.size(); ++i) {
        const Entry &entry = m_entries.at(i);
        QString title = entry.action->text();
        title.remove(QLatin1Char('&'));
        const QString foldedTitle = fold(title);
        bool all = true;
        int score = 0;
        for (const QString &word : words) {
            const int at = entry.key.indexOf(word);
            if (at < 0) {
                all = false;
                break;
            }
            score += foldedTitle.startsWith(word) ? 0 : foldedTitle.contains(word) ? 2 : 6;
        }
        if (!all)
            continue;
        const int recentRank = m_recent.indexOf(title);
        if (words.isEmpty() && recentRank < 0)
            continue; // sem texto: só os recentes
        score += recentRank >= 0 ? -10 + recentRank : 0;
        if (!entry.action->isEnabled())
            score += 50;
        hits.append({i, score});
    }
    if (words.isEmpty() && hits.isEmpty()) {
        auto *item = new QListWidgetItem(tr("Digite para buscar entre todos os comandos dos menus"));
        item->setFlags(Qt::NoItemFlags);
        m_list->addItem(item);
        return;
    }
    std::stable_sort(hits.begin(), hits.end(),
                     [](const Hit &a, const Hit &b) { return a.score < b.score; });
    for (const Hit &hit : hits.mid(0, 60)) {
        const Entry &entry = m_entries.at(hit.index);
        QString title = entry.action->text();
        title.remove(QLatin1Char('&'));
        QString line = title;
        if (!entry.path.isEmpty())
            line += QStringLiteral("    —  ") + entry.path;
        const QString shortcut = entry.action->shortcut().toString(QKeySequence::NativeText);
        if (!shortcut.isEmpty())
            line += QStringLiteral("    [") + shortcut + QLatin1Char(']');
        auto *item = new QListWidgetItem(line, m_list);
        item->setData(Qt::UserRole, hit.index);
        if (!entry.action->isEnabled())
            item->setFlags(Qt::NoItemFlags);
    }
    if (m_list->count() > 0) {
        for (int r = 0; r < m_list->count(); ++r) {
            if (m_list->item(r)->flags() & Qt::ItemIsEnabled) {
                m_list->setCurrentRow(r);
                break;
            }
        }
    } else {
        auto *item = new QListWidgetItem(tr("Nenhum comando encontrado"));
        item->setFlags(Qt::NoItemFlags);
        m_list->addItem(item);
    }
}

void CommandPalette::run(int row)
{
    QListWidgetItem *item = m_list->item(row);
    if (!item || !(item->flags() & Qt::ItemIsEnabled) || !item->data(Qt::UserRole).isValid())
        return;
    QAction *action = m_entries.at(item->data(Qt::UserRole).toInt()).action;
    QString title = action->text();
    title.remove(QLatin1Char('&'));
    m_recent.removeAll(title);
    m_recent.prepend(title);
    while (m_recent.size() > 8)
        m_recent.removeLast();
    emit recentChanged(m_recent);
    hide();
    action->trigger();
    deleteLater();
}
