#pragma once

#include "timeline.hpp"

#include <QByteArray>
#include <QJsonArray>
#include <QList>
#include <QSet>
#include <QString>

// Repositorio oficial V0.9.5. Nao permite edicao externa direta da geracao
// ativa: o futuro Maker devera salvar uma nova geracao com revisao verificada.
class DailyRepository final {
public:
    enum class Status { Missing, Loaded, Invalid };
    struct State {
        catarina::Timeline timeline;
        QSet<QString> manualBlocks;
        QSet<QString> sealedBlocks;
        catarina::Timeline::SourceBaselines sourceBaselines;
        QByteArray sourceFingerprint;
        bool syncManaged = false;
        QString generation;
    };

    struct CommitTimings { qint64 prepareMs=0,verifyMs=0,writeMs=0; bool unchanged=false; int daysWritten=0,daysReused=0,daysPrepared=0,daysCached=0; };

    static bool commit(const QString& dataDirectory,
                       const catarina::Timeline& timeline,
                       const QSet<QString>& manualBlocks,
                       const QSet<QString>& sealedBlocks,
                       const catarina::Timeline::SourceBaselines& sourceBaselines,
                       bool syncManaged,
                       const QByteArray& sourceFingerprint,
                       const QString& expectedGeneration,
                       QString& committedGeneration,
                       QString& error, int lockTimeoutMs=3000,
                       QJsonArray* serializedBlocks=nullptr,CommitTimings* timings=nullptr,
                       QList<QJsonArray>* serializedDays=nullptr);
    static QJsonArray legacyBlocks(const catarina::Timeline& timeline);
    static Status load(const QString& dataDirectory, State& result, QString& error);
};
