#pragma once
#include "program_punctuality.hpp"
#include "punctuality_qt_bridge.hpp"
#include <QWidget>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QComboBox>
#include <QTableWidget>
#include <QCheckBox>
#include <QSpinBox>
#include <functional>

// Painel incorporavel no topo da tela principal (SEM mudar o estado da Playlist)
// Qt Widgets, com tela detalhada clicavel e configuracoes por programa.
class PunctualityPanel final:public QWidget{
public:
    explicit PunctualityPanel(QWidget* parent=nullptr);
    void setDashboard(const catarina::punctuality::Dashboard& dashboard);
    void showDetails(){openDetails();}
    void setCompact(bool compact);
    void setRegisteredPrograms(const std::vector<catarina::punctuality::ProgramSchedule>& programs);
    // Atualizado quando a GRADE muda; necessario apenas para escolher marco.
    void setTimelineMarkers(const catarina::Timeline& timeline);
    std::function<void(int)> onHorizonChange; // UI notifica mainwindow para recalcular
    std::function<void()> onProgramSettingsChange;
private:
    void openDetails();
    void refreshLabels();
    static QString formatTime(std::int64_t unixMs);
    static QString formatDeviation(std::optional<std::int64_t> differenceMs);
    static QString describeStatus(const catarina::punctuality::ProgramRow& row);
    catarina::punctuality::Dashboard dashboard_;
    std::vector<catarina::punctuality::ProgramSchedule> registeredPrograms_;
    struct Marker { QString id,title,localDate;int minute;bool musical;QString filePath; };
    std::vector<Marker> markers_;
    catarina::Timeline::ContentToken markersContent_;
    QPushButton* button_=nullptr;
    QLabel* title_=nullptr;
    QLabel* status_=nullptr;
    QLabel* footnote_=nullptr;
    bool compact_=false;
    QDialog* details_=nullptr;
    QTableWidget* table_=nullptr;
    QComboBox* horizon_=nullptr;
};
