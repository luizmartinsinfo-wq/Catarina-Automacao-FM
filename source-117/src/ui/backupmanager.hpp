#pragma once
#include <QString>
#include <QStringList>

// O BACKUP R21Z18 protege exclusivamente DADOS. Nenhum audio e copiado.
// Os mesmos metodos atendem a UI, o agendamento e o assistente externo.
namespace CatarinaBackup {
struct Result { bool ok=false; QString directory; QString error; int copied=0; };
struct RestoreTargets {
    QString operational;
    QString catalog;
    QString grade;
    QString mapa;
    QString rds;
};
struct Check {
    bool ok=false;
    QString error;
    int files=0;
    QStringList originalRoots;
};
Result create(const QString& destinationRoot,const QString& appData,
              const QString& localData,const QString& gradeFolder,
              const QString& mapaFolder,const QString& rdsFolder,bool automatic=false);
Check verify(const QString& backupDirectory);
// Somente assistente EXTERNO, app fechado. Verifica SHA-256 antes de alterar
// arquivos, produz copia de seguranca dos destinos e desfaz se uma escrita falhar.
Result restore(const QString& backupDirectory,const RestoreTargets& destinations);
// Retencao somente das copias produzidas pelo Catarina que passaram na verificacao.
int pruneVerified(const QString& destinationRoot,int keep);
}
