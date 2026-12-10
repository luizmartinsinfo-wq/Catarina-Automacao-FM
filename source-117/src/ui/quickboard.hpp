#pragma once

#include "audio_route_names.hpp"
#include <QAudioDevice>
#include <QColor>
#include <QHash>
#include <QCache>
#include <QString>
#include <QVector>
#include <QWidget>
#include <functional>

class QAudioDecoder;
class QShortcut;
class QAudioOutput;
class QMediaPlayer;
class QTabWidget;
class QComboBox;
class QGridLayout;
class QLabel;
class QTimer;
class QuickCard;
class QuickDropCanvas;

// Botoneira R21Q - independente do motor de audio e da linha do tempo AR.
// Uma aba nao compartilha conteudo, ordem ou quantidade de colunas com as outras.
class QuickBoard final : public QWidget {
public:
    explicit QuickBoard(QWidget* parent=nullptr);
    ~QuickBoard() override;

    std::function<void()> activateGrade;
    std::function<void(const QString&)> previewAudio;
    std::function<bool(const QString&)> previewActive;
    std::function<void(const QString&)> playRefrainFor;
    std::function<void(const QString&)> stopPreviewAudio;
    std::function<void(const QString&)> editMarkers;
    void setChannelState(int channel,const QAudioDevice& device,double volume,bool muted);
    bool routeActive(int route) const;
    void refreshRouteNames();
    void stopAll();
    void applyAppearance();
    void setEditAllowed(bool allowed);

private:
    struct Entry {
        QString path, title, icon="music", action="stop", keySequence;
        QColor color=QColor("#25465e");
        int output=1; // 0 AR, 1 BOTÕES, 2 PRÉ-ESCUTA, 3/4 AUX
        QMediaPlayer* player=nullptr;
        QShortcut* shortcut=nullptr;
        QAudioOutput* audio=nullptr;
        QuickCard* card=nullptr;
        bool endArmed=false;
        int volumePercent=100;
    };
    struct Page {
        QString name;
        int columns=2;
        QVector<Entry*> entries;
        QuickDropCanvas* canvas=nullptr;
        QGridLayout* layout=nullptr;
        QComboBox* columnsBox=nullptr;
        QLabel* emptyHint=nullptr;
    };
    QVector<Page*> pages_;
    QTabWidget* tabs_=nullptr;
    QString routeNames_[catarina::audio_routes::count];
    QAudioDevice devices_[catarina::audio_routes::count];
    double volumes_[catarina::audio_routes::count]={.85,.85,.85,.85,.85};
    bool muted_[catarina::audio_routes::count]={false,false,false,true,true};
    QAudioDecoder* decoder_=nullptr;
    QString decodingPath_;
    QVector<float> decodingPeaks_;
    int waveBufferCounter_=0;
    QStringList waitingWavePaths_;
    // Custos em amostras float: ate 4 MiB de ondas no cache auxiliar.
    QCache<QString,QVector<float>> waveformCache_{1024*1024};
    QHash<QString,int> waveformAttempts_;
    QTimer* animation_=nullptr;
    bool restoring_=false;
    bool editAllowed_=true;
    bool exclusive_=false;
    quint64 dispatchSerial_=0;
    QVector<QComboBox*> playbackModes_;

    void buildPage(int index);
    void restore();
    void savePage(int page);
    void relayout(int page);
    void attachFile(int page,const QString& path,int replace=-1);
    void addFileDialog(int page);
    void editEntry(int page,int index);
    void contextEntry(int page,int index,const QPoint& pos);
    void removeEntry(int page,int index);
    void reorderEntry(int page,int from,int to);
    void play(int page,int index,bool manualClick=true);
    void finish(int page,Entry* entry);
    void stop(int page,int index);
    void updateCard(int page,int index);
    void setRoute(Entry* entry);
    void configureShortcut(int page,Entry* entry);
    QString shortcutProblem(const QString& proposed,int page,const Entry* entry) const;
    void queueWave(const QString& path);
    void startWaveDecode();
    void applyWave(const QString& path);
    bool wavePathInUse(const QString& path) const;
    void releaseUnusedWave(const QString& path);
    void updateAnimationState();
    int indexOf(int page,const Entry* entry) const;
    friend class QuickCard;
};
