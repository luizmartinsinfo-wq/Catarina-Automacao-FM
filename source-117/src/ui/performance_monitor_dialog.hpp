#pragma once
#include "performance_monitor.hpp"
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QLabel>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QThread>
#include <QStringList>
#include <optional>

namespace catarina::performance {
inline QString operationName(Operation op){
    switch(op){
    case Operation::Playlist:return "Playlist / atualização visual";
    case Operation::Forecast:return "Previsão de horários";
    case Operation::Save:return "Salvamento GRADE/MAPA";
    case Operation::Sync:return "Sincronização TXT automática";
    case Operation::Tts:return "Verificação de TTS (interface)";
    case Operation::Voices:return "Busca automática de locuções";
    case Operation::Devices:return "Atualização de dispositivos";
    case Operation::Refresh:return "Atualização periódica do estúdio";
    case Operation::Fixed:return "Verificação dos horários FIXOS";
    case Operation::Heartbeat:return "Atraso do temporizador da interface";
    case Operation::ManualEdit:return "Edição manual (tempo total)";
    case Operation::MusicRules:return "Verificação de regras musicais";
    case Operation::NowPlaying:return "Cartoes AGORA/PROXIMO e onda";
    case Operation::MarkerForecast:return "Cache de marcadores";
    case Operation::TxtSnapshot:return "Preparacao do espelho TXT";
    case Operation::BackupSchedule:return "Agendamento do backup";
    default:return "Desconhecido";
    }
}
struct ProcessSample {
    std::optional<double> cpu, ram;
};
class ProcessSampler {
public:
    ProcessSample sample();
private:
    std::optional<std::uint64_t> previous_;
    Clock::time_point lastTime_{};
};
inline QString uptimeText(double seconds){
    const auto s=static_cast<qulonglong>(seconds);
    return QString("%1h %2min %3s").arg(s/3600).arg(s/60%60,2,10,QChar('0')).arg(s%60,2,10,QChar('0'));
}
// Non-modal, read-only. Sampling stops when the window is hidden/closed.
class MonitorDialog final:public QDialog{
public:
    MonitorDialog(QWidget* parent,const Monitor& monitor):QDialog(parent),monitor_(monitor){
        setObjectName("performanceMonitorRev6132");setAttribute(Qt::WA_DeleteOnClose);setWindowTitle("CATARINA FM — Monitor de desempenho");resize(820,590);
        auto* layout=new QVBoxLayout(this);
        auto* heading=new QLabel("MONITOR DE DESEMPENHO • 1.0.17",this);
        heading->setStyleSheet("font-size:19px;font-weight:bold;color:#76d7c6;");layout->addWidget(heading);
        auto* explanation=new QLabel("Medição local, sem alterar a reprodução. Tempos das rotinas incluem chamadas internas; atraso da interface não mede o áudio. CPU é percentual da capacidade lógica total; RAM é o conjunto residente do processo.",this);explanation->setWordWrap(true);layout->addWidget(explanation);
        summary_=new QLabel(this);summary_->setWordWrap(true);summary_->setStyleSheet("font-size:15px;font-weight:bold;padding:10px;background:#203849;border-radius:6px;");layout->addWidget(summary_);
        report_=new QPlainTextEdit(this);report_->setReadOnly(true);report_->setLineWrapMode(QPlainTextEdit::NoWrap);layout->addWidget(report_,1);
        auto* buttons=new QHBoxLayout;auto* copy=new QPushButton("COPIAR DIAGNÓSTICO",this);auto* close=new QPushButton("FECHAR",this);buttons->addWidget(copy);buttons->addStretch();buttons->addWidget(close);layout->addLayout(buttons);
        connect(copy,&QPushButton::clicked,this,[this]{QApplication::clipboard()->setText(QString("CATARINA 1.0.17\n")+summary_->text()+"\n"+report_->toPlainText());});
        connect(close,&QPushButton::clicked,this,&QDialog::close);
        timer_=new QTimer(this);timer_->setInterval(2000);connect(timer_,&QTimer::timeout,this,[this]{if(isVisible())refresh();});timer_->start();refresh();
    }
private:
    void refresh(){
        const auto process=sampler_.sample();
        summary_->setText(QString("CPU: %1    |    RAM: %2    |    Operação: %3")
            .arg(process.cpu?QString::number(*process.cpu,'f',1)+"%":"—")
            .arg(process.ram?QString::number(*process.ram,'f',1)+" MiB":"—").arg(uptimeText(monitor_.uptime())));
        QStringList lines;lines<<"MEDIÇÕES DESDE A ABERTURA DO APLICATIVO (ms)"<<"Lentas = duração/atraso ≥ 250 ms. Não somar rotinas aninhadas."<<"";
        for(std::size_t i=0;i<count;++i){const auto op=static_cast<Operation>(i);const auto& s=monitor_.stats(op);lines<<operationName(op);
            if(!s.samples){lines<<"  Aguardando medição";continue;}
            lines<<QString("  Último: %1   Média: %2   Máx: %3   Amostras: %4   Lentas: %5")
              .arg(s.last,0,'f',2).arg(s.mean,0,'f',2).arg(s.max,0,'f',2).arg(static_cast<qulonglong>(s.samples)).arg(static_cast<qulonglong>(s.slow));}
        lines<<""<<"ÚLTIMOS EVENTOS LENTOS (máximo 32; memória, não arquivo)";
        if(!monitor_.eventCount())lines<<"Nenhum evento lento registrado.";
        for(std::size_t i=0;i<monitor_.eventCount();++i){auto e=monitor_.newest(i);lines<<QString("  +%1 | %2 | %3 ms").arg(uptimeText(e.secondsSinceStart)).arg(operationName(e.op)).arg(e.milliseconds,0,'f',1);}
        const auto text=lines.join('\n');if(report_->toPlainText()!=text){const int scroll=report_->verticalScrollBar()->value();report_->setPlainText(text);report_->verticalScrollBar()->setValue(scroll);}
    }
    const Monitor& monitor_; ProcessSampler sampler_; QLabel* summary_=nullptr; QPlainTextEdit* report_=nullptr; QTimer* timer_=nullptr;
};
}
