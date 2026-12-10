#pragma once
#include <QTableWidget>
#include <QStringList>
#include <functional>

class QMimeData;
class QDragEnterEvent;
class QDragMoveEvent;
class QDragLeaveEvent;
class QDropEvent;
class QPaintEvent;
class QResizeEvent;
class QTimer;

// A tabela serve de superficie de drag/drop; a Timeline continua sendo a
// unica fonte de verdade. NUNCA executar dropMimeData()/moveRows() do modelo Qt.
class PlaylistTable final : public QTableWidget {
public:
    explicit PlaylistTable(QWidget* parent=nullptr);
    std::function<void(const QString& itemId, int row, bool after)> onMoveItem;
    std::function<void(const QStringList& files, int row, bool after)> onInsertFiles;
    std::function<void(const QString& folder, int row, bool after)> onInsertFolder;
    std::function<void(const QString& command, int row, bool after)> onInsertCommand;
    std::function<void(const QString& id, int row, bool after)> onInsertTts;
    std::function<void()> onViewportModeChanged;
    std::function<void()> onOperatorActivity;
    bool interactionInProgress() const;
    bool seekingOnAir() const{return seekGesture_;}
    std::function<bool(int,const QPoint&)> onSeekGesture;
protected:
    bool eventFilter(QObject* watched,QEvent* event) override;
    void startDrag(Qt::DropActions supportedActions) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
private:
    struct Target { int row=-1; bool after=false; };
    Target targetAt(const QPoint& point) const;
    bool supportedMime(const QMimeData* mime) const;
    void resetIndicator();
    Target indicator_;
    bool blinkOn_=false;
    bool ownDrag_=false;
    bool seekGesture_=false;
    bool incomingDrag_=false;
    QTimer* dragScroll_=nullptr;
};
