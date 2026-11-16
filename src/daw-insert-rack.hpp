#pragma once

#include <QWidget>
#include <QFrame>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QDialog>
#include <QDrag>
#include <QMimeData>
#include <QSlider>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <vector>

#include <obs.h>
#include <obs-frontend-api.h>

class DAWInsertRack;
class DAWInsertSlotWidget;
class DAWPluginPickerPopup;

// ---------------------------------------------------------------------------
// DAWFloatingFXWindow: Modern Popover for Native Audio Filters
// ---------------------------------------------------------------------------
class DAWFloatingFXWindow : public QDialog {
    Q_OBJECT

public:
    explicit DAWFloatingFXWindow(obs_source_t *filterSource, QWidget *parent = nullptr);
    ~DAWFloatingFXWindow() override;

private:
    void buildPropertiesUI();

    obs_source_t *m_filter = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
};

// ---------------------------------------------------------------------------
// DAWFloatingRackDialog: Popover Rack for Compact Dock Channel Strips
// ---------------------------------------------------------------------------
class DAWFloatingRackDialog : public QDialog {
    Q_OBJECT

public:
    explicit DAWFloatingRackDialog(obs_source_t *source, QWidget *parent = nullptr);
    ~DAWFloatingRackDialog() override = default;

signals:
    void rackClosed();

protected:
    void closeEvent(QCloseEvent *event) override;
};

// ---------------------------------------------------------------------------
// DAWInsertSlotWidget: Individual Insert Slot (Empty or Active)
// ---------------------------------------------------------------------------
class DAWInsertSlotWidget : public QFrame {
    Q_OBJECT

public:
    explicit DAWInsertSlotWidget(DAWInsertRack *rack, int slotIndex, QWidget *parent = nullptr);
    ~DAWInsertSlotWidget() override;

    void setFilter(obs_source_t *channelSource, obs_source_t *filterSource);
    void clearSlot();

    int slotIndex() const { return m_slotIndex; }
    obs_source_t *filterSource() const { return m_filterSource; }
    obs_source_t *channelSource() const { return m_channelSource; }

signals:
    void openPickerRequested(int slotIndex, const QPoint &pos);
    void filterOrderChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void onBypassClicked();
    void onOpenGUIClicked();
    void onRemoveClicked();
    void onAddClicked();

private:
    void updateVisualState();
    void connectFilterSignals();
    void disconnectFilterSignals();

    static void onFilterEnabledChanged(void *param, calldata_t *data);

    DAWInsertRack *m_rack = nullptr;
    int m_slotIndex = 0;
    obs_source_t *m_channelSource = nullptr;
    obs_source_t *m_filterSource = nullptr;

    QPushButton *m_btnBypass = nullptr;
    QPushButton *m_btnName = nullptr;
    QPushButton *m_btnRemove = nullptr;
    QPushButton *m_btnAdd = nullptr;

    QPoint m_dragStartPos;
};

// ---------------------------------------------------------------------------
// DAWInsertRack: Vertical Rack of 8 Visible Slots (+ Scroll)
// ---------------------------------------------------------------------------
class DAWInsertRack : public QFrame {
    Q_OBJECT

public:
    explicit DAWInsertRack(QWidget *parent = nullptr);
    ~DAWInsertRack() override;

    void attachSource(obs_source_t *source);
    void detachSource();
    obs_source_t *channelSource() const { return m_channelSource; }

    void refreshRack();

public slots:
    void onFilterInserted(obs_source_t *source, int slotIndex);

private:
    void hookChannelSignals();
    void unhookChannelSignals();

    static void onFilterAdded(void *param, calldata_t *data);
    static void onFilterRemoved(void *param, calldata_t *data);
    static void onFiltersReordered(void *param, calldata_t *data);

    obs_source_t *m_channelSource = nullptr;

    QVBoxLayout *m_slotsLayout = nullptr;
    std::vector<DAWInsertSlotWidget *> m_slotWidgets;

    DAWPluginPickerPopup *m_pickerPopup = nullptr;
};
