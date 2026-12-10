#pragma once

#include <QWidget>
#include <QDateTime>
#include <QHash>
#include <QCache>
#include <QFileInfoList>
#include <QStringList>
#include <functional>
#include <vector>

class QListWidget;
class QLineEdit;
class QLabel;
class QToolButton;
class QSlider;
class QStackedWidget;
class QVBoxLayout;
class QHBoxLayout;
class QScrollArea;
class QMediaPlayer;
class QTimer;
class QFileSystemWatcher;
class QDirIterator;
class QEvent;
class QResizeEvent;

class LibraryPanel final : public QWidget {
public:
    explicit LibraryPanel(QWidget* parent=nullptr);
    ~LibraryPanel() override;
    std::function<QString(const QString&)> pickFolderFile;
    std::function<void(const QString&)> insertAudio;
    std::function<void(const QString&)> previewAudio;
    std::function<bool(const QString&)> previewActive;
    std::function<void(const QString&)> playRefrainFor;
    std::function<void(const QString&)> insertRefrainFor;
    std::function<void(const QString&)> editMarkers;
    std::function<void()> insertPause;
    std::function<void(const QString&)> insertHoraCerta;
    std::function<void(const QString&)> configureStreamingSource;
    std::function<void()> stopPreview;
    std::function<void(qint64)> seekPreview;
    std::function<void()> saveRefrain;
    std::function<void()> saveRefrainEnd;
    std::function<void()> configureRefrainDuration;
    std::function<void()> clearRefrain;
    std::function<void()> iconsChanged;

    void openFolder(const QString& absolutePath);
    void showRoot();
    void applyCommandAppearance();
    void refreshRegistrations(bool force=false);
    void insertSelected();
    void setPreviewState(const QString& path,qint64 position,qint64 duration,bool playing);
    void setUserPermissions(bool isAdmin,const QStringList& allowedFolders,bool showPause,bool showClock,bool showRead,bool allowRead,bool showPreview);

protected:
    bool eventFilter(QObject* object,QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    struct Folder { QString id,path,code,category,name; bool present=true; };
    void populateRoot();
    void populateFolder();
    void watchOpenFolder();
    void refreshOpenFolder();
    void applyFolderSnapshot(const QFileInfoList& subfolders,const QFileInfoList& files,bool initial=false);
    QString inheritedIcon(const QString& path) const;
    void refreshVisibleIcons();
    void autoRegisterNewAudio();
    void filterFolderItems(const QString& term);
    void resizeFolderRows();
    void editFolderAppearance();
    std::function<void()> appearancePreview_;
    void queueSearch();
    void searchStep();
    void cancelSearch();
    void queueDurations();
    void durationStep();
    void stopDurationProbe();
    QString durationText(const QString& path) const;
    QString selectedAudioPath() const;
    void showAudioMenu(const QPoint& position,bool searching);

    std::vector<Folder> folders_,clockBanks_;
    QListWidget* searchResults_=nullptr;
    std::vector<QListWidget*> rows_;
    QScrollArea* rootScroll_=nullptr;
    QVBoxLayout* rootLayout_=nullptr;
    QListWidget* fileList_=nullptr;
    QStackedWidget* stack_=nullptr;
    QLineEdit* search_=nullptr;
    QLabel* footer_=nullptr;
    QLabel* previewTitle_=nullptr;
    QLabel* previewTime_=nullptr;
    QSlider* previewSeek_=nullptr;
    QToolButton* durationToggle_=nullptr;
    QScrollArea* commandScroll_=nullptr;
    QHBoxLayout* commandLayout_=nullptr;
    std::vector<QToolButton*> commandTiles_;
    QString previewPath_;
    bool previewPlaying_=false;
    QTimer* registryTimer_=nullptr;
    QFileSystemWatcher* openFolderWatcher_=nullptr;
    QTimer* openFolderDebounce_=nullptr;
    QTimer* openFolderPoll_=nullptr;
    QTimer* openFolderFxDebounce_=nullptr;
    QHash<QString,QString> openFolderChangedAudio_;
    bool openFolderScanRunning_=false;
    quint64 openFolderGeneration_=0;
    QTimer* autoCatalogTimer_=nullptr;
    QHash<QString,QDateTime> autoCatalogFolderModified_;
    quint64 autoCatalogGeneration_=0;
    bool autoCatalogRunning_=false;
    QTimer* searchDebounce_=nullptr;
    QTimer* searchTimer_=nullptr;
    QDirIterator* searchIter_=nullptr;
    QTimer* durationTimeout_=nullptr;
    QTimer* durationDebounce_=nullptr;
    QMediaPlayer* durationProbe_=nullptr;
    QCache<QString,qint64> durationCache_{4096};
    QStringList durationQueue_;
    QString durationCurrent_;
    QString currentFolder_;
    QString currentCategory_;
    QString searchTerm_;
    QDateTime lastRegistryModified_;
    int searchFolderIndex_=0;
    int searchMatches_=0;
    bool lastRegistryExists_=false;
    bool showDurations_=false;
    bool durationRunning_=false;
    bool userSeeking_=false;
    bool isAdmin_=true;
    bool showPause_=true,showClock_=true,showRead_=true,allowRead_=true;
    std::vector<QWidget*> previewControls_;
    QStringList allowedFolderIds_;
};
