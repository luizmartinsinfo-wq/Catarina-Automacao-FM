#pragma once
#include <QObject>
#include <QSet>
#include <QString>
#include <QJsonObject>
#include <functional>
class QProcess;
class TtsWorker final:public QObject{
public:
    explicit TtsWorker(QObject* parent=nullptr):QObject(parent){}
    // worker assíncrono. Em caso de falha, preserva o áudio anterior, mas
    // não declara PRONTO nem autoriza tocar áudio desatualizado.
    bool start(const QString& exe,const QString& jobPath,const QString& occurrenceId,
               std::function<void(bool,QString)> onDone);
    bool running(const QString& occurrenceId)const{return active_.contains(occurrenceId);}
    int runningCount()const{return active_.size();}
private:
    QSet<QString> active_;
};
