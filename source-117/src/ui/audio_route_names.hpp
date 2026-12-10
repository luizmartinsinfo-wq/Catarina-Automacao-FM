#pragma once
#include <QSettings>
#include <QString>

namespace catarina::audio_routes {
inline constexpr int count=5;
inline constexpr int firstAux=3;
inline QString defaultName(int route){
    switch(route){
        case 0:return QStringLiteral("AR");
        case 1:return QStringLiteral("BOTÕES");
        case 2:return QStringLiteral("PRÉ-ESCUTA");
        case 3:return QStringLiteral("SAÍDA 4");
        case 4:return QStringLiteral("SAÍDA 5");
        default:return QStringLiteral("SAÍDA");
    }
}
inline QString key(int route,const QString& field){
    return QStringLiteral("audio/rotas/%1/%2").arg(route).arg(field);
}
inline QString name(int route){
    const auto value=QSettings().value(key(route,"nome"),defaultName(route)).toString().trimmed();
    return value.isEmpty()?defaultName(route):value;
}
}
