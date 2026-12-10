#pragma once
#include <QWidget>
#include <QJsonObject>
#include <QDate>
#include <QString>
#include <QDateTime>
#include <QVector>
#include <functional>
class QComboBox;
class QGridLayout;
class QLineEdit;
class QLabel;
class QScrollArea;

class TtsShortcuts final:public QWidget {
public:
    struct Entry {
        QString id, code, title, programId, programName;
        bool isHour=false;
        QJsonObject command, program, voice;
    };
    explicit TtsShortcuts(QWidget* parent=nullptr);
    void reload();
    void reloadIfChanged();
    void applyAppearance(){render();}
    const QVector<Entry>& commands()const{return commands_;}
    bool byCode(const QString& code,Entry& result)const;
    bool byId(const QString& id,Entry& result)const;
    QString ttsExe()const;
    QString catalogFile()const;
    std::function<void(const QString& id)> insertCommand;
    std::function<void(const QString& id)> previewCommand;
    std::function<void()> onSettingsChanged;
    void note(const QString& message);
private:
    void render();
    void createShortcut();
    void editShortcut(const QString& id);
    void deleteShortcut(const QString& id);
    bool saveCommand(const QString& id,const QJsonObject& command);

    QLineEdit* catalog_=nullptr;
    QLineEdit* audioFolder_=nullptr;
    QComboBox* program_=nullptr;
    QGridLayout* grid_=nullptr;
    QLabel* status_=nullptr;
    QVector<Entry> commands_;
    QDateTime lastCatalogModified_;
    qint64 lastCatalogSize_=-1;
    QString lastCatalogPath_;
};
