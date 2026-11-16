#include "daw-main-workspace.hpp"
#include "daw-channel-strip.hpp"
#include "daw-compact-strip.hpp"
#include "daw-meter-widget.hpp"
#include "marshall-code-editor.hpp"
#include "daw-fader-math.hpp"
#include "daw-template-manager.hpp"

#include <QApplication>
#include <QScreen>
#include <QDockWidget>
#include <QMainWindow>
#include <QScrollBar>
#include <QPainter>
#include <QAction>
#include <QMenu>
#include <QMessageBox>
#include <QInputDialog>
#include <QFileDialog>
#include <QStatusBar>
#include <cmath>
#include <algorithm>
#include <set>

DAWMainWorkspace::DAWMainWorkspace(QWidget *parent)
    : QFrame(parent)
{
    setObjectName("DAWMainWorkspace");
    setProperty("theme", "dark_studio");
    setAttribute(Qt::WA_StyledBackground, true);
    setFocusPolicy(Qt::StrongFocus);

    // Load custom stylesheet (checks resource with and without prefix, and local fallback)
    QFile qssFile(":/theme/daw-theme.qss");
    if (!qssFile.open(QIODevice::ReadOnly)) {
        qssFile.setFileName(":/daw-theme.qss");
        if (!qssFile.open(QIODevice::ReadOnly)) {
            qssFile.setFileName("src/daw-theme.qss");
            (void)qssFile.open(QIODevice::ReadOnly);
        }
    }
    if (qssFile.isOpen()) {
        setStyleSheet(QString::fromUtf8(qssFile.readAll()));
        qssFile.close();
    }

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    initViews();
    rootLayout->addWidget(m_viewStack);

    // Initial Audio & Device Population
    refreshAudioSources();
    populateMonitoringDevices();
    hookFrontendEvents();

    // UI Refresh Timer for live levels, timecode and stats (60 Hz / 16ms)
    m_uiTimer = new QTimer(this);
    connect(m_uiTimer, &QTimer::timeout, this, &DAWMainWorkspace::updateTransportUI);
    connect(m_uiTimer, &QTimer::timeout, this, &DAWMainWorkspace::updateSystemStats);
    m_uiTimer->start(100);

    // High resolution timecode timer (30 Hz)
    m_timecodeTimer = new QTimer(this);
    connect(m_timecodeTimer, &QTimer::timeout, this, &DAWMainWorkspace::updateTimecode);
    m_timecodeTimer->start(33);

    // Initial check for display mode
    QTimer::singleShot(150, this, [this]() {
        hookDockWidget();
        QDockWidget *dock = findParentDock();
        if (dock && dock->isFloating()) {
            setDisplayMode(DAWDisplayMode::Full);
        } else {
            setDisplayMode(height() < 320 ? DAWDisplayMode::Compact : DAWDisplayMode::Full);
        }
    });

    // Ensure the DAW console is prominently visible and tabbed with mixer
    QTimer::singleShot(350, this, &DAWMainWorkspace::ensureVisibleInMainWindow);
    QTimer::singleShot(1200, this, &DAWMainWorkspace::ensureVisibleInMainWindow);
}

DAWMainWorkspace::~DAWMainWorkspace()
{
    unhookFrontendEvents();
    unhookMasterAudio();
}

void DAWMainWorkspace::initViews()
{
    m_viewStack = new QStackedWidget(this);
    m_viewStack->setObjectName("DAWViewStack");

    initCompactView();
    initFullView();

    m_viewStack->addWidget(m_compactViewWidget); // Page 0: Compact (< 320px)
    m_viewStack->addWidget(m_fullViewWidget);    // Page 1: Full (>= 320px)

    m_viewStack->setCurrentIndex(0);
    m_displayMode = DAWDisplayMode::Compact;
}

// ---------------------------------------------------------------------------
// Page 0: Compact View (Bottom Tray Dock Layout, ~160-220px)
// ---------------------------------------------------------------------------
void DAWMainWorkspace::initCompactView()
{
    m_compactViewWidget = new QWidget(this);
    m_compactViewWidget->setObjectName("DAWCompactView");
    auto *layout = new QVBoxLayout(m_compactViewWidget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // 1. Compact Top Bar
    m_compactTopBar = new QFrame(m_compactViewWidget);
    m_compactTopBar->setObjectName("DAWCompactTopBar");
    m_compactTopBar->setFixedHeight(30);
    m_compactTopBar->setStyleSheet("background-color: #16191E; border-bottom: 1px solid #232832;");

    auto *topLayout = new QHBoxLayout(m_compactTopBar);
    topLayout->setContentsMargins(6, 2, 6, 2);
    topLayout->setSpacing(6);

    m_compactBrandLabel = new QLabel("🎛️ DAW LIVE", m_compactTopBar);
    m_compactBrandLabel->setStyleSheet("font-size: 11px; font-weight: 800; color: #00D4FF; letter-spacing: 1px;");
    topLayout->addWidget(m_compactBrandLabel);

    m_compactTimecodeLabel = new QLabel("00:00:00", m_compactTopBar);
    m_compactTimecodeLabel->setStyleSheet("background-color: #0B0D0F; color: #00E676; border: 1px solid #1E232B; border-radius: 3px; font-family: monospace; font-size: 11px; font-weight: bold; padding: 2px 6px;");
    topLayout->addWidget(m_compactTimecodeLabel);

    // CODE 50 Button
    m_compactBtnMarshallCode = new QPushButton("🎸 CODE 50", m_compactTopBar);
    m_compactBtnMarshallCode->setCursor(Qt::PointingHandCursor);
    m_compactBtnMarshallCode->setStyleSheet("background-color: #2D2214; color: #FACC15; border: 1px solid #CA8A04; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 2px 8px;");
    m_compactBtnMarshallCode->setToolTip("Open Marshall CODE 50 Live Rig & Gateway");
    connect(m_compactBtnMarshallCode, &QPushButton::clicked, this, &DAWMainWorkspace::onMarshallCodeEditorClicked);
    topLayout->addWidget(m_compactBtnMarshallCode);

    // Monitoring Device Selector
    auto *monBox = new QHBoxLayout();
    monBox->setSpacing(3);
    auto *lblMon = new QLabel("🎧", m_compactTopBar);
    lblMon->setStyleSheet("color: #00D4FF; font-size: 10px; font-weight: bold;");
    m_compactDeviceSelector = new QComboBox(m_compactTopBar);
    m_compactDeviceSelector->setMaximumWidth(130);
    m_compactDeviceSelector->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_compactDeviceSelector->setMinimumContentsLength(6);
    m_compactDeviceSelector->setToolTip("Active Audio Monitoring Output");
    m_compactDeviceSelector->setStyleSheet("background-color: #0B0D0F; color: #00D4FF; border: 1px solid #1E232B; border-radius: 2px; font-size: 9px; padding: 1px 4px;");
    connect(m_compactDeviceSelector, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &DAWMainWorkspace::onMonitoringDeviceChanged);
    monBox->addWidget(lblMon);
    monBox->addWidget(m_compactDeviceSelector);
    topLayout->addLayout(monBox);

    // Solo Reset Button
    m_compactBtnSoloReset = new QPushButton("✕ SOLO", m_compactTopBar);
    m_compactBtnSoloReset->setCursor(Qt::PointingHandCursor);
    m_compactBtnSoloReset->setEnabled(false);
    m_compactBtnSoloReset->setStyleSheet("background-color: #1E222A; color: #475569; border: 1px solid #333946; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 2px 8px;");
    m_compactBtnSoloReset->setToolTip("Clear all active channel solos");
    connect(m_compactBtnSoloReset, &QPushButton::clicked, this, &DAWMainWorkspace::resetAllSolos);
    topLayout->addWidget(m_compactBtnSoloReset);

    // Add Input Button
    m_compactBtnAddInput = new QPushButton("➕ Entrada", m_compactTopBar);
    m_compactBtnAddInput->setCursor(Qt::PointingHandCursor);
    m_compactBtnAddInput->setStyleSheet("background-color: #064E3B; color: #34D399; border: 1px solid #059669; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 2px 7px;");
    m_compactBtnAddInput->setToolTip("Agregar nueva entrada de audio a la consola");
    connect(m_compactBtnAddInput, &QPushButton::clicked, this, &DAWMainWorkspace::onAddInputClicked);
    topLayout->addWidget(m_compactBtnAddInput);

    // Templates Menu Button
    m_compactBtnTemplates = new QPushButton("📋 Plantillas ▾", m_compactTopBar);
    m_compactBtnTemplates->setCursor(Qt::PointingHandCursor);
    m_compactBtnTemplates->setStyleSheet("background-color: #1E293B; color: #38BDF8; border: 1px solid #0284C7; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 2px 7px;");
    m_compactBtnTemplates->setToolTip("Presets y Plantillas para MIDAS MR18 & DAW");
    connect(m_compactBtnTemplates, &QPushButton::clicked, this, &DAWMainWorkspace::onTemplatesMenuClicked);
    topLayout->addWidget(m_compactBtnTemplates);

    // Delete Selected Channels Button
    m_compactBtnDeleteSelected = new QPushButton("✕ Eliminar (0)", m_compactTopBar);
    m_compactBtnDeleteSelected->setObjectName("DAWCompactBtnDeleteSelected");
    m_compactBtnDeleteSelected->setCursor(Qt::PointingHandCursor);
    m_compactBtnDeleteSelected->setEnabled(false);
    m_compactBtnDeleteSelected->setStyleSheet("background-color: #1A1D24; color: #475569; border: 1px solid #252A32; font-size: 9px; border-radius: 2px; padding: 2px 6px;");
    m_compactBtnDeleteSelected->setToolTip("Eliminar canales seleccionados (Supr / Delete)");
    connect(m_compactBtnDeleteSelected, &QPushButton::clicked, this, &DAWMainWorkspace::deleteSelectedChannels);
    topLayout->addWidget(m_compactBtnDeleteSelected);

    topLayout->addStretch(1);

    // Dock Expand Button
    m_compactBtnDockToggle = new QPushButton("⛶ Expandir a Ventana Completa", m_compactTopBar);
    m_compactBtnDockToggle->setCursor(Qt::PointingHandCursor);
    m_compactBtnDockToggle->setStyleSheet("background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0284C7, stop:1 #0369A1); color: #FFFFFF; border: 1px solid #38BDF8; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 3px 10px;");
    m_compactBtnDockToggle->setToolTip("Undock and expand to full Studio DAW Console");
    connect(m_compactBtnDockToggle, &QPushButton::clicked, this, &DAWMainWorkspace::toggleDockFloating);
    topLayout->addWidget(m_compactBtnDockToggle);

    layout->addWidget(m_compactTopBar);

    // 2. Compact Mixer Area (Horizontal Strips + Compact Master Bus)
    m_compactMixerArea = new QFrame(m_compactViewWidget);
    m_compactMixerArea->setObjectName("DAWCompactMixerArea");
    auto *mixerLayout = new QHBoxLayout(m_compactMixerArea);
    mixerLayout->setContentsMargins(2, 2, 2, 2);
    mixerLayout->setSpacing(4);

    m_compactScrollArea = new QScrollArea(m_compactMixerArea);
    m_compactScrollArea->setObjectName("DAWCompactScrollArea");
    m_compactScrollArea->setWidgetResizable(true);
    m_compactScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_compactScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_compactScrollArea->setStyleSheet("background-color: #121417; border: none;");

    m_compactStripsContainer = new QWidget(m_compactScrollArea);
    m_compactStripsContainer->setObjectName("DAWCompactStripsContainer");
    m_compactStripsLayout = new QVBoxLayout(m_compactStripsContainer);
    m_compactStripsLayout->setContentsMargins(2, 2, 2, 2);
    m_compactStripsLayout->setSpacing(2);
    m_compactStripsLayout->setAlignment(Qt::AlignTop);

    m_compactScrollArea->setWidget(m_compactStripsContainer);
    m_compactStripsContainer->installEventFilter(this);
    if (m_compactScrollArea->viewport()) {
        m_compactScrollArea->viewport()->installEventFilter(this);
    }
    mixerLayout->addWidget(m_compactScrollArea, 1);

    // Compact Master Bus Frame pinned to the right
    m_compactMasterFrame = new QFrame(m_compactMixerArea);
    m_compactMasterFrame->setObjectName("DAWCompactMaster");
    m_compactMasterFrame->setFixedWidth(136);
    m_compactMasterFrame->setStyleSheet("background-color: #16191E; border: 1px solid #232832; border-radius: 4px; padding: 2px;");

    auto *masterLayout = new QVBoxLayout(m_compactMasterFrame);
    masterLayout->setContentsMargins(4, 4, 4, 4);
    masterLayout->setSpacing(3);

    auto *lblMasterTitle = new QLabel("MASTER BUS", m_compactMasterFrame);
    lblMasterTitle->setStyleSheet("color: #00D4FF; font-weight: 800; font-size: 10px;");
    lblMasterTitle->setAlignment(Qt::AlignCenter);
    masterLayout->addWidget(lblMasterTitle);

    m_compactMasterSlider = new QSlider(Qt::Horizontal, m_compactMasterFrame);
    m_compactMasterSlider->setRange(0, 1000);
    m_compactMasterSlider->setValue(750);
    m_compactMasterSlider->setStyleSheet(
        "QSlider::groove:horizontal { height: 4px; background: #0E1013; border: 1px solid #252A32; border-radius: 2px; }"
        "QSlider::sub-page:horizontal { background: #00D4FF; border-radius: 2px; }"
        "QSlider::handle:horizontal { background: #E2E8F0; border: 1px solid #FFFFFF; width: 10px; margin: -5px 0; border-radius: 2px; }"
    );
    connect(m_compactMasterSlider, &QSlider::valueChanged, this, &DAWMainWorkspace::onMasterSliderChanged);
    m_compactMasterSlider->installEventFilter(this);
    m_compactMasterSlider->setToolTip("Master Volume (Double-click: 0 dB)");
    masterLayout->addWidget(m_compactMasterSlider);

    m_compactMasterMeter = new DAWMeterWidget(m_compactMasterFrame);
    m_compactMasterMeter->setOrientation(Qt::Horizontal);
    m_compactMasterMeter->setStereo(true);
    m_compactMasterMeter->setFixedHeight(14);
    masterLayout->addWidget(m_compactMasterMeter);

    auto *masterBottomRow = new QHBoxLayout();
    masterBottomRow->setSpacing(4);

    m_compactMasterDb = new QLabel("0.0 dB", m_compactMasterFrame);
    m_compactMasterDb->setStyleSheet("color: #94A3B8; font-family: monospace; font-size: 9px;");
    masterBottomRow->addWidget(m_compactMasterDb, 1);

    m_compactMasterMute = new QPushButton("MUTE", m_compactMasterFrame);
    m_compactMasterMute->setCursor(Qt::PointingHandCursor);
    m_compactMasterMute->setStyleSheet("background-color: #1E222A; color: #94A3B8; border: 1px solid #333946; font-size: 8px; font-weight: bold; border-radius: 2px; padding: 2px 4px;");
    connect(m_compactMasterMute, &QPushButton::clicked, this, &DAWMainWorkspace::onMasterMuteClicked);
    masterBottomRow->addWidget(m_compactMasterMute);

    masterLayout->addLayout(masterBottomRow);
    masterLayout->addStretch(1);

    mixerLayout->addWidget(m_compactMasterFrame, 0);

    layout->addWidget(m_compactMixerArea, 1);
}

// ---------------------------------------------------------------------------
// Page 1: Full View (Studio DAW Console, >= 320px)
// ---------------------------------------------------------------------------
void DAWMainWorkspace::initFullView()
{
    m_fullViewWidget = new QWidget(this);
    m_fullViewWidget->setObjectName("DAWFullView");
    auto *layout = new QVBoxLayout(m_fullViewWidget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // 1. Full Transport Bar
    m_transportBar = new QFrame(m_fullViewWidget);
    m_transportBar->setObjectName("DAWTransportBar");

    auto *barLayout = new QHBoxLayout(m_transportBar);
    barLayout->setContentsMargins(6, 3, 6, 3);
    barLayout->setSpacing(6);

    auto *brandLabel = new QLabel("🎛️ DAW LIVE", m_transportBar);
    brandLabel->setObjectName("DAWBrandLabel");
    brandLabel->setToolTip("Universal Studio DAW Console (Midas MR18 / CODE 50 / Universal ASIO)");
    barLayout->addWidget(brandLabel);

    m_timecodeLabel = new QLabel("00:00:00", m_transportBar);
    m_timecodeLabel->setObjectName("DAWTimecodeDisplay");
    m_timecodeLabel->setToolTip("Live Session / Recording Timecode");
    barLayout->addWidget(m_timecodeLabel);

    // Primary Broadcast & Transport Buttons
    m_btnRecord = new QPushButton("● REC", m_transportBar);
    m_btnRecord->setObjectName("DAWBtnRecord");
    m_btnRecord->setCursor(Qt::PointingHandCursor);
    m_btnRecord->setToolTip("Start/Stop Recording Audio & Video");
    barLayout->addWidget(m_btnRecord);
    connect(m_btnRecord, &QPushButton::clicked, this, &DAWMainWorkspace::onRecordClicked);

    m_btnStream = new QPushButton("📡 LIVE", m_transportBar);
    m_btnStream->setObjectName("DAWBtnStream");
    m_btnStream->setCursor(Qt::PointingHandCursor);
    m_btnStream->setToolTip("Start/Stop Live Broadcast");
    barLayout->addWidget(m_btnStream);
    connect(m_btnStream, &QPushButton::clicked, this, &DAWMainWorkspace::onStreamClicked);

    m_btnVirtualCam = new QPushButton("🎥 CAM", m_transportBar);
    m_btnVirtualCam->setObjectName("DAWBtnTool");
    m_btnVirtualCam->setCursor(Qt::PointingHandCursor);
    m_btnVirtualCam->setToolTip("Toggle Virtual Camera");
    barLayout->addWidget(m_btnVirtualCam);
    connect(m_btnVirtualCam, &QPushButton::clicked, this, &DAWMainWorkspace::onVirtualCamClicked);

    m_btnReplayBuffer = new QPushButton("⏪ BUF", m_transportBar);
    m_btnReplayBuffer->setObjectName("DAWBtnTool");
    m_btnReplayBuffer->setCursor(Qt::PointingHandCursor);
    m_btnReplayBuffer->setToolTip("Toggle Instant Replay Buffer");
    barLayout->addWidget(m_btnReplayBuffer);
    connect(m_btnReplayBuffer, &QPushButton::clicked, this, &DAWMainWorkspace::onReplayBufferClicked);

    m_btnMarshallCode = new QPushButton("🎸 CODE 50", m_transportBar);
    m_btnMarshallCode->setStyleSheet("background-color: #2D2214; color: #FACC15; border: 1px solid #CA8A04; border-radius: 4px; font-weight: bold; font-size: 9px; padding: 4px 6px;");
    m_btnMarshallCode->setCursor(Qt::PointingHandCursor);
    m_btnMarshallCode->setToolTip("Open Marshall CODE 50 Live Preset Editor & Gateway");
    barLayout->addWidget(m_btnMarshallCode);
    connect(m_btnMarshallCode, &QPushButton::clicked, this, &DAWMainWorkspace::onMarshallCodeEditorClicked);

    // Monitoring Device Selector
    auto *monLayout = new QVBoxLayout();
    monLayout->setSpacing(0);
    auto *monTitle = new QLabel("🎧 MONITOR", m_transportBar);
    monTitle->setStyleSheet("color: #00D4FF; font-size: 8px; font-weight: bold;");
    m_deviceSelector = new QComboBox(m_transportBar);
    m_deviceSelector->setObjectName("DAWDeviceSelector");
    m_deviceSelector->setMaximumWidth(150);
    m_deviceSelector->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_deviceSelector->setMinimumContentsLength(8);
    m_deviceSelector->setToolTip("Switch active audio monitoring output");
    monLayout->addWidget(monTitle);
    monLayout->addWidget(m_deviceSelector);
    barLayout->addLayout(monLayout);
    connect(m_deviceSelector, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &DAWMainWorkspace::onMonitoringDeviceChanged);

    // Add Input Button
    m_btnAddInput = new QPushButton("➕ Entrada", m_transportBar);
    m_btnAddInput->setCursor(Qt::PointingHandCursor);
    m_btnAddInput->setStyleSheet("background-color: #064E3B; color: #34D399; border: 1px solid #059669; border-radius: 4px; font-weight: bold; font-size: 10px; padding: 4px 8px;");
    m_btnAddInput->setToolTip("Agregar nueva entrada de audio a la consola");
    connect(m_btnAddInput, &QPushButton::clicked, this, &DAWMainWorkspace::onAddInputClicked);
    barLayout->addWidget(m_btnAddInput);

    // Templates Menu Button
    m_btnTemplates = new QPushButton("📋 Plantillas MIDAS ▾", m_transportBar);
    m_btnTemplates->setCursor(Qt::PointingHandCursor);
    m_btnTemplates->setStyleSheet("background-color: #1E293B; color: #38BDF8; border: 1px solid #0284C7; border-radius: 4px; font-weight: bold; font-size: 10px; padding: 4px 8px;");
    m_btnTemplates->setToolTip("Presets y Plantillas para MIDAS MR18 & DAW");
    connect(m_btnTemplates, &QPushButton::clicked, this, &DAWMainWorkspace::onTemplatesMenuClicked);
    barLayout->addWidget(m_btnTemplates);

    // Delete Selected Channels Button
    m_btnDeleteSelected = new QPushButton("✕ Eliminar (0)", m_transportBar);
    m_btnDeleteSelected->setObjectName("DAWBtnDeleteSelected");
    m_btnDeleteSelected->setCursor(Qt::PointingHandCursor);
    m_btnDeleteSelected->setEnabled(false);
    m_btnDeleteSelected->setStyleSheet("background-color: #1A1D24; color: #475569; border: 1px solid #252A32; font-size: 10px; border-radius: 4px; padding: 4px 8px;");
    m_btnDeleteSelected->setToolTip("Eliminar canales seleccionados (Supr / Delete)");
    connect(m_btnDeleteSelected, &QPushButton::clicked, this, &DAWMainWorkspace::deleteSelectedChannels);
    barLayout->addWidget(m_btnDeleteSelected);

    barLayout->addStretch(1);

    // System Stats
    auto *statsLayout = new QVBoxLayout();
    statsLayout->setSpacing(0);
    m_cpuLabel = new QLabel("CPU: 0%", m_transportBar);
    m_cpuLabel->setStyleSheet("color: #94A3B8; font-family: monospace; font-size: 8px;");
    m_fpsLabel = new QLabel("60 FPS", m_transportBar);
    m_fpsLabel->setStyleSheet("color: #38BDF8; font-family: monospace; font-size: 8px; font-weight: bold;");
    statsLayout->addWidget(m_cpuLabel);
    statsLayout->addWidget(m_fpsLabel);
    barLayout->addLayout(statsLayout);

    // Layout Switcher Buttons (F9, F10, F11)
    auto *modeLayout = new QHBoxLayout();
    modeLayout->setSpacing(2);

    m_btnModeHybrid = new QToolButton(m_transportBar);
    m_btnModeHybrid->setObjectName("DAWViewModeBtn");
    m_btnModeHybrid->setText("50/50");
    m_btnModeHybrid->setCheckable(true);
    m_btnModeHybrid->setToolTip("Hybrid Mode: 50% Video Preview, 50% DAW Mixer (F9)");
    modeLayout->addWidget(m_btnModeHybrid);
    connect(m_btnModeHybrid, &QToolButton::clicked, this, &DAWMainWorkspace::onLayoutBtnToggled);

    m_btnModeFullDAW = new QToolButton(m_transportBar);
    m_btnModeFullDAW->setObjectName("DAWViewModeBtn");
    m_btnModeFullDAW->setText("DAW MAX");
    m_btnModeFullDAW->setCheckable(true);
    m_btnModeFullDAW->setChecked(true);
    m_btnModeFullDAW->setToolTip("Full Studio Console Mode: 90% Mixer Area (F10)");
    modeLayout->addWidget(m_btnModeFullDAW);
    connect(m_btnModeFullDAW, &QToolButton::clicked, this, &DAWMainWorkspace::onLayoutBtnToggled);

    m_btnModeClassic = new QToolButton(m_transportBar);
    m_btnModeClassic->setObjectName("DAWViewModeBtn");
    m_btnModeClassic->setText("CLASSIC");
    m_btnModeClassic->setCheckable(true);
    m_btnModeClassic->setToolTip("Classic OBS Dock Mode (F11)");
    modeLayout->addWidget(m_btnModeClassic);
    connect(m_btnModeClassic, &QToolButton::clicked, this, &DAWMainWorkspace::onLayoutBtnToggled);

    barLayout->addLayout(modeLayout);

    // Full Dock Undock / Float button
    m_btnFullDockToggle = new QPushButton("⛶", m_transportBar);
    m_btnFullDockToggle->setFixedSize(24, 24);
    m_btnFullDockToggle->setCursor(Qt::PointingHandCursor);
    m_btnFullDockToggle->setToolTip("Toggle Floating Window / Docked");
    m_btnFullDockToggle->setStyleSheet("background-color: #1E222A; color: #00D4FF; border: 1px solid #333946; border-radius: 3px; font-weight: bold; font-size: 12px;");
    connect(m_btnFullDockToggle, &QPushButton::clicked, this, &DAWMainWorkspace::toggleDockFloating);
    barLayout->addWidget(m_btnFullDockToggle);

    layout->addWidget(m_transportBar);

    // 2. Full Workspace Channel Strips Scroll Area
    auto *mixerArea = new QFrame(m_fullViewWidget);
    mixerArea->setObjectName("DAWMixerArea");
    auto *mixerLayout = new QHBoxLayout(mixerArea);
    mixerLayout->setContentsMargins(4, 4, 4, 4);
    mixerLayout->setSpacing(6);

    m_scrollArea = new QScrollArea(mixerArea);
    m_scrollArea->setObjectName("DAWScrollArea");
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scrollArea->setStyleSheet("background-color: #121417; border: none;");

    m_stripsContainer = new QWidget(m_scrollArea);
    m_stripsContainer->setObjectName("DAWChannelStripContainer");
    m_stripsLayout = new QHBoxLayout(m_stripsContainer);
    m_stripsLayout->setContentsMargins(4, 4, 4, 4);
    m_stripsLayout->setSpacing(4);
    m_stripsLayout->setAlignment(Qt::AlignLeft);

    m_scrollArea->setWidget(m_stripsContainer);
    m_stripsContainer->installEventFilter(this);
    if (m_scrollArea->viewport()) {
        m_scrollArea->viewport()->installEventFilter(this);
    }
    mixerLayout->addWidget(m_scrollArea, 1);

    // 3. Master Bus Strip Pinned to the Right
    m_masterStripFrame = new QFrame(mixerArea);
    m_masterStripFrame->setObjectName("DAWMasterStrip");
    m_masterStripFrame->setFixedWidth(130);

    auto *masterLayout = new QVBoxLayout(m_masterStripFrame);
    masterLayout->setContentsMargins(4, 4, 4, 4);
    masterLayout->setSpacing(4);

    auto *masterHeader = new QLabel("MASTER BUS", m_masterStripFrame);
    masterHeader->setStyleSheet("color: #00D4FF; font-weight: 800; font-size: 11px; text-align: center; padding: 4px;");
    masterHeader->setAlignment(Qt::AlignCenter);
    masterLayout->addWidget(masterHeader);

    auto *meterFaderLayout = new QHBoxLayout();
    meterFaderLayout->setSpacing(6);

    m_masterMeter = new DAWMeterWidget(m_masterStripFrame);
    m_masterMeter->setStereo(true);
    m_masterMeter->setMinimumHeight(130);
    meterFaderLayout->addWidget(m_masterMeter, 0);

    m_fullMasterSlider = new QSlider(Qt::Vertical, m_masterStripFrame);
    m_fullMasterSlider->setObjectName("DAWFaderSlider");
    m_fullMasterSlider->setRange(0, 1000);
    m_fullMasterSlider->setValue(750);
    m_fullMasterSlider->setMinimumHeight(130);
    m_fullMasterSlider->setToolTip("Master Volume (Double-click: 0 dB)");
    m_fullMasterSlider->installEventFilter(this);
    connect(m_fullMasterSlider, &QSlider::valueChanged, this, &DAWMainWorkspace::onMasterSliderChanged);
    meterFaderLayout->addWidget(m_fullMasterSlider, 0, Qt::AlignHCenter);

    masterLayout->addLayout(meterFaderLayout, 1);

    auto *fullMasterBottom = new QHBoxLayout();
    fullMasterBottom->setSpacing(4);

    m_fullMasterDb = new QLabel("0.0 dB", m_masterStripFrame);
    m_fullMasterDb->setObjectName("DAWFaderDbReadout");
    m_fullMasterDb->setAlignment(Qt::AlignCenter);
    fullMasterBottom->addWidget(m_fullMasterDb, 1);

    m_fullMasterMute = new QPushButton("MUTE", m_masterStripFrame);
    m_fullMasterMute->setObjectName("DAWBtnMute");
    m_fullMasterMute->setCursor(Qt::PointingHandCursor);
    connect(m_fullMasterMute, &QPushButton::clicked, this, &DAWMainWorkspace::onMasterMuteClicked);
    fullMasterBottom->addWidget(m_fullMasterMute);

    masterLayout->addLayout(fullMasterBottom);

    mixerLayout->addWidget(m_masterStripFrame, 0);

    layout->addWidget(mixerArea, 1);
}

void DAWMainWorkspace::setDisplayMode(DAWDisplayMode mode)
{
    m_displayMode = mode;
    int idx = static_cast<int>(mode);
    if (m_viewStack && m_viewStack->currentIndex() != idx) {
        m_viewStack->setCurrentIndex(idx);
    }
}

bool DAWMainWorkspace::eventFilter(QObject *obj, QEvent *event)
{
    if ((obj == m_fullMasterSlider || obj == m_compactMasterSlider) &&
        event->type() == QEvent::MouseButtonDblClick) {
        setMasterGainMul(1.0f);
        return true;
    }

    if ((obj == m_stripsContainer || obj == m_compactStripsContainer ||
         (m_scrollArea && obj == m_scrollArea->viewport()) ||
         (m_compactScrollArea && obj == m_compactScrollArea->viewport())) &&
        event->type() == QEvent::MouseButtonPress) {
        auto *mouseEv = static_cast<QMouseEvent *>(event);
        if (mouseEv->button() == Qt::LeftButton && !(mouseEv->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier))) {
            clearSelection();
        }
    }

    if (event->type() == QEvent::KeyPress) {
        auto *keyEv = static_cast<QKeyEvent *>(event);
        QWidget *focused = focusWidget();
        if (!qobject_cast<QLineEdit *>(focused) && !qobject_cast<QSpinBox *>(focused)) {
            if (keyEv->matches(QKeySequence::SelectAll) || 
                ((keyEv->modifiers() & Qt::ControlModifier) && keyEv->key() == Qt::Key_A)) {
                selectAllStrips();
                return true;
            }
            if (keyEv->key() == Qt::Key_Escape) {
                clearSelection();
                return true;
            }
            if (keyEv->key() == Qt::Key_Delete || keyEv->key() == Qt::Key_Backspace) {
                deleteSelectedChannels();
                return true;
            }
        }
    }

    return QFrame::eventFilter(obj, event);
}

void DAWMainWorkspace::resizeEvent(QResizeEvent *event)
{
    QFrame::resizeEvent(event);
    QDockWidget *dock = findParentDock();
    if (dock && dock->isFloating()) {
        if (m_displayMode != DAWDisplayMode::Full) {
            setDisplayMode(DAWDisplayMode::Full);
        }
    } else {
        int h = height();
        if (h < 280 && m_displayMode != DAWDisplayMode::Compact) {
            setDisplayMode(DAWDisplayMode::Compact);
        } else if (h >= 320 && m_displayMode != DAWDisplayMode::Full) {
            setDisplayMode(DAWDisplayMode::Full);
        }
    }
}

void DAWMainWorkspace::showEvent(QShowEvent *event)
{
    QFrame::showEvent(event);
    hookDockWidget();
    hookMasterAudio();
    QDockWidget *dock = findParentDock();
    if (dock && dock->isFloating()) {
        setDisplayMode(DAWDisplayMode::Full);
    } else {
        int h = height();
        setDisplayMode(h < 320 ? DAWDisplayMode::Compact : DAWDisplayMode::Full);
    }
}

void DAWMainWorkspace::hookDockWidget()
{
    if (m_dockHooked) return;
    QDockWidget *dock = findParentDock();
    if (dock) {
        m_dockHooked = true;
        connect(dock, &QDockWidget::topLevelChanged, this, &DAWMainWorkspace::onDockFloatingChanged);
        updateDockButtons(dock->isFloating());
    }
}

QDockWidget *DAWMainWorkspace::findParentDock()
{
    QWidget *p = parentWidget();
    while (p) {
        QDockWidget *dock = qobject_cast<QDockWidget *>(p);
        if (dock) return dock;
        p = p->parentWidget();
    }
    QMainWindow *mainWindow = static_cast<QMainWindow *>(obs_frontend_get_main_window());
    if (mainWindow) {
        return mainWindow->findChild<QDockWidget *>("obs_daw_mixer_dock");
    }
    return nullptr;
}

void DAWMainWorkspace::toggleDockFloating()
{
    QDockWidget *dock = findParentDock();
    if (dock) {
        bool cur = dock->isFloating();
        dock->setFloating(!cur);
        if (!cur) {
            dock->resize(1100, 680);
            dock->raise();
            dock->activateWindow();
            setDisplayMode(DAWDisplayMode::Full);
        } else {
            setDisplayMode(height() < 320 ? DAWDisplayMode::Compact : DAWDisplayMode::Full);
        }
        updateDockButtons(!cur);
    }
}

void DAWMainWorkspace::onDockFloatingChanged(bool floating)
{
    updateDockButtons(floating);
    if (floating) {
        setDisplayMode(DAWDisplayMode::Full);
    } else {
        setDisplayMode(height() < 320 ? DAWDisplayMode::Compact : DAWDisplayMode::Full);
    }
}

void DAWMainWorkspace::updateDockButtons(bool floating)
{
    if (m_compactBtnDockToggle) {
        if (floating) {
            m_compactBtnDockToggle->setText("⬇ Acoplar a OBS");
            m_compactBtnDockToggle->setToolTip("Re-dock console into OBS window");
        } else {
            m_compactBtnDockToggle->setText("⛶ Expandir a Ventana Completa");
            m_compactBtnDockToggle->setToolTip("Undock and expand to full Studio DAW Console");
        }
    }
    if (m_btnFullDockToggle) {
        if (floating) {
            m_btnFullDockToggle->setText("⬇");
            m_btnFullDockToggle->setToolTip("Dock back into OBS Studio");
        } else {
            m_btnFullDockToggle->setText("⛶");
            m_btnFullDockToggle->setToolTip("Undock to separate floating studio window");
        }
    }
}

// ---------------------------------------------------------------------------
// Audio Enumeration & Master Bus Control
// ---------------------------------------------------------------------------

bool DAWMainWorkspace::enumAudioSourcesProc(void *data, obs_source_t *source)
{
    auto *sourcesList = static_cast<std::vector<obs_source_t *> *>(data);
    if (!source) return true;

    // Filter out removed or private sources
    if (obs_source_removed(source) || obs_obj_is_private(source)) {
        return true;
    }

    // Must be an input source
    enum obs_source_type type = obs_source_get_type(source);
    if (type != OBS_SOURCE_TYPE_INPUT) {
        return true;
    }

    // STRICTLY filter out scene transitions (e.g. Desvanecimiento), scenes, groups, and filters
    if (type == OBS_SOURCE_TYPE_TRANSITION || type == OBS_SOURCE_TYPE_SCENE || type == OBS_SOURCE_TYPE_FILTER) {
        return true;
    }

    if (obs_source_is_scene(source) || obs_source_is_group(source)) {
        return true;
    }

    const char *id = obs_source_get_id(source);
    if (id && QString::fromUtf8(id).toLower().contains("transition")) {
        return true;
    }

    const char *name = obs_source_get_name(source);
    if (name) {
        QString nameStr = QString::fromUtf8(name);
        if (nameStr.contains("Desvanecimiento", Qt::CaseInsensitive) ||
            nameStr.contains("Fade", Qt::CaseInsensitive) ||
            nameStr.contains("Corte", Qt::CaseInsensitive) ||
            nameStr.contains("Cut", Qt::CaseInsensitive) ||
            nameStr.contains("Stinger", Qt::CaseInsensitive) ||
            nameStr.contains("Luma", Qt::CaseInsensitive) ||
            nameStr.contains("Swipe", Qt::CaseInsensitive) ||
            nameStr.contains("Slide", Qt::CaseInsensitive)) {
            return true;
        }
    }

    // Must have OBS_SOURCE_AUDIO flag
    uint32_t flags = obs_source_get_output_flags(source);
    if ((flags & OBS_SOURCE_AUDIO) == 0) {
        return true;
    }

    obs_source_get_ref(source);
    sourcesList->push_back(source);
    return true;
}

void DAWMainWorkspace::refreshAudioSources()
{
    std::vector<obs_source_t *> currentSources;

    // 1. Enumerate all active audio input sources
    obs_enum_sources(enumAudioSourcesProc, &currentSources);

    // 2. Global audio output devices (Desktop audio 1 & 2, Mic/Aux 1..4)
    // NOTE: OBS global audio channels start at 1 up to 6.
    // Index 0 in OBS is the active scene transition ("Desvanecimiento") and MUST NEVER be queried here!
    for (int i = 1; i <= 6; ++i) {
        obs_source_t *globalSource = obs_get_output_source(i);
        if (globalSource) {
            enum obs_source_type type = obs_source_get_type(globalSource);
            uint32_t flags = obs_source_get_output_flags(globalSource);
            if (type == OBS_SOURCE_TYPE_INPUT && (flags & OBS_SOURCE_AUDIO) != 0 &&
                !obs_source_is_scene(globalSource) && !obs_source_removed(globalSource) &&
                type != OBS_SOURCE_TYPE_TRANSITION) {
                bool found = false;
                for (auto *s : currentSources) {
                    if (s == globalSource) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    currentSources.push_back(globalSource);
                } else {
                    obs_source_release(globalSource);
                }
            } else {
                obs_source_release(globalSource);
            }
        }
    }

    // Ensure Master Bus audio listener is hooked to OBS Master Output (Track 1)
    hookMasterAudio();

    updateMasterVolumeUI(m_masterGainMul);
    updateMasterMuteUI(m_masterMuted);

    std::set<obs_source_t *> currentSet(currentSources.begin(), currentSources.end());

    // --- Reconcile Full Vertical Strips ---
    for (auto it = m_channelStrips.begin(); it != m_channelStrips.end();) {
        obs_source_t *s = (*it)->source();
        if (currentSet.find(s) == currentSet.end()) {
            m_stripsLayout->removeWidget(*it);
            (*it)->deleteLater();
            it = m_channelStrips.erase(it);
        } else {
            ++it;
        }
    }

    std::set<obs_source_t *> existingFullSources;
    for (auto *strip : m_channelStrips) {
        existingFullSources.insert(strip->source());
    }

    int nextFullIndex = static_cast<int>(m_channelStrips.size()) + 1;
    for (auto *src : currentSources) {
        if (existingFullSources.find(src) == existingFullSources.end()) {
            auto *strip = new DAWChannelStrip(src, nextFullIndex, m_stripsContainer);
            connect(strip, &DAWChannelStrip::soloChanged, this, &DAWMainWorkspace::onChannelSoloChanged);
            connect(strip, &DAWChannelStrip::deleteRequested, this, &DAWMainWorkspace::onChannelDeleteRequested);
            connect(strip, &DAWChannelStrip::stripClicked, this, [this](DAWChannelStrip *s, Qt::KeyboardModifiers mods) {
                int idx = -1;
                for (size_t i = 0; i < m_channelStrips.size(); ++i) {
                    if (m_channelStrips[i] == s) {
                        idx = static_cast<int>(i);
                        break;
                    }
                }
                if (idx >= 0) {
                    handleStripClicked(idx, mods);
                }
            });
            connect(strip, &DAWChannelStrip::userVolumeChanged, this, [this](obs_source_t *s, float vol) {
                for (auto *cs : m_compactStrips) {
                    if (cs && cs->source() == s) {
                        cs->setUserVolumeUI(vol);
                        break;
                    }
                }
            });
            connect(strip, &DAWChannelStrip::colorChanged, this, [this](obs_source_t *s, const QColor &c) {
                for (auto *cs : m_compactStrips) {
                    if (cs->source() == s) {
                        cs->applyTrackColor(c, false);
                        break;
                    }
                }
            });
            m_stripsLayout->addWidget(strip);
            m_channelStrips.push_back(strip);
            strip->installEventFilter(this);
            existingFullSources.insert(src);
            nextFullIndex++;
        }
    }

    // --- Reconcile Compact Horizontal Strips ---
    for (auto it = m_compactStrips.begin(); it != m_compactStrips.end();) {
        obs_source_t *s = (*it)->source();
        if (currentSet.find(s) == currentSet.end()) {
            m_compactStripsLayout->removeWidget(*it);
            (*it)->deleteLater();
            it = m_compactStrips.erase(it);
        } else {
            ++it;
        }
    }

    std::set<obs_source_t *> existingCompactSources;
    for (auto *cstrip : m_compactStrips) {
        existingCompactSources.insert(cstrip->source());
    }

    int nextCompactIndex = static_cast<int>(m_compactStrips.size()) + 1;
    for (auto *src : currentSources) {
        if (existingCompactSources.find(src) == existingCompactSources.end()) {
            auto *cstrip = new DAWCompactStrip(src, nextCompactIndex, m_compactStripsContainer);
            connect(cstrip, &DAWCompactStrip::soloChanged, this, &DAWMainWorkspace::onCompactChannelSoloChanged);
            connect(cstrip, &DAWCompactStrip::deleteRequested, this, &DAWMainWorkspace::onChannelDeleteRequested);
            connect(cstrip, &DAWCompactStrip::stripClicked, this, [this](DAWCompactStrip *cs, Qt::KeyboardModifiers mods) {
                int idx = -1;
                for (size_t i = 0; i < m_compactStrips.size(); ++i) {
                    if (m_compactStrips[i] == cs) {
                        idx = static_cast<int>(i);
                        break;
                    }
                }
                if (idx >= 0) {
                    handleStripClicked(idx, mods);
                }
            });
            connect(cstrip, &DAWCompactStrip::userVolumeChanged, this, [this](obs_source_t *s, float vol) {
                for (auto *fs : m_channelStrips) {
                    if (fs && fs->source() == s) {
                        fs->setUserVolumeUI(vol);
                        break;
                    }
                }
            });
            connect(cstrip, &DAWCompactStrip::colorChanged, this, [this](obs_source_t *s, const QColor &c) {
                for (auto *fs : m_channelStrips) {
                    if (fs->source() == s) {
                        fs->applyTrackColor(c, false);
                        break;
                    }
                }
            });
            m_compactStripsLayout->addWidget(cstrip);
            m_compactStrips.push_back(cstrip);
            cstrip->installEventFilter(this);
            existingCompactSources.insert(src);
            nextCompactIndex++;
        }
    }

    // Ensure sequential channel indexing (CH 01, CH 02, ...)
    for (size_t i = 0; i < m_channelStrips.size(); ++i) {
        m_channelStrips[i]->setChannelIndex(static_cast<int>(i + 1));
    }
    for (size_t i = 0; i < m_compactStrips.size(); ++i) {
        m_compactStrips[i]->setChannelIndex(static_cast<int>(i + 1));
    }

    updateSelectionUI();

    // Release temporary references acquired in enumeration
    for (auto *src : currentSources) {
        obs_source_release(src);
    }
}

// ---------------------------------------------------------------------------
// Master Bus Gain & Mute Implementation
// ---------------------------------------------------------------------------

void DAWMainWorkspace::onMasterSliderChanged(int value)
{
    float mul = dawFaderPosToMul(value);
    setMasterGainMul(mul);
}

void DAWMainWorkspace::setMasterGainMul(float mul)
{
    m_masterGainMul = mul;
    s_masterGainMul.store(mul);
    updateMasterVolumeUI(mul);

    s_applyingMasterGain.store(true);
    for (auto *strip : m_channelStrips) {
        if (strip) {
            strip->applyMasterGain(m_masterGainMul, m_masterMuted);
        }
    }
    for (auto *cstrip : m_compactStrips) {
        if (cstrip) {
            cstrip->syncMasterGainUI(m_masterGainMul, m_masterMuted);
        }
    }
    s_applyingMasterGain.store(false);
}

void DAWMainWorkspace::onMasterMuteClicked()
{
    setMasterMuted(!m_masterMuted);
}

void DAWMainWorkspace::setMasterMuted(bool muted)
{
    m_masterMuted = muted;
    s_masterMuted.store(muted);
    updateMasterMuteUI(muted);

    s_applyingMasterGain.store(true);
    for (auto *strip : m_channelStrips) {
        if (strip) {
            strip->applyMasterGain(m_masterGainMul, muted);
        }
    }
    for (auto *cstrip : m_compactStrips) {
        if (cstrip) {
            cstrip->syncMasterGainUI(m_masterGainMul, muted);
        }
    }
    s_applyingMasterGain.store(false);
}

void DAWMainWorkspace::updateMasterVolumeUI(float volMul)
{
    int faderPos = dawMulToFaderPos(volMul);
    QString dbStr = dawMulToDbString(volMul);

    if (m_compactMasterSlider && m_compactMasterSlider->value() != faderPos) {
        m_compactMasterSlider->blockSignals(true);
        m_compactMasterSlider->setValue(faderPos);
        m_compactMasterSlider->blockSignals(false);
    }
    if (m_compactMasterDb) {
        m_compactMasterDb->setText(dbStr);
    }
    if (m_fullMasterSlider && m_fullMasterSlider->value() != faderPos) {
        m_fullMasterSlider->blockSignals(true);
        m_fullMasterSlider->setValue(faderPos);
        m_fullMasterSlider->blockSignals(false);
    }
    if (m_fullMasterDb) {
        m_fullMasterDb->setText(dbStr);
    }
}

void DAWMainWorkspace::updateMasterMuteUI(bool muted)
{
    QString muteStyleMuted = "background-color: #DC2626; color: #FFFFFF; font-weight: bold; font-size: 8px; border-radius: 2px; padding: 2px 4px;";
    QString muteStyleNormal = "background-color: #1E222A; color: #94A3B8; border: 1px solid #333946; font-size: 8px; font-weight: bold; border-radius: 2px; padding: 2px 4px;";

    if (m_compactMasterMute) {
        m_compactMasterMute->setStyleSheet(muted ? muteStyleMuted : muteStyleNormal);
    }
    if (m_fullMasterMute) {
        m_fullMasterMute->setStyleSheet(muted ? muteStyleMuted : muteStyleNormal);
    }
}

void DAWMainWorkspace::hookMasterAudio()
{
    if (m_audioCallbackConnected) return;
    audio_t *audio = obs_get_audio();
    if (audio) {
        m_audioCallbackConnected = audio_output_connect(audio, 0, nullptr, onMasterAudioFrame, this);
    }
}

void DAWMainWorkspace::unhookMasterAudio()
{
    if (!m_audioCallbackConnected) return;
    audio_t *audio = obs_get_audio();
    if (audio) {
        audio_output_disconnect(audio, 0, onMasterAudioFrame, this);
    }
    m_audioCallbackConnected = false;
}

void DAWMainWorkspace::onMasterAudioFrame(void *param, size_t, struct audio_data *data)
{
    auto *self = static_cast<DAWMainWorkspace *>(param);
    if (!self || !data) return;

    float peakL = 0.0f;
    float peakR = 0.0f;
    if (data->frames > 0 && data->data[0]) {
        const float *l = reinterpret_cast<const float *>(data->data[0]);
        const float *r = data->data[1] ? reinterpret_cast<const float *>(data->data[1]) : l;
        for (uint32_t i = 0; i < data->frames; ++i) {
            float al = fabsf(l[i]);
            float ar = fabsf(r[i]);
            if (al > peakL) peakL = al;
            if (ar > peakR) peakR = ar;
        }
    }

    // Mix 0 already has all source channel volumes and master gain applied
    float mag[MAX_AUDIO_CHANNELS] = {0};
    float peak[MAX_AUDIO_CHANNELS] = {0};
    float inPeak[MAX_AUDIO_CHANNELS] = {0};

    mag[0] = peakL;
    mag[1] = peakR;
    peak[0] = peakL;
    peak[1] = peakR;
    inPeak[0] = peakL;
    inPeak[1] = peakR;

    if (self->m_masterMeter) {
        self->m_masterMeter->updateLevels(mag, peak, inPeak);
    }
    if (self->m_compactMasterMeter) {
        self->m_compactMasterMeter->updateLevels(mag, peak, inPeak);
    }
}

// ---------------------------------------------------------------------------
// Add Audio Input & Templates / Presets Actions
// ---------------------------------------------------------------------------

void DAWMainWorkspace::onAddInputClicked()
{
    DAWAddSourceDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        QString typeId = dlg.chosenTypeId();
        QString name = dlg.chosenName();
        QString deviceId = dlg.chosenDeviceId();

        // Check for duplicate source name
        obs_source_t *existing = obs_get_source_by_name(name.toUtf8().constData());
        if (existing) {
            obs_source_release(existing);
            QMessageBox::warning(this, tr("Nombre ya en uso"), tr("Ya existe una fuente con el nombre \"%1\". Por favor elige un nombre diferente.").arg(name));
            return;
        }

        obs_data_t *settings = obs_data_create();
        if (!deviceId.isEmpty() && deviceId != "default") {
            obs_data_set_string(settings, "device_id", deviceId.toUtf8().constData());
        }

        obs_source_t *newSource = obs_source_create(typeId.toUtf8().constData(), name.toUtf8().constData(), settings, nullptr);
        obs_data_release(settings);

        if (newSource) {
            obs_source_t *sceneSrc = obs_frontend_get_current_scene();
            if (!sceneSrc) {
                obs_enum_scenes([](void *p, obs_source_t *s) -> bool {
                    auto *out = static_cast<obs_source_t **>(p);
                    *out = s;
                    obs_source_get_ref(s);
                    return false;
                }, &sceneSrc);
            }

            if (sceneSrc) {
                obs_scene_t *scene = obs_scene_from_source(sceneSrc);
                if (scene) {
                    obs_scene_add(scene, newSource);
                }
                obs_source_release(sceneSrc);
            }
            obs_source_release(newSource);
            refreshAudioSources();
        } else {
            QMessageBox::critical(this, tr("Error"), tr("No se pudo crear la entrada de audio \"%1\".").arg(name));
        }
    }
}

void DAWMainWorkspace::onTemplatesMenuClicked()
{
    QPushButton *senderBtn = qobject_cast<QPushButton *>(sender());
    QMenu menu(this);
    menu.setStyleSheet(
        "QMenu { background-color: #16191E; color: #E2E8F0; border: 1px solid #252A32; font-size: 11px; padding: 4px; }"
        "QMenu::item { padding: 6px 20px; border-radius: 2px; }"
        "QMenu::item:selected { background-color: #0284C7; color: #FFFFFF; font-weight: bold; }"
        "QMenu::separator { height: 1px; background: #252A32; margin: 4px 6px; }"
    );

    // Submenu: Factory Templates
    QMenu *factoryMenu = menu.addMenu("⚡ Plantillas de Fábrica MIDAS MR18");
    factoryMenu->setStyleSheet(menu.styleSheet());
    auto factoryList = DAWTemplateManager::getFactoryTemplates();
    for (const auto &t : factoryList) {
        QAction *act = factoryMenu->addAction(t.name);
        connect(act, &QAction::triggered, this, [this, t]() {
            auto reply = QMessageBox::question(this, "Cargar Plantilla",
                QString("¿Deseas aplicar la plantilla \"%1\"?\nSe reemplazarán las entradas de audio actuales del mezclador y se configurarán los canales.").arg(t.name),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
            if (reply == QMessageBox::Yes) {
                DAWTemplateManager::applyTemplateToWorkspace(this, t, true, true);
            }
        });
    }

    // Submenu: User Templates
    auto userList = DAWTemplateManager::getUserTemplates();
    if (!userList.isEmpty()) {
        QMenu *userMenu = menu.addMenu("👤 Mis Plantillas Guardadas");
        userMenu->setStyleSheet(menu.styleSheet());
        for (const auto &t : userList) {
            QAction *act = userMenu->addAction(t.name);
            connect(act, &QAction::triggered, this, [this, t]() {
                auto reply = QMessageBox::question(this, "Cargar Plantilla",
                    QString("¿Deseas aplicar la plantilla \"%1\"?\nSe reemplazarán las entradas de audio actuales del mezclador y se configurarán los canales.").arg(t.name),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                if (reply == QMessageBox::Yes) {
                    DAWTemplateManager::applyTemplateToWorkspace(this, t, true, true);
                }
            });
        }
    }

    menu.addSeparator();

    QAction *actClearAll = menu.addAction("🗑 Limpiar Todos los Canales...");
    connect(actClearAll, &QAction::triggered, this, [this]() {
        clearAllCustomAudioSources(true);
    });

    menu.addSeparator();

    QAction *actSave = menu.addAction("💾 Guardar Plantilla Actual...");
    connect(actSave, &QAction::triggered, this, [this]() {
        bool ok = false;
        QString name = QInputDialog::getText(this, "Guardar Plantilla", "Nombre de la plantilla:", QLineEdit::Normal, "Setup MIDAS MR18", &ok);
        if (ok && !name.trimmed().isEmpty()) {
            DAWTemplate tmpl = DAWTemplateManager::captureCurrentWorkspace(this, name.trimmed(), "Plantilla personalizada de usuario");
            if (DAWTemplateManager::saveUserTemplate(tmpl)) {
                QMessageBox::information(this, "Plantilla Guardada", QString("Plantilla \"%1\" guardada con éxito.").arg(name));
            }
        }
    });

    QAction *actManager = menu.addAction("📂 Administrador de Plantillas...");
    connect(actManager, &QAction::triggered, this, [this]() {
        DAWTemplateDialog dlg(this, this);
        dlg.exec();
    });

    menu.addSeparator();

    QAction *actExport = menu.addAction("⤓ Exportar Plantilla (.json)...");
    connect(actExport, &QAction::triggered, this, [this]() {
        QString path = QFileDialog::getSaveFileName(this, "Exportar Plantilla a JSON", "Setup_MIDAS.json", "Archivos JSON (*.json)");
        if (!path.isEmpty()) {
            DAWTemplate tmpl = DAWTemplateManager::captureCurrentWorkspace(this, "Setup Exportado", "Exportación de configuración");
            if (DAWTemplateManager::exportTemplateToFile(tmpl, path)) {
                QMessageBox::information(this, "Exportación Exitosa", QString("Guardado en:\n%1").arg(path));
            }
        }
    });

    QAction *actImport = menu.addAction("⤒ Importar Plantilla (.json)...");
    connect(actImport, &QAction::triggered, this, [this]() {
        QString path = QFileDialog::getOpenFileName(this, "Importar Plantilla desde JSON", "", "Archivos JSON (*.json)");
        if (!path.isEmpty()) {
            DAWTemplate tmpl;
            if (DAWTemplateManager::importTemplateFromFile(path, tmpl)) {
                DAWTemplateManager::saveUserTemplate(tmpl);
                auto reply = QMessageBox::question(this, "Plantilla Importada",
                    QString("Plantilla \"%1\" importada correctamente.\n¿Deseas aplicarla ahora en el mezclador? (Se reemplazarán las entradas de audio actuales)").arg(tmpl.name),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                if (reply == QMessageBox::Yes) {
                    DAWTemplateManager::applyTemplateToWorkspace(this, tmpl, true, true);
                }
            } else {
                QMessageBox::critical(this, "Error", "El archivo seleccionado no es válido.");
            }
        }
    });

    if (senderBtn) {
        menu.exec(senderBtn->mapToGlobal(QPoint(0, senderBtn->height())));
    } else {
        menu.exec(QCursor::pos());
    }
}

void DAWMainWorkspace::onChannelDeleteRequested(obs_source_t *source)
{
    for (auto it = m_channelStrips.begin(); it != m_channelStrips.end();) {
        if ((*it)->source() == source) {
            (*it)->prepareForRemoval();
            m_stripsLayout->removeWidget(*it);
            (*it)->deleteLater();
            it = m_channelStrips.erase(it);
        } else {
            ++it;
        }
    }
    for (auto it = m_compactStrips.begin(); it != m_compactStrips.end();) {
        if ((*it)->source() == source) {
            (*it)->prepareForRemoval();
            m_compactStripsLayout->removeWidget(*it);
            (*it)->deleteLater();
            it = m_compactStrips.erase(it);
        } else {
            ++it;
        }
    }
    for (size_t i = 0; i < m_channelStrips.size(); ++i) {
        m_channelStrips[i]->setChannelIndex(static_cast<int>(i + 1));
    }
    for (size_t i = 0; i < m_compactStrips.size(); ++i) {
        m_compactStrips[i]->setChannelIndex(static_cast<int>(i + 1));
    }
    m_lastSelectedStripIndex = -1;
    updateSelectionUI();
    QMetaObject::invokeMethod(this, [this]() {
        refreshAudioSources();
    }, Qt::QueuedConnection);
}

// ---------------------------------------------------------------------------
// Monitoring Devices, Solo Handling & Layout Switching
// ---------------------------------------------------------------------------

bool DAWMainWorkspace::enumMonitoringDevicesProc(void *data, const char *name, const char *id)
{
    auto *list = static_cast<std::vector<std::pair<QString, QString>> *>(data);
    list->push_back({QString::fromUtf8(name), QString::fromUtf8(id)});
    return true;
}

void DAWMainWorkspace::populateMonitoringDevices()
{
    std::vector<std::pair<QString, QString>> devices;
    obs_enum_audio_monitoring_devices(enumMonitoringDevicesProc, &devices);

    const char *currentName = nullptr;
    const char *currentId = nullptr;
    obs_get_audio_monitoring_device(&currentName, &currentId);
    QString curIdStr = QString::fromUtf8(currentId ? currentId : "");

    auto syncCombo = [&](QComboBox *combo) {
        if (!combo) return;
        combo->blockSignals(true);
        combo->clear();
        int activeIdx = 0;
        for (size_t i = 0; i < devices.size(); ++i) {
            combo->addItem(devices[i].first, devices[i].second);
            if (devices[i].second == curIdStr) {
                activeIdx = static_cast<int>(i);
            }
        }
        combo->setCurrentIndex(activeIdx);
        combo->blockSignals(false);
    };
    syncCombo(m_deviceSelector);
    syncCombo(m_compactDeviceSelector);
}

void DAWMainWorkspace::onMonitoringDeviceChanged(int index)
{
    QComboBox *combo = qobject_cast<QComboBox *>(sender());
    if (!combo || index < 0) return;

    QString devId = combo->itemData(index).toString();
    QString devName = combo->itemText(index);

    obs_set_audio_monitoring_device(devName.toUtf8().constData(), devId.toUtf8().constData());

    if (combo == m_deviceSelector && m_compactDeviceSelector) {
        m_compactDeviceSelector->blockSignals(true);
        m_compactDeviceSelector->setCurrentIndex(index);
        m_compactDeviceSelector->blockSignals(false);
    } else if (combo == m_compactDeviceSelector && m_deviceSelector) {
        m_deviceSelector->blockSignals(true);
        m_deviceSelector->setCurrentIndex(index);
        m_deviceSelector->blockSignals(false);
    }
}

void DAWMainWorkspace::onChannelSoloChanged(DAWChannelStrip *strip, bool soloed)
{
    bool wasSolo = m_soloActive;
    bool anySolo = false;
    for (auto *s : m_channelStrips) {
        if (s->isSoloed()) {
            anySolo = true;
            break;
        }
    }
    m_soloActive = anySolo;

    if (!wasSolo && anySolo) {
        for (auto *s : m_channelStrips) {
            if (s->source()) {
                s->setSavedMuteState(obs_source_muted(s->source()));
            }
        }
        for (auto *cs : m_compactStrips) {
            if (cs->source()) {
                cs->setSavedMuteState(obs_source_muted(cs->source()));
            }
        }
    }

    for (auto *s : m_channelStrips) {
        if (s->source()) {
            if (anySolo) {
                bool shouldMute = !s->isSoloed();
                obs_source_set_muted(s->source(), shouldMute);
            } else {
                obs_source_set_muted(s->source(), s->savedMuteState());
            }
        }
    }

    for (auto *cs : m_compactStrips) {
        for (auto *fs : m_channelStrips) {
            if (fs->source() == cs->source()) {
                cs->setSoloed(fs->isSoloed(), false);
                break;
            }
        }
    }

    updateSoloResetButton();
}

void DAWMainWorkspace::onCompactChannelSoloChanged(DAWCompactStrip *strip, bool soloed)
{
    bool wasSolo = m_soloActive;
    bool anySolo = false;
    for (auto *cs : m_compactStrips) {
        if (cs->isSoloed()) {
            anySolo = true;
            break;
        }
    }
    m_soloActive = anySolo;

    if (!wasSolo && anySolo) {
        for (auto *s : m_channelStrips) {
            if (s->source()) {
                s->setSavedMuteState(obs_source_muted(s->source()));
            }
        }
        for (auto *cs : m_compactStrips) {
            if (cs->source()) {
                cs->setSavedMuteState(obs_source_muted(cs->source()));
            }
        }
    }

    for (auto *cs : m_compactStrips) {
        if (cs->source()) {
            if (anySolo) {
                bool shouldMute = !cs->isSoloed();
                obs_source_set_muted(cs->source(), shouldMute);
            } else {
                obs_source_set_muted(cs->source(), cs->savedMuteState());
            }
        }
    }

    for (auto *fs : m_channelStrips) {
        for (auto *cs : m_compactStrips) {
            if (cs->source() == fs->source()) {
                fs->setSoloed(cs->isSoloed());
                break;
            }
        }
    }

    updateSoloResetButton();
}

void DAWMainWorkspace::resetAllSolos()
{
    for (auto *s : m_channelStrips) {
        s->setSoloed(false);
        if (s->source()) {
            obs_source_set_muted(s->source(), s->savedMuteState());
        }
    }
    for (auto *cs : m_compactStrips) {
        cs->setSoloed(false, false);
        if (cs->source()) {
            obs_source_set_muted(cs->source(), cs->savedMuteState());
        }
    }
    m_soloActive = false;
    updateSoloResetButton();
}

void DAWMainWorkspace::updateSoloResetButton()
{
    if (m_compactBtnSoloReset) {
        m_compactBtnSoloReset->setEnabled(m_soloActive);
        if (m_soloActive) {
            m_compactBtnSoloReset->setStyleSheet("background-color: #D97706; color: #FFFFFF; border: 1px solid #F59E0B; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 2px 8px;");
        } else {
            m_compactBtnSoloReset->setStyleSheet("background-color: #1E222A; color: #475569; border: 1px solid #333946; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 2px 8px;");
        }
    }
}

void DAWMainWorkspace::onMarshallCodeEditorClicked()
{
    MarshallCodeEditor::openGlobalEditor();
}

void DAWMainWorkspace::onRecordClicked()
{
    if (obs_frontend_recording_active()) {
        obs_frontend_recording_stop();
        m_recordElapsedTimer.invalidate();
    } else {
        obs_frontend_recording_start();
        m_recordElapsedTimer.restart();
    }
    updateTransportUI();
}

void DAWMainWorkspace::onStreamClicked()
{
    if (obs_frontend_streaming_active()) {
        obs_frontend_streaming_stop();
        m_streamElapsedTimer.invalidate();
    } else {
        obs_frontend_streaming_start();
        m_streamElapsedTimer.restart();
    }
    updateTransportUI();
}

void DAWMainWorkspace::onVirtualCamClicked()
{
    if (obs_frontend_virtualcam_active()) {
        obs_frontend_stop_virtualcam();
    } else {
        obs_frontend_start_virtualcam();
    }
    updateTransportUI();
}

void DAWMainWorkspace::onReplayBufferClicked()
{
    if (obs_frontend_replay_buffer_active()) {
        obs_frontend_replay_buffer_stop();
    } else {
        obs_frontend_replay_buffer_start();
    }
    updateTransportUI();
}

void DAWMainWorkspace::updateTransportUI()
{
    bool rec = obs_frontend_recording_active();
    m_btnRecord->setProperty("active", rec);
    m_btnRecord->setText(rec ? "■ STOP REC" : "● REC");
    style()->unpolish(m_btnRecord);
    style()->polish(m_btnRecord);

    bool stream = obs_frontend_streaming_active();
    m_btnStream->setProperty("active", stream);
    m_btnStream->setText(stream ? "■ STOP LIVE" : "📡 LIVE");
    style()->unpolish(m_btnStream);
    style()->polish(m_btnStream);

    bool vcam = obs_frontend_virtualcam_active();
    m_btnVirtualCam->setProperty("active", vcam);
    style()->unpolish(m_btnVirtualCam);
    style()->polish(m_btnVirtualCam);

    bool replay = obs_frontend_replay_buffer_active();
    m_btnReplayBuffer->setProperty("active", replay);
    style()->unpolish(m_btnReplayBuffer);
    style()->polish(m_btnReplayBuffer);

    // Update Marshall CODE connection status button style
    bool codeConnected = MarshallCodeController::instance().isConnected();
    QString codeStyleConnected = "background-color: #382A10; color: #FACC15; border: 1px solid #EAB308; border-radius: 4px; font-weight: bold; font-size: 9px; padding: 4px 6px;";
    QString codeStyleDisconnected = "background-color: #201C17; color: #A8A29E; border: 1px solid #44403C; border-radius: 4px; font-weight: bold; font-size: 9px; padding: 4px 6px;";

    m_btnMarshallCode->setStyleSheet(codeConnected ? codeStyleConnected : codeStyleDisconnected);
    if (m_compactBtnMarshallCode) {
        m_compactBtnMarshallCode->setStyleSheet(codeConnected ? codeStyleConnected : codeStyleDisconnected);
    }

    // Periodically poll for newly connected audio inputs/devices (every 1 second = 10 * 100ms)
    m_pollSourceTicks++;
    if (m_pollSourceTicks >= 10) {
        m_pollSourceTicks = 0;
        refreshAudioSources();
    }
}

void DAWMainWorkspace::updateTimecode()
{
    qint64 ms = 0;
    if (m_recordElapsedTimer.isValid()) {
        ms = m_recordElapsedTimer.elapsed();
    } else if (m_streamElapsedTimer.isValid()) {
        ms = m_streamElapsedTimer.elapsed();
    }

    int hours = static_cast<int>(ms / 3600000);
    int mins = static_cast<int>((ms % 3600000) / 60000);
    int secs = static_cast<int>((ms % 60000) / 1000);
    int millis = static_cast<int>(ms % 1000);

    QString tc = QString("%1:%2:%3.%4")
        .arg(hours, 2, 10, QChar('0'))
        .arg(mins, 2, 10, QChar('0'))
        .arg(secs, 2, 10, QChar('0'))
        .arg(millis, 3, 10, QChar('0'));

    m_timecodeLabel->setText(tc);
    if (m_compactTimecodeLabel) {
        m_compactTimecodeLabel->setText(tc);
    }
}

void DAWMainWorkspace::updateSystemStats()
{
    obs_video_info ovi;
    if (obs_get_video_info(&ovi)) {
        double fps = static_cast<double>(ovi.fps_num) / static_cast<double>(ovi.fps_den);
        m_fpsLabel->setText(QString("FPS: %1").arg(fps, 0, 'f', 1));
    }
}

void DAWMainWorkspace::onLayoutBtnToggled()
{
    auto *senderBtn = qobject_cast<QToolButton *>(sender());
    if (senderBtn == m_btnModeHybrid) {
        setLayoutMode(DAWLayoutMode::HybridVideoAndDAW);
    } else if (senderBtn == m_btnModeFullDAW) {
        setLayoutMode(DAWLayoutMode::FullDAWConsole);
    } else if (senderBtn == m_btnModeClassic) {
        setLayoutMode(DAWLayoutMode::ClassicOBS);
    }
}

void DAWMainWorkspace::setLayoutMode(DAWLayoutMode mode)
{
    m_currentLayoutMode = mode;

    m_btnModeHybrid->blockSignals(true);
    m_btnModeFullDAW->blockSignals(true);
    m_btnModeClassic->blockSignals(true);

    m_btnModeHybrid->setChecked(mode == DAWLayoutMode::HybridVideoAndDAW);
    m_btnModeFullDAW->setChecked(mode == DAWLayoutMode::FullDAWConsole);
    m_btnModeClassic->setChecked(mode == DAWLayoutMode::ClassicOBS);

    m_btnModeHybrid->blockSignals(false);
    m_btnModeFullDAW->blockSignals(false);
    m_btnModeClassic->blockSignals(false);

    QMainWindow *mainWindow = static_cast<QMainWindow *>(obs_frontend_get_main_window());
    if (!mainWindow) return;

    QDockWidget *dock = findParentDock();
    QDockWidget *mixerDock = mainWindow->findChild<QDockWidget *>("mixerDock");

    if (mode == DAWLayoutMode::FullDAWConsole) {
        if (dock) {
            dock->setFloating(true);
            dock->setGeometry(mainWindow->x() + 30, mainWindow->y() + 50,
                              mainWindow->width() - 60, mainWindow->height() - 100);
            dock->setVisible(true);
            dock->show();
            dock->raise();
            dock->activateWindow();
            setDisplayMode(DAWDisplayMode::Full);
        }
    } else if (mode == DAWLayoutMode::HybridVideoAndDAW) {
        if (dock) {
            dock->setFloating(false);
            mainWindow->addDockWidget(Qt::BottomDockWidgetArea, dock);
            if (mixerDock) {
                mainWindow->tabifyDockWidget(mixerDock, dock);
            }
            dock->setVisible(true);
            dock->show();
            dock->raise();
            setDisplayMode(DAWDisplayMode::Compact);
        }
    } else if (mode == DAWLayoutMode::ClassicOBS) {
        if (dock) {
            dock->setVisible(false);
        }
        if (mixerDock) {
            mixerDock->setVisible(true);
            mixerDock->raise();
        }
    }
}

void DAWMainWorkspace::ensureVisibleInMainWindow()
{
    QMainWindow *mainWindow = static_cast<QMainWindow *>(obs_frontend_get_main_window());
    if (!mainWindow) return;

    QDockWidget *dock = findParentDock();
    if (dock) {
        hookDockWidget();
        if (!dock->isFloating()) {
            mainWindow->addDockWidget(Qt::BottomDockWidgetArea, dock);

            QDockWidget *mixerDock = mainWindow->findChild<QDockWidget *>("mixerDock");
            if (mixerDock) {
                mainWindow->tabifyDockWidget(mixerDock, dock);
            }

            dock->setVisible(true);
            dock->show();
            dock->raise();
            setDisplayMode(height() < 320 ? DAWDisplayMode::Compact : DAWDisplayMode::Full);
        } else {
            setDisplayMode(DAWDisplayMode::Full);
        }
        updateDockButtons(dock->isFloating());
    }

    // Permanent status bar button in OBS main window
    QStatusBar *sb = mainWindow->statusBar();
    if (sb && !mainWindow->findChild<QPushButton *>("btnOpenDAWConsole")) {
        auto *btn = new QPushButton(QString::fromUtf8("🎛️ DAW CONSOLE (F10)"), sb);
        btn->setObjectName("btnOpenDAWConsole");
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolTip("Abrir Consola de Audio Profesional DAW (F10: Consola Completa / F9: Híbrido / F11: Clásico)");
        btn->setStyleSheet(
            "QPushButton#btnOpenDAWConsole {"
            "  background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0284C7, stop:1 #0369A1);"
            "  color: #FFFFFF;"
            "  font-weight: bold;"
            "  font-size: 11px;"
            "  border: 1px solid #38BDF8;"
            "  border-radius: 3px;"
            "  padding: 3px 12px;"
            "  margin: 1px 4px;"
            "}"
            "QPushButton#btnOpenDAWConsole:hover {"
            "  background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0EA5E9, stop:1 #0284C7);"
            "  border-color: #7DD3FC;"
            "}"
            "QPushButton#btnOpenDAWConsole:pressed {"
            "  background-color: #0369A1;"
            "}"
        );
        connect(btn, &QPushButton::clicked, this, [this, dock]() {
            if (dock) {
                if (!dock->isVisible()) {
                    dock->setVisible(true);
                    dock->show();
                }
                dock->setFloating(true);
                dock->resize(1100, 680);
                dock->raise();
                dock->activateWindow();
                setDisplayMode(DAWDisplayMode::Full);
                updateDockButtons(true);
            }
        });
        sb->addPermanentWidget(btn);
    }
}

void DAWMainWorkspace::keyPressEvent(QKeyEvent *event)
{
    QWidget *focused = focusWidget();
    if (qobject_cast<QLineEdit *>(focused) || qobject_cast<QSpinBox *>(focused)) {
        QFrame::keyPressEvent(event);
        return;
    }

    if (event->key() == Qt::Key_F9) {
        setLayoutMode(DAWLayoutMode::HybridVideoAndDAW);
        event->accept();
        return;
    } else if (event->key() == Qt::Key_F10) {
        setLayoutMode(DAWLayoutMode::FullDAWConsole);
        event->accept();
        return;
    } else if (event->key() == Qt::Key_F11) {
        setLayoutMode(DAWLayoutMode::ClassicOBS);
        event->accept();
        return;
    }

    if (event->matches(QKeySequence::SelectAll) || 
        ((event->modifiers() & Qt::ControlModifier) && event->key() == Qt::Key_A)) {
        selectAllStrips();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Escape) {
        clearSelection();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        deleteSelectedChannels();
        event->accept();
        return;
    }

    QFrame::keyPressEvent(event);
}

void DAWMainWorkspace::setStripSelected(int index, bool selected)
{
    if (index >= 0 && index < static_cast<int>(m_channelStrips.size())) {
        m_channelStrips[index]->setSelected(selected);
    }
    if (index >= 0 && index < static_cast<int>(m_compactStrips.size())) {
        m_compactStrips[index]->setSelected(selected);
    }
}

void DAWMainWorkspace::handleStripClicked(int clickedIndex, Qt::KeyboardModifiers modifiers)
{
    int totalCount = std::max(static_cast<int>(m_channelStrips.size()), static_cast<int>(m_compactStrips.size()));
    if (clickedIndex < 0 || clickedIndex >= totalCount) return;

    if (modifiers & Qt::ShiftModifier) {
        int anchor = (m_lastSelectedStripIndex >= 0) ? m_lastSelectedStripIndex : 0;
        int start = std::min(anchor, clickedIndex);
        int end = std::max(anchor, clickedIndex);

        if (!(modifiers & Qt::ControlModifier)) {
            for (int i = 0; i < totalCount; ++i) {
                setStripSelected(i, i >= start && i <= end);
            }
        } else {
            for (int i = start; i <= end; ++i) {
                setStripSelected(i, true);
            }
        }
        if (m_lastSelectedStripIndex < 0) {
            m_lastSelectedStripIndex = 0;
        }
    } else if (modifiers & Qt::ControlModifier) {
        bool cur = false;
        if (clickedIndex < static_cast<int>(m_channelStrips.size()) && m_channelStrips[clickedIndex]) {
            cur = m_channelStrips[clickedIndex]->isSelected();
        } else if (clickedIndex < static_cast<int>(m_compactStrips.size()) && m_compactStrips[clickedIndex]) {
            cur = m_compactStrips[clickedIndex]->isSelected();
        }
        setStripSelected(clickedIndex, !cur);
        m_lastSelectedStripIndex = clickedIndex;
    } else {
        for (int i = 0; i < totalCount; ++i) {
            setStripSelected(i, i == clickedIndex);
        }
        m_lastSelectedStripIndex = clickedIndex;
    }

    updateSelectionUI();
}

void DAWMainWorkspace::selectAllStrips()
{
    int totalCount = std::max(static_cast<int>(m_channelStrips.size()), static_cast<int>(m_compactStrips.size()));
    for (int i = 0; i < totalCount; ++i) {
        setStripSelected(i, true);
    }
    updateSelectionUI();
}

void DAWMainWorkspace::clearSelection()
{
    int totalCount = std::max(static_cast<int>(m_channelStrips.size()), static_cast<int>(m_compactStrips.size()));
    for (int i = 0; i < totalCount; ++i) {
        setStripSelected(i, false);
    }
    m_lastSelectedStripIndex = -1;
    updateSelectionUI();
}

int DAWMainWorkspace::selectedStripCount() const
{
    int count = 0;
    if (!m_channelStrips.empty()) {
        for (const auto *strip : m_channelStrips) {
            if (strip && strip->isSelected()) count++;
        }
    } else {
        for (const auto *cstrip : m_compactStrips) {
            if (cstrip && cstrip->isSelected()) count++;
        }
    }
    return count;
}

std::vector<obs_source_t *> DAWMainWorkspace::selectedSources() const
{
    std::vector<obs_source_t *> list;
    std::set<obs_source_t *> seen;

    for (const auto *strip : m_channelStrips) {
        if (strip && strip->isSelected() && strip->source()) {
            if (seen.insert(strip->source()).second) {
                list.push_back(strip->source());
            }
        }
    }
    for (const auto *cstrip : m_compactStrips) {
        if (cstrip && cstrip->isSelected() && cstrip->source()) {
            if (seen.insert(cstrip->source()).second) {
                list.push_back(cstrip->source());
            }
        }
    }
    return list;
}

void DAWMainWorkspace::updateSelectionUI()
{
    int count = selectedStripCount();
    QString fullText = count > 0 ? QString("✕ Eliminar Seleccionados (%1)").arg(count) : "✕ Eliminar Seleccionados";
    QString compactText = count > 0 ? QString("✕ Eliminar (%1)").arg(count) : "✕ Eliminar (0)";
    bool enable = count > 0;

    if (m_btnDeleteSelected) {
        m_btnDeleteSelected->setText(fullText);
        m_btnDeleteSelected->setEnabled(enable);
        if (enable) {
            m_btnDeleteSelected->setStyleSheet(
                "QPushButton { background-color: #5C1D24; color: #FFA2B0; border: 1px solid #991B1B; font-weight: bold; font-size: 10px; border-radius: 4px; padding: 4px 8px; }"
                "QPushButton:hover { background-color: #7F1D1D; color: #FFFFFF; border-color: #DC2626; }"
            );
        } else {
            m_btnDeleteSelected->setStyleSheet(
                "QPushButton { background-color: #1A1D24; color: #475569; border: 1px solid #252A32; font-size: 10px; border-radius: 4px; padding: 4px 8px; }"
            );
        }
    }

    if (m_compactBtnDeleteSelected) {
        m_compactBtnDeleteSelected->setText(compactText);
        m_compactBtnDeleteSelected->setEnabled(enable);
        if (enable) {
            m_compactBtnDeleteSelected->setStyleSheet(
                "QPushButton { background-color: #5C1D24; color: #FFA2B0; border: 1px solid #991B1B; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 2px 6px; }"
                "QPushButton:hover { background-color: #7F1D1D; color: #FFFFFF; border-color: #DC2626; }"
            );
        } else {
            m_compactBtnDeleteSelected->setStyleSheet(
                "QPushButton { background-color: #1A1D24; color: #475569; border: 1px solid #252A32; font-size: 9px; border-radius: 2px; padding: 2px 6px; }"
            );
        }
    }
}

void DAWMainWorkspace::deleteSelectedChannels()
{
    std::vector<obs_source_t *> selected = selectedSources();
    if (selected.empty()) return;

    // Filter out global fixed sources of OBS (Desktop 1/2, Mic 1..4)
    std::vector<obs_source_t *> globalSources;
    for (int i = 1; i <= 6; ++i) {
        obs_source_t *gs = obs_get_output_source(i);
        if (gs) globalSources.push_back(gs);
    }

    std::vector<obs_source_t *> validToDelete;
    int skippedGlobals = 0;
    for (auto *s : selected) {
        bool isGlobal = false;
        for (auto *gs : globalSources) {
            if (gs == s) {
                isGlobal = true;
                break;
            }
        }
        if (!isGlobal) {
            obs_source_get_ref(s);
            validToDelete.push_back(s);
        } else {
            skippedGlobals++;
        }
    }

    for (auto *gs : globalSources) {
        obs_source_release(gs);
    }

    if (validToDelete.empty()) {
        QMessageBox::information(this, "Eliminar Canales",
            "Los canales seleccionados corresponden a dispositivos globales fijos de OBS (Audio de Escritorio o Micrófono principal) y no se pueden eliminar desde aquí.");
        return;
    }

    QString promptText;
    if (validToDelete.size() == 1) {
        const char *name = obs_source_get_name(validToDelete[0]);
        promptText = QString("¿Deseas eliminar el canal \"%1\"?").arg(QString::fromUtf8(name ? name : "seleccionado"));
    } else {
        promptText = QString("¿Deseas eliminar los %1 canales seleccionados?").arg(validToDelete.size());
    }

    if (skippedGlobals > 0) {
        promptText += QString("\n(Se conservarán %1 dispositivos globales fijos de OBS)").arg(skippedGlobals);
    }

    auto reply = QMessageBox::question(
        this,
        "Eliminar Canales",
        promptText + "\n\nEsta acción no se puede deshacer.",
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );

    if (reply == QMessageBox::Yes) {
        deleteSourcesList(validToDelete, true);
    }

    for (auto *s : validToDelete) {
        obs_source_release(s);
    }
}

void DAWMainWorkspace::clearAllCustomAudioSources(bool confirm)
{
    std::vector<obs_source_t *> globalSources;
    for (int i = 1; i <= 6; ++i) {
        obs_source_t *gs = obs_get_output_source(i);
        if (gs) globalSources.push_back(gs);
    }

    std::vector<obs_source_t *> toRemove;
    std::set<obs_source_t *> seen;

    auto checkAndAdd = [&](obs_source_t *s) {
        if (!s || obs_source_removed(s) || seen.count(s) > 0) return;

        for (auto *gs : globalSources) {
            if (gs == s) return;
        }

        // Skip sources that have video (e.g. camera, window capture, media source)
        uint32_t flags = obs_source_get_output_flags(s);
        if ((flags & OBS_SOURCE_VIDEO) != 0) return;

        obs_source_get_ref(s);
        toRemove.push_back(s);
        seen.insert(s);
    };

    for (auto *strip : m_channelStrips) {
        if (strip) checkAndAdd(strip->source());
    }
    for (auto *cstrip : m_compactStrips) {
        if (cstrip) checkAndAdd(cstrip->source());
    }

    for (auto *gs : globalSources) {
        obs_source_release(gs);
    }

    if (toRemove.empty()) {
        if (confirm) {
            QMessageBox::information(this, "Limpiar Canales", "No hay canales de audio personalizados para eliminar.");
        }
        return;
    }

    if (confirm) {
        auto reply = QMessageBox::question(
            this,
            "Limpiar Canales",
            QString("¿Estás seguro de que deseas eliminar todas las entradas de audio (%1 canales) del mezclador?\n\n(Los dispositivos globales como Audio de Escritorio y Micrófono principal se conservarán).").arg(toRemove.size()),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No
        );
        if (reply != QMessageBox::Yes) {
            for (auto *s : toRemove) {
                obs_source_release(s);
            }
            return;
        }
    }

    deleteSourcesList(toRemove, confirm);

    for (auto *s : toRemove) {
        obs_source_release(s);
    }
}

void DAWMainWorkspace::deleteSourcesList(const std::vector<obs_source_t *> &sources, bool queueRefresh)
{
    if (sources.empty()) return;

    std::set<obs_source_t *> targetSet(sources.begin(), sources.end());

    // 1. Prepare and remove Full Channel Strips from UI
    for (auto it = m_channelStrips.begin(); it != m_channelStrips.end();) {
        if ((*it)->source() && targetSet.count((*it)->source()) > 0) {
            DAWChannelStrip *strip = *it;
            strip->prepareForRemoval();
            m_stripsLayout->removeWidget(strip);
            strip->deleteLater();
            it = m_channelStrips.erase(it);
        } else {
            ++it;
        }
    }

    // 2. Prepare and remove Compact Strips from UI
    for (auto it = m_compactStrips.begin(); it != m_compactStrips.end();) {
        if ((*it)->source() && targetSet.count((*it)->source()) > 0) {
            DAWCompactStrip *cstrip = *it;
            cstrip->prepareForRemoval();
            m_compactStripsLayout->removeWidget(cstrip);
            cstrip->deleteLater();
            it = m_compactStrips.erase(it);
        } else {
            ++it;
        }
    }

    // 3. Safely remove sources from OBS
    for (auto *s : sources) {
        if (s && !obs_source_removed(s)) {
            obs_source_remove(s);
        }
    }

    // 4. Renumber remaining strips cleanly starting at CH 01
    for (size_t i = 0; i < m_channelStrips.size(); ++i) {
        m_channelStrips[i]->setChannelIndex(static_cast<int>(i + 1));
    }
    for (size_t i = 0; i < m_compactStrips.size(); ++i) {
        m_compactStrips[i]->setChannelIndex(static_cast<int>(i + 1));
    }

    m_lastSelectedStripIndex = -1;
    updateSelectionUI();

    if (queueRefresh) {
        QMetaObject::invokeMethod(this, [this]() {
            refreshAudioSources();
        }, Qt::QueuedConnection);
    }
}

void DAWMainWorkspace::hookFrontendEvents()
{
    obs_frontend_add_event_callback(onFrontendEvent, this);
}

void DAWMainWorkspace::unhookFrontendEvents()
{
    obs_frontend_remove_event_callback(onFrontendEvent, this);
}

void DAWMainWorkspace::onFrontendEvent(enum obs_frontend_event event, void *private_data)
{
    auto *self = static_cast<DAWMainWorkspace *>(private_data);
    if (!self) return;

    switch (event) {
    case OBS_FRONTEND_EVENT_RECORDING_STARTED:
    case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
    case OBS_FRONTEND_EVENT_STREAMING_STARTED:
    case OBS_FRONTEND_EVENT_STREAMING_STOPPED:
    case OBS_FRONTEND_EVENT_VIRTUALCAM_STARTED:
    case OBS_FRONTEND_EVENT_VIRTUALCAM_STOPPED:
    case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED:
    case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED:
        QMetaObject::invokeMethod(self, [self]() { self->updateTransportUI(); }, Qt::QueuedConnection);
        break;

    case OBS_FRONTEND_EVENT_SCENE_CHANGED:
    case OBS_FRONTEND_EVENT_SCENE_LIST_CHANGED:
    case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
        QMetaObject::invokeMethod(self, [self]() {
            self->refreshAudioSources();
            self->populateMonitoringDevices();
        }, Qt::QueuedConnection);
        break;

    case OBS_FRONTEND_EVENT_FINISHED_LOADING:
        QMetaObject::invokeMethod(self, [self]() {
            self->refreshAudioSources();
            self->populateMonitoringDevices();
            self->ensureVisibleInMainWindow();
        }, Qt::QueuedConnection);
        break;

    default:
        break;
    }
}
