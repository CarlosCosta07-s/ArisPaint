#pragma once

#include <QLockFile>
#include <QObject>
#include <QString>
#include <QStringList>
#include <memory>

class Document;

// Mantém uma cópia de recuperação do desenho não salvo. Cada janela tem o seu
// arquivo, protegido por uma trava: um arquivo sem dono vivo é de uma sessão
// que terminou sem fechar direito.
class AutoSave : public QObject {
    Q_OBJECT
public:
    AutoSave(Document *doc, const QString &folder, QObject *parent = nullptr);

    // Grava a cópia se houver alterações novas; não faz nada se o desenho já foi salvo.
    bool saveNow(QString *error = nullptr);
    void remove();
    QString path() const { return m_path; }

    // Cópias abandonadas na pasta, da mais recente para a mais antiga.
    static QStringList orphans(const QString &folder);
    static void discard(const QString &path);

private:
    Document *m_doc;
    QString m_path;
    std::unique_ptr<QLockFile> m_lock;
    bool m_lockAcquired = false;
    bool m_changed = true;
};
