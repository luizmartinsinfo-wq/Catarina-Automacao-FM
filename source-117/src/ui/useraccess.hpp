#pragma once
#include <QString>
#include <QStringList>
#include <QList>
#include <QPair>
class QWidget;

namespace CatarinaUsers {
struct Account {
    QString name, salt, hash;
    bool admin=false;
    bool canOperate=true;
    bool canStop=false;
    bool canPreview=true;
    bool canButtons=true;
    bool canRead=true;
    bool canTts=false; // Producao manual; nao altera execucao automatica.
    QStringList hiddenModules;
    QStringList allowedFolders;
};
bool initialLogin(QWidget* parent=nullptr);
// Called only after a valid one-use handoff from the already running motor.
QString restartOperatorProof(const QString& grant);
bool resumeOperator(const QString& name,const QString& grant,const QString& proof);
bool switchLogin(QWidget* parent=nullptr);
bool isAdmin();
Account current();
QString name();
bool mayOperate();
bool mayStop();
bool mayPreview();
bool mayButtons();
bool mayRead();
bool mayTts();
bool moduleVisible(const QString& key);
QStringList foldersAllowed();
void manage(QWidget* parent,const QList<QPair<QString,QString>>& registeredFolders);
QString storedAccountsPath();
}
