#pragma once
#include <QSettings>
#include <QStringList>

// Organizacao visual independente da categoria tecnica (mixagem/Grade/Mapa).
// Nao altera o formato dos cadastros V1/V3 nem os identificadores dos audios.
namespace catarina::librarygroups {
inline QStringList groups(const QSettings& settings) {
    return settings.value("biblioteca/grupos",QStringList{"COMANDOS","GERAL","MÚSICAS","VINHETAS"}).toStringList();
}
inline QString defaultGroup(const QString& category) {
    if(category=="MUSICA")return "MÚSICAS";
    if(category=="VINHETA")return "VINHETAS";
    if(category=="TRILHA"||category=="COMANDO"||category=="LEITURA"||category=="HORA_CERTA")return "COMANDOS";
    return "GERAL";
}
inline QString key(const QString& id){return "biblioteca/pastas/"+id+"/grupo";}
inline QString assigned(const QSettings& settings,const QString& id,const QString& category,const QStringList& order){
    const QString group=settings.value(key(id),defaultGroup(category)).toString();
    return order.contains(group)?group:QString{};
}
inline QString label(const QString& group){return group.isEmpty()?QStringLiteral("SEM GRUPO"):group;}
inline bool validName(const QString& name,const QStringList& existing){
    return !name.isEmpty() && name.size()<=60 && !name.contains('\n') && !name.contains('\r') &&
        name.compare("SEM GRUPO",Qt::CaseInsensitive)!=0 &&
        name.compare("COMANDOS DO SISTEMA",Qt::CaseInsensitive)!=0 &&
        !existing.contains(name,Qt::CaseInsensitive);
}
}
