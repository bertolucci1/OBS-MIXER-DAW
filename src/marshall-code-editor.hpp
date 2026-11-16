#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <QDialog>
#include <QMainWindow>
#include <QDockWidget>
#include <QScrollArea>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QComboBox>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QFrame>
#include <QTableWidget>
#include <QSpinBox>
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <vector>

#include <obs-frontend-api.h>
#include "marshall-code-controller.hpp"

// ---------------------------------------------------------------------------
// MarshallGatewayKnob: Authentic circular arc gauge matching Marshall Gateway
// ---------------------------------------------------------------------------
class MarshallGatewayKnob : public QWidget {
    Q_OBJECT

public:
    explicit MarshallGatewayKnob(const QString &title, int minVal = 0, int maxVal = 100,
                                 bool isRed = false, QWidget *parent = nullptr);

    int value() const { return m_value; }
    void setValue(int val);
    void setTitle(const QString &t);
    void setArcColor(const QColor &color);
    void setScaleMax10(bool scale10) { m_scaleMax10 = scale10; update(); }

signals:
    void valueChanged(int val);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    QString m_title;
    int m_value = 50;
    int m_min = 0;
    int m_max = 100;
    int m_defaultVal = 50;
    bool m_scaleMax10 = true;
    QColor m_arcColor;

    QPoint m_lastMousePos;
};

// ---------------------------------------------------------------------------
// MarshallCodeEditor: Complete Marshall Gateway app recreation
// ---------------------------------------------------------------------------
enum class MarshallViewMode {
    Compact = 0,
    Full = 1
};

class MarshallCodeEditor : public QFrame {
    Q_OBJECT

public:
    explicit MarshallCodeEditor(QWidget *parent = nullptr);
    ~MarshallCodeEditor() override;

    static MarshallCodeEditor *instance() { return s_instance; }
    static void openGlobalEditor();

    void setViewMode(MarshallViewMode mode);
    MarshallViewMode viewMode() const { return m_viewMode; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

public slots:
    void onPresetSelected(int index);
    void toggleDockFloating();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private slots:
    void onConnectionChanged(bool connected, const QString &deviceName);
    void onConnectionStatusUpdated(MarshallConnectionState state, const QString &deviceName, const QString &details);
    void onRescanClicked();

    // Preset cycling
    void onPrevPresetClicked();
    void onNextPresetClicked();
    void onStoreOnAmpClicked();

    // Signal chain block toggles & model changes
    void onPreAmpToggled(bool on);
    void onPowerAmpToggled(bool on);
    void onCabToggled(bool on);
    void onPreFxToggled(bool on);
    void onModToggled(bool on);
    void onDelayToggled(bool on);
    void onReverbToggled(bool on);

    void onAmpModelChanged(int index);
    void onPowerAmpModelChanged(int index);
    void onCabModelChanged(int index);
    void onPreFxModelChanged(int index);
    void onModModelChanged(int index);
    void onDelayModelChanged(int index);
    void onReverbModelChanged(int index);

    // Knob handlers
    void onKnobGainChanged(int val);
    void onKnobBassChanged(int val);
    void onKnobMidChanged(int val);
    void onKnobTrebleChanged(int val);
    void onKnobVolChanged(int val);
    void onKnobGateChanged(int val);
    void onKnobPresChanged(int val);
    void onKnobResChanged(int val);

    // FX knob handlers
    void onKnobPreFxP1Changed(int val);
    void onKnobPreFxP2Changed(int val);
    void onKnobPreFxP3Changed(int val);
    void onKnobPreFxP4Changed(int val);

    void onKnobModSpeedChanged(int val);
    void onKnobModDepthChanged(int val);
    void onKnobModToneChanged(int val);
    void onKnobModRegenChanged(int val);

    void onKnobDelayTimeChanged(int val);
    void onKnobDelayFeedbackChanged(int val);
    void onKnobDelayFreqChanged(int val);
    void onKnobDelayLevelChanged(int val);

    void onKnobRevDecayChanged(int val);
    void onKnobRevPreDelayChanged(int val);
    void onKnobRevToneChanged(int val);
    void onKnobRevLevelChanged(int val);

    // Global & Utility controls
    void onMasterVolumeChanged(int val);
    void onTapTempoClicked();
    void onTunerMuteToggled(bool muted);
    void onParameterChanged(const QString &param, int val);

    // Navigation & Views
    void switchView(int viewIndex);

    // Library Browser & Search
    void onSearchFilterChanged(const QString &text);
    void onFactorySlotDoubleClicked(int row, int col);
    void onCommunityPatchDoubleClicked(int row, int col);
    void onSendPatchFromUrlClicked();
    void onSavePatchFromUrlClicked();
    void onSendCasiopeaClicked();

private:
    void initUI();
    void updateUIFromPreset(const MarshallCodePreset &p);
    void updateFxTabStyles();
    void populateFactoryPresetsTable();
    void populateCommunityPatchesTable(const QString &filter = "");

    // Top Header & Connection
    QLabel *m_statusBadge = nullptr;
    QLabel *m_statusDetailsLabel = nullptr;
    QPushButton *m_btnRescan = nullptr;

    // Preset Navigation Bar
    QLabel *m_lblPresetSlot = nullptr;
    QLabel *m_lblPresetName = nullptr;
    QLabel *m_lblPresetSub = nullptr;
    QPushButton *m_btnPrevPreset = nullptr;
    QPushButton *m_btnNextPreset = nullptr;
    QPushButton *m_btnStoreOnAmp = nullptr;

    // Rig Strip (Complete 7-Block Signal Chain matching Marshall Gateway)
    QPushButton *m_btnRigPreFxPower = nullptr;
    QLabel *m_lblRigPreFxModel = nullptr;
    QPushButton *m_btnRigPreAmpPower = nullptr;
    QLabel *m_lblRigPreAmpModel = nullptr;
    QPushButton *m_btnRigModPower = nullptr;
    QLabel *m_lblRigModModel = nullptr;
    QPushButton *m_btnRigDelayPower = nullptr;
    QLabel *m_lblRigDelayModel = nullptr;
    QPushButton *m_btnRigRevPower = nullptr;
    QLabel *m_lblRigRevModel = nullptr;
    QPushButton *m_btnRigPowerAmpPower = nullptr;
    QLabel *m_lblRigPowerAmpModel = nullptr;
    QPushButton *m_btnRigCabPower = nullptr;
    QLabel *m_lblRigCabModel = nullptr;

    // Header master volume & tuner shortcut
    QSlider *m_sliderMasterVol = nullptr;
    QPushButton *m_btnHeaderTuner = nullptr;

    // Stacked Workspace Views
    QStackedWidget *m_viewStack = nullptr;

    // View 0: Pre-Amp & 6 Main Gauges
    QComboBox *m_comboPreAmpModel = nullptr;
    MarshallGatewayKnob *m_knobGate = nullptr;
    MarshallGatewayKnob *m_knobGain = nullptr;
    MarshallGatewayKnob *m_knobVol = nullptr;
    MarshallGatewayKnob *m_knobBass = nullptr;
    MarshallGatewayKnob *m_knobMid = nullptr;
    MarshallGatewayKnob *m_knobTreble = nullptr;
    MarshallGatewayKnob *m_knobPres = nullptr;
    MarshallGatewayKnob *m_knobRes = nullptr;

    // View 1: Pre-FX (Pedals)
    QLabel *m_lblPreFxTitle = nullptr;
    QLabel *m_lblPreFxSub = nullptr;
    QComboBox *m_comboPreFxModel = nullptr;
    QPushButton *m_btnPreFxPower = nullptr;
    MarshallGatewayKnob *m_knobPreFxP1 = nullptr;
    MarshallGatewayKnob *m_knobPreFxP2 = nullptr;
    MarshallGatewayKnob *m_knobPreFxP3 = nullptr;
    MarshallGatewayKnob *m_knobPreFxP4 = nullptr;

    // View 2: Modulation
    QLabel *m_lblModTitle = nullptr;
    QLabel *m_lblModSub = nullptr;
    QComboBox *m_comboModModel = nullptr;
    QPushButton *m_btnModPower = nullptr;
    MarshallGatewayKnob *m_knobModSpeed = nullptr;
    MarshallGatewayKnob *m_knobModDepth = nullptr;
    MarshallGatewayKnob *m_knobModTone = nullptr;
    MarshallGatewayKnob *m_knobModRegen = nullptr;

    // View 3: Delay
    QLabel *m_lblDelayTitle = nullptr;
    QLabel *m_lblDelaySub = nullptr;
    QComboBox *m_comboDelayModel = nullptr;
    QPushButton *m_btnDelayPower = nullptr;
    QPushButton *m_btnTapTempo = nullptr;
    MarshallGatewayKnob *m_knobDelayTime = nullptr;
    MarshallGatewayKnob *m_knobDelayFeedback = nullptr;
    MarshallGatewayKnob *m_knobDelayFreq = nullptr;
    MarshallGatewayKnob *m_knobDelayLevel = nullptr;

    // View 4: Reverb
    QLabel *m_lblRevTitle = nullptr;
    QLabel *m_lblRevSub = nullptr;
    QComboBox *m_comboRevModel = nullptr;
    QPushButton *m_btnRevPower = nullptr;
    MarshallGatewayKnob *m_knobRevDecay = nullptr;
    MarshallGatewayKnob *m_knobRevPreDelay = nullptr;
    MarshallGatewayKnob *m_knobRevTone = nullptr;
    MarshallGatewayKnob *m_knobRevLevel = nullptr;

    // View 5: Preset & Community Library
    QLineEdit *m_searchEdit = nullptr;
    QLabel *m_lblPatchCount = nullptr;
    QStackedWidget *m_libStack = nullptr;
    QTableWidget *m_tableFactory = nullptr;
    QTableWidget *m_tableCommunity = nullptr;
    QLineEdit *m_patchUrlEdit = nullptr;
    QSpinBox *m_saveSlotSpin = nullptr;
    QPushButton *m_btnSendPatch = nullptr;
    QPushButton *m_btnSavePatch = nullptr;
    QPushButton *m_btnCasiopea = nullptr;
    QLabel *m_patchStatusLabel = nullptr;

    // View 6: Guitar Tuner
    QLabel *m_tunerNoteLabel = nullptr;
    QLabel *m_tunerCentsLabel = nullptr;
    QSlider *m_tunerNeedle = nullptr;
    QPushButton *m_btnTunerMute = nullptr;

    // Bottom Navigation Bar
    QPushButton *m_btnTabRig = nullptr;
    QPushButton *m_btnTabPreFx = nullptr;
    QPushButton *m_btnTabMod = nullptr;
    QPushButton *m_btnTabDelay = nullptr;
    QPushButton *m_btnTabReverb = nullptr;
    QPushButton *m_btnTabPresets = nullptr;
    QPushButton *m_btnTabTuner = nullptr;

    // View Switching & Mode Controls
    static MarshallCodeEditor *s_instance;
    MarshallViewMode m_viewMode = MarshallViewMode::Full;
    bool m_dockHooked = false;

    QStackedWidget *m_modeStack = nullptr;

    // Compact Mode Widgets (Bottom Tray Dock Layout)
    QWidget *m_compactWidget = nullptr;
    QLabel *m_compactStatusBadge = nullptr;
    QPushButton *m_compactBtnRescan = nullptr;
    QPushButton *m_compactBtnPrev = nullptr;
    QPushButton *m_compactBtnNext = nullptr;
    QComboBox *m_compactPresetCombo = nullptr;
    QPushButton *m_compactBtnStore = nullptr;
    QPushButton *m_compactBtnTunerMute = nullptr;
    QPushButton *m_compactBtnDockToggle = nullptr;

    MarshallGatewayKnob *m_compactKnobGate = nullptr;
    MarshallGatewayKnob *m_compactKnobGain = nullptr;
    MarshallGatewayKnob *m_compactKnobBass = nullptr;
    MarshallGatewayKnob *m_compactKnobMid = nullptr;
    MarshallGatewayKnob *m_compactKnobTreble = nullptr;
    MarshallGatewayKnob *m_compactKnobVol = nullptr;
    MarshallGatewayKnob *m_compactKnobMaster = nullptr;

    // Full Mode Widgets (Large Studio Window Layout)
    QWidget *m_fullWidget = nullptr;
    QPushButton *m_btnFullDockToggle = nullptr;

    void initViews();
    void initCompactUI();
    void initFullUI();
    void hookDockWidget();
    QDockWidget *findParentDock();
    void onDockFloatingChanged(bool floating);
    void updateDockButtons(bool floating);
    void populateCompactPresetCombo();
};
