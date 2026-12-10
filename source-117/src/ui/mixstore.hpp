#pragma once
#include "mix_policy.hpp"
#include <QHash>
#include <QString>

// Configuracao de mixagem isolada da playlist e do audio no ar.
// No V0.12, apenas preferencias e simulacao; NAO controla QMediaPlayer.
class MixStore {
public:
    struct State {
        catarina::mix::Globals globals;
        QHash<QString,catarina::mix::Profile> overrides; // ID permanente do acervo
    };
    static QString path();
    static bool load(const QString& file,State& out,QString& error);
    static bool save(const QString& file,const State& state,QString& error);
    static catarina::mix::Profile effective(const State& state,const QString& recordId,
                                             catarina::ItemType type);
};
