#include "marshall-code-editor.hpp"
#include <QPainterPath>
#include <QHeaderView>
#include <QMessageBox>
#include <QInputDialog>
#include <cmath>

// ---------------------------------------------------------------------------
// MarshallGatewayKnob Implementation
// ---------------------------------------------------------------------------
MarshallGatewayKnob::MarshallGatewayKnob(const QString &title, int minVal, int maxVal, bool isRed, QWidget *parent)
    : QWidget(parent)
    , m_title(title)
    , m_min(minVal)
    , m_max(maxVal)
    , m_defaultVal(50)
    , m_arcColor(isRed ? QColor(239, 68, 68) : QColor(229, 184, 66))
{
    setFixedSize(76, 96);
    setCursor(Qt::PointingHandCursor);
}

void MarshallGatewayKnob::setValue(int val)
{
    int clamped = std::clamp(val, m_min, m_max);
    if (m_value != clamped) {
        m_value = clamped;
        update();
    }
}

void MarshallGatewayKnob::setTitle(const QString &t)
{
    m_title = t;
    update();
}

void MarshallGatewayKnob::setArcColor(const QColor &color)
{
    m_arcColor = color;
    update();
}

void MarshallGatewayKnob::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const int w = width();
    const int h = height();
    const float cx = w / 2.0f;
    const float cy = 38.0f;
    const float radius = 27.0f;
    const float trackWidth = 5.0f;

    // Outer dark knob faceplate
    QRadialGradient knobGrad(cx, cy, radius + 4);
    knobGrad.setColorAt(0.0, QColor(28, 28, 28));
    knobGrad.setColorAt(0.85, QColor(16, 16, 16));
    knobGrad.setColorAt(1.0, QColor(10, 10, 10));

    p.setBrush(knobGrad);
    p.setPen(QPen(QColor(48, 44, 36), 1.5));
    p.drawEllipse(QPointF(cx, cy), radius + 2, radius + 2);

    // Track arc angles (Marshall Gateway uses standard 270-degree sweep from 135 deg to -45 deg)
    // In Qt drawArc: 16ths of a degree, 0 = 3 o'clock, counterclockwise.
    // 135° in Qt counter-clockwise corresponds to 225° in standard gauge.
    const int startAngle = (225) * 16;
    const int spanAngle = -(270) * 16;

    QRectF arcRect(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    // 1. Inactive background track
    QPen trackPen(QColor(36, 32, 26), trackWidth, Qt::SolidLine, Qt::RoundCap);
    p.setPen(trackPen);
    p.setBrush(Qt::NoBrush);
    p.drawArc(arcRect, startAngle, spanAngle);

    // 2. Illuminated value arc
    float norm = 0.0f;
    if (m_max > m_min) {
        norm = static_cast<float>(m_value - m_min) / static_cast<float>(m_max - m_min);
    }
    norm = std::clamp(norm, 0.0f, 1.0f);

    int activeSpan = static_cast<int>(-(270.0f * norm) * 16.0f);
    if (activeSpan != 0) {
        QPen valPen(m_arcColor, trackWidth, Qt::SolidLine, Qt::RoundCap);
        p.setPen(valPen);
        p.drawArc(arcRect, startAngle, activeSpan);
    }

    // 3. Central Digital Readout (e.g. 6.5 or 10.0)
    p.setPen(QColor(255, 255, 255));
    QFont fontVal("Segoe UI", 10, QFont::Bold);
    p.setFont(fontVal);

    float displayVal = norm * 10.0f;
    QString valStr = QString::number(displayVal, 'f', 1);
    QRectF textRect(cx - 22, cy - 12, 44, 24);
    p.drawText(textRect, Qt::AlignCenter, valStr);

    // 4. Parameter Title label beneath the circular gauge
    QFont fontTitle("Segoe UI", 8, QFont::Bold);
    fontTitle.setLetterSpacing(QFont::AbsoluteSpacing, 0.5);
    p.setFont(fontTitle);
    p.setPen(QColor(212, 175, 55)); // Marshall Gold

    QRectF titleRect(0, h - 20, w, 18);
    p.drawText(titleRect, Qt::AlignCenter, m_title);
}

void MarshallGatewayKnob::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_lastMousePos = event->pos();
    }
}

void MarshallGatewayKnob::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton) {
        int deltaY = m_lastMousePos.y() - event->pos().y();
        m_lastMousePos = event->pos();
        if (deltaY != 0) {
            int range = m_max - m_min;
            int step = (range / 100 > 1) ? (range / 100) : 1;
            setValue(m_value + deltaY * step);
            emit valueChanged(m_value);
        }
    }
}

void MarshallGatewayKnob::wheelEvent(QWheelEvent *event)
{
    int numSteps = event->angleDelta().y() / 120;
    if (numSteps != 0) {
        setValue(m_value + numSteps * 2);
        emit valueChanged(m_value);
    }
    event->accept();
}

void MarshallGatewayKnob::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        setValue(m_defaultVal);
        emit valueChanged(m_value);
    }
}

// ---------------------------------------------------------------------------
// MarshallCodeEditor Implementation
// ---------------------------------------------------------------------------
MarshallCodeEditor *MarshallCodeEditor::s_instance = nullptr;

void MarshallCodeEditor::openGlobalEditor()
{
    QMainWindow *mainWindow = static_cast<QMainWindow *>(obs_frontend_get_main_window());
    QDockWidget *dock = mainWindow ? mainWindow->findChild<QDockWidget *>("obs_marshall_code_dock") : nullptr;
    if (dock) {
        if (dock->isFloating()) {
            if (dock->width() < 700 || dock->height() < 400) {
                if (mainWindow) {
                    dock->setGeometry(mainWindow->x() + 60, mainWindow->y() + 60, 880, 700);
                } else {
                    dock->resize(880, 700);
                }
            }
            if (s_instance) {
                s_instance->setViewMode(MarshallViewMode::Full);
                s_instance->updateDockButtons(true);
            }
        } else {
            if (s_instance) {
                s_instance->updateDockButtons(false);
            }
        }
        dock->setVisible(true);
        dock->show();
        dock->raise();
        dock->activateWindow();
    } else if (s_instance) {
        s_instance->setVisible(true);
        s_instance->show();
        s_instance->raise();
        s_instance->activateWindow();
    }
}

MarshallCodeEditor::MarshallCodeEditor(QWidget *parent)
    : QFrame(parent)
{
    s_instance = this;
    setObjectName("MarshallCodeEditor");
    setWindowTitle("MARSHALL GATEWAY — CODE 50 LIVE RIG & PRESET CONTROLLER");
    setStyleSheet("QFrame#MarshallCodeEditor { background-color: #0F0E0D; color: #E8E2D9; font-family: 'Segoe UI', sans-serif; }");

    initViews();

    auto &ctrl = MarshallCodeController::instance();
    connect(&ctrl, &MarshallCodeController::connectionChanged, this, &MarshallCodeEditor::onConnectionChanged);
    connect(&ctrl, &MarshallCodeController::connectionStatusUpdated, this, &MarshallCodeEditor::onConnectionStatusUpdated);
    connect(&ctrl, &MarshallCodeController::presetChanged, this, [this](int idx, const MarshallCodePreset &p) {
        Q_UNUSED(idx);
        updateUIFromPreset(p);
    });
    connect(&ctrl, &MarshallCodeController::parameterChanged, this, &MarshallCodeEditor::onParameterChanged);

    onConnectionStatusUpdated(ctrl.state(), ctrl.deviceName(), ctrl.statusDetails());
    onPresetSelected(ctrl.currentPresetIndex());

    QTimer::singleShot(200, this, [this]() {
        hookDockWidget();
        QDockWidget *dock = findParentDock();
        if (dock) {
            updateDockButtons(dock->isFloating());
        }
        int h = height();
        if (h > 0) {
            setViewMode(h < 320 ? MarshallViewMode::Compact : MarshallViewMode::Full);
        }
    });
}

MarshallCodeEditor::~MarshallCodeEditor()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

QSize MarshallCodeEditor::sizeHint() const
{
    return (m_viewMode == MarshallViewMode::Compact) ? QSize(800, 180) : QSize(860, 700);
}

QSize MarshallCodeEditor::minimumSizeHint() const
{
    return (m_viewMode == MarshallViewMode::Compact) ? QSize(350, 140) : QSize(600, 400);
}

void MarshallCodeEditor::initViews()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_modeStack = new QStackedWidget(this);
    m_modeStack->setObjectName("MarshallModeStack");

    initCompactUI();
    initFullUI();

    m_modeStack->addWidget(m_compactWidget); // Page 0: Compact (< 320px)
    m_modeStack->addWidget(m_fullWidget);    // Page 1: Full (>= 320px)

    rootLayout->addWidget(m_modeStack);

    m_modeStack->setCurrentIndex(0);
    m_viewMode = MarshallViewMode::Compact;
}

void MarshallCodeEditor::initCompactUI()
{
    m_compactWidget = new QWidget(this);
    m_compactWidget->setObjectName("MarshallCompactDockWidget");
    m_compactWidget->setStyleSheet("background-color: #0F0E0D; color: #E8E2D9;");

    auto *root = new QVBoxLayout(m_compactWidget);
    root->setContentsMargins(6, 4, 6, 4);
    root->setSpacing(4);

    // 1. Top Bar
    auto *topBar = new QFrame(m_compactWidget);
    topBar->setStyleSheet("background-color: #171513; border: 1px solid #3A3222; border-radius: 4px; padding: 2px 6px;");
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(4, 2, 4, 2);
    topLayout->setSpacing(6);

    // Marshall Brand Logo
    auto *lblLogo = new QLabel("Marshall", topBar);
    lblLogo->setStyleSheet("font-family: 'Brush Script MT', 'Palatino', serif; font-size: 22px; font-weight: bold; color: #FFFFFF; font-style: italic;");
    topLayout->addWidget(lblLogo);

    auto *lblCode = new QLabel("CODE 50", topBar);
    lblCode->setStyleSheet("color: #D4AF37; font-weight: 800; font-size: 11px; letter-spacing: 1px;");
    topLayout->addWidget(lblCode);

    // Connection Status Badge
    m_compactStatusBadge = new QLabel("● SEARCHING...", topBar);
    m_compactStatusBadge->setStyleSheet("background-color: #2D251A; color: #FACC15; padding: 2px 6px; border-radius: 3px; font-size: 8px; font-weight: bold; border: 1px solid #8C6D2C;");
    topLayout->addWidget(m_compactStatusBadge);

    // Rescan USB
    m_compactBtnRescan = new QPushButton("⟳ USB", topBar);
    m_compactBtnRescan->setCursor(Qt::PointingHandCursor);
    m_compactBtnRescan->setStyleSheet("background-color: #2D251A; color: #D4AF37; border: 1px solid #8C6D2C; border-radius: 3px; font-size: 8px; font-weight: bold; padding: 2px 6px;");
    m_compactBtnRescan->setToolTip("Rescan Windows MIDI USB ports for Marshall CODE");
    connect(m_compactBtnRescan, &QPushButton::clicked, this, &MarshallCodeEditor::onRescanClicked);
    topLayout->addWidget(m_compactBtnRescan);

    // Preset Selector: < [03: Purple Plexi] >
    m_compactBtnPrev = new QPushButton("◀", topBar);
    m_compactBtnPrev->setFixedSize(22, 22);
    m_compactBtnPrev->setCursor(Qt::PointingHandCursor);
    m_compactBtnPrev->setStyleSheet("background-color: #2A241C; color: #D4AF37; border: 1px solid #66522E; border-radius: 3px; font-weight: bold;");
    connect(m_compactBtnPrev, &QPushButton::clicked, this, &MarshallCodeEditor::onPrevPresetClicked);
    topLayout->addWidget(m_compactBtnPrev);

    m_compactPresetCombo = new QComboBox(topBar);
    m_compactPresetCombo->setMaximumWidth(180);
    m_compactPresetCombo->setStyleSheet(
        "QComboBox { background-color: #0E0C0A; color: #FACC15; border: 1px solid #CA8A04; border-radius: 3px; font-weight: bold; font-size: 10px; padding: 2px 6px; }"
        "QComboBox QAbstractItemView { background-color: #171513; color: #E8E2D9; selection-background-color: #CA8A04; selection-color: #000000; }"
    );
    populateCompactPresetCombo();
    connect(m_compactPresetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MarshallCodeEditor::onPresetSelected);
    topLayout->addWidget(m_compactPresetCombo);

    m_compactBtnNext = new QPushButton("▶", topBar);
    m_compactBtnNext->setFixedSize(22, 22);
    m_compactBtnNext->setCursor(Qt::PointingHandCursor);
    m_compactBtnNext->setStyleSheet("background-color: #2A241C; color: #D4AF37; border: 1px solid #66522E; border-radius: 3px; font-weight: bold;");
    connect(m_compactBtnNext, &QPushButton::clicked, this, &MarshallCodeEditor::onNextPresetClicked);
    topLayout->addWidget(m_compactBtnNext);

    // Quick Store on Amp
    m_compactBtnStore = new QPushButton("💾 SAVE", topBar);
    m_compactBtnStore->setCursor(Qt::PointingHandCursor);
    m_compactBtnStore->setStyleSheet("background-color: #713F12; color: #FEF08A; border: 1px solid #CA8A04; border-radius: 3px; font-size: 8px; font-weight: bold; padding: 2px 6px;");
    m_compactBtnStore->setToolTip("Store active preset permanently into amplifier flash memory");
    connect(m_compactBtnStore, &QPushButton::clicked, this, &MarshallCodeEditor::onStoreOnAmpClicked);
    topLayout->addWidget(m_compactBtnStore);

    // Tuner / Mute Button
    m_compactBtnTunerMute = new QPushButton("🎵 TUNER / MUTE", topBar);
    m_compactBtnTunerMute->setCheckable(true);
    m_compactBtnTunerMute->setCursor(Qt::PointingHandCursor);
    m_compactBtnTunerMute->setStyleSheet(
        "QPushButton { background-color: #1E293B; color: #38BDF8; border: 1px solid #0284C7; border-radius: 3px; font-size: 8px; font-weight: bold; padding: 2px 6px; }"
        "QPushButton:checked { background-color: #991B1B; color: #FEE2E2; border: 1px solid #EF4444; }"
        "QPushButton:hover { border-color: #7DD3FC; }"
    );
    m_compactBtnTunerMute->setToolTip("Toggle Amplifier Tuner Mute");
    connect(m_compactBtnTunerMute, &QPushButton::toggled, this, &MarshallCodeEditor::onTunerMuteToggled);
    topLayout->addWidget(m_compactBtnTunerMute);

    topLayout->addStretch(1);

    // Expand to Gateway Button
    m_compactBtnDockToggle = new QPushButton("⛶ Expandir a Gateway", topBar);
    m_compactBtnDockToggle->setCursor(Qt::PointingHandCursor);
    m_compactBtnDockToggle->setStyleSheet("background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #854D0E, stop:1 #A16207); color: #FEF08A; border: 1px solid #EAB308; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 3px 10px;");
    m_compactBtnDockToggle->setToolTip("Undock and expand to full Marshall Gateway Live Rig app");
    connect(m_compactBtnDockToggle, &QPushButton::clicked, this, &MarshallCodeEditor::toggleDockFloating);
    topLayout->addWidget(m_compactBtnDockToggle);

    root->addWidget(topBar);

    // 2. Essential Knobs Section (Horizontal line)
    auto *knobsScroll = new QScrollArea(m_compactWidget);
    knobsScroll->setWidgetResizable(true);
    knobsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    knobsScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    knobsScroll->setStyleSheet("background: transparent; border: none;");

    auto *knobsContainer = new QWidget(knobsScroll);
    knobsContainer->setStyleSheet("background: transparent;");
    auto *knobsLayout = new QHBoxLayout(knobsContainer);
    knobsLayout->setContentsMargins(8, 2, 8, 2);
    knobsLayout->setSpacing(14);
    knobsLayout->setAlignment(Qt::AlignCenter);

    m_compactKnobGate = new MarshallGatewayKnob("GATE", 0, 100, false, knobsContainer);
    m_compactKnobGain = new MarshallGatewayKnob("GAIN", 0, 100, false, knobsContainer);
    m_compactKnobBass = new MarshallGatewayKnob("BASS", 0, 100, false, knobsContainer);
    m_compactKnobMid = new MarshallGatewayKnob("MIDDLE", 0, 100, false, knobsContainer);
    m_compactKnobTreble = new MarshallGatewayKnob("TREBLE", 0, 100, false, knobsContainer);
    m_compactKnobVol = new MarshallGatewayKnob("VOLUME", 0, 100, false, knobsContainer);
    m_compactKnobMaster = new MarshallGatewayKnob("MASTER", 0, 127, true, knobsContainer);

    connect(m_compactKnobGate, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobGateChanged);
    connect(m_compactKnobGain, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobGainChanged);
    connect(m_compactKnobBass, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobBassChanged);
    connect(m_compactKnobMid, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobMidChanged);
    connect(m_compactKnobTreble, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobTrebleChanged);
    connect(m_compactKnobVol, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobVolChanged);
    connect(m_compactKnobMaster, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onMasterVolumeChanged);

    knobsLayout->addWidget(m_compactKnobGate);
    knobsLayout->addWidget(m_compactKnobGain);
    knobsLayout->addWidget(m_compactKnobBass);
    knobsLayout->addWidget(m_compactKnobMid);
    knobsLayout->addWidget(m_compactKnobTreble);
    knobsLayout->addWidget(m_compactKnobVol);
    knobsLayout->addWidget(m_compactKnobMaster);

    knobsScroll->setWidget(knobsContainer);
    root->addWidget(knobsScroll, 1);
}

void MarshallCodeEditor::initFullUI()
{
    m_fullWidget = new QWidget(this);
    m_fullWidget->setObjectName("MarshallFullWidget");

    auto *rootLayout = new QVBoxLayout(m_fullWidget);
    rootLayout->setContentsMargins(12, 10, 12, 10);
    rootLayout->setSpacing(8);

    // -----------------------------------------------------------------------
    // 1. Marshall Gateway Top Header (Brand + Connection Status)
    // -----------------------------------------------------------------------
    auto *headerFrame = new QFrame(this);
    headerFrame->setStyleSheet(
        "background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #1A1713, stop:0.5 #2A241C, stop:1 #1A1713); "
        "border: 2px solid #C5A059; border-radius: 6px; padding: 4px;"
    );
    auto *headerLayout = new QVBoxLayout(headerFrame);
    headerLayout->setContentsMargins(8, 4, 8, 4);
    headerLayout->setSpacing(2);

    auto *headerTopRow = new QHBoxLayout();
    auto *brandLogo = new QLabel("Marshall", this);
    brandLogo->setStyleSheet("font-family: 'Brush Script MT', 'Palatino', serif; font-size: 30px; font-weight: bold; color: #FFFFFF; font-style: italic;");
    headerTopRow->addWidget(brandLogo);

    auto *titleLayout = new QVBoxLayout();
    titleLayout->setSpacing(0);
    auto *lblTitle = new QLabel("CODE 50 GATEWAY CONTROLLER", this);
    lblTitle->setStyleSheet("color: #D4AF37; font-size: 13px; font-weight: 800; letter-spacing: 1px;");
    auto *lblSub = new QLabel("USB MIDI DIRECT RIG INTERFACE & CLOUD PATCH BROWSER", this);
    lblSub->setStyleSheet("color: #8C7853; font-size: 8px; font-weight: 700;");
    titleLayout->addWidget(lblTitle);
    titleLayout->addWidget(lblSub);
    headerTopRow->addLayout(titleLayout);

    headerTopRow->addStretch();

    // Master Volume in header
    auto *volBox = new QHBoxLayout();
    volBox->setSpacing(4);
    auto *lblMaster = new QLabel("MASTER:", this);
    lblMaster->setStyleSheet("color: #D4AF37; font-size: 8px; font-weight: bold;");
    m_sliderMasterVol = new QSlider(Qt::Horizontal, this);
    m_sliderMasterVol->setRange(0, 127);
    m_sliderMasterVol->setValue(100);
    m_sliderMasterVol->setFixedWidth(64);
    m_sliderMasterVol->setStyleSheet("QSlider::groove:horizontal { height: 4px; background: #262016; border-radius: 2px; } QSlider::handle:horizontal { background: #E5B842; width: 10px; margin: -3px 0; border-radius: 5px; }");
    connect(m_sliderMasterVol, &QSlider::valueChanged, this, &MarshallCodeEditor::onMasterVolumeChanged);
    volBox->addWidget(lblMaster);
    volBox->addWidget(m_sliderMasterVol);
    headerTopRow->addLayout(volBox);

    // Quick Tuner button in header
    m_btnHeaderTuner = new QPushButton("🎵 TUNER", this);
    m_btnHeaderTuner->setCursor(Qt::PointingHandCursor);
    m_btnHeaderTuner->setStyleSheet("background-color: #1E293B; color: #38BDF8; border: 1px solid #0284C7; border-radius: 3px; font-size: 8px; font-weight: bold; padding: 3px 6px;");
    connect(m_btnHeaderTuner, &QPushButton::clicked, this, [this]() { switchView(6); });
    headerTopRow->addWidget(m_btnHeaderTuner);

    m_statusBadge = new QLabel("● SEARCHING...", this);
    m_statusBadge->setStyleSheet("padding: 3px 8px; border-radius: 4px; font-size: 9px; font-weight: bold;");
    headerTopRow->addWidget(m_statusBadge);

    m_btnRescan = new QPushButton("RESCAN USB", this);
    m_btnRescan->setCursor(Qt::PointingHandCursor);
    m_btnRescan->setStyleSheet("background-color: #2D251A; color: #D4AF37; border: 1px solid #8C6D2C; border-radius: 3px; font-size: 9px; font-weight: bold; padding: 3px 8px;");
    connect(m_btnRescan, &QPushButton::clicked, this, &MarshallCodeEditor::onRescanClicked);
    headerTopRow->addWidget(m_btnRescan);

    m_btnFullDockToggle = new QPushButton("🗗 Minimizar a Barra", m_fullWidget);
    m_btnFullDockToggle->setCursor(Qt::PointingHandCursor);
    m_btnFullDockToggle->setStyleSheet("background-color: #2D251A; color: #D4AF37; border: 1px solid #8C6D2C; border-radius: 3px; font-size: 9px; font-weight: bold; padding: 3px 8px;");
    m_btnFullDockToggle->setToolTip("Dock back to OBS bottom tray");
    connect(m_btnFullDockToggle, &QPushButton::clicked, this, &MarshallCodeEditor::toggleDockFloating);
    headerTopRow->addWidget(m_btnFullDockToggle);

    headerLayout->addLayout(headerTopRow);

    m_statusDetailsLabel = new QLabel(this);
    m_statusDetailsLabel->setStyleSheet("color: #94A3B8; font-size: 8px;");
    headerLayout->addWidget(m_statusDetailsLabel);

    rootLayout->addWidget(headerFrame);

    // -----------------------------------------------------------------------
    // 2. Preset Navigation Card (Marshall Gateway Style: Slot + Name + Actions)
    // -----------------------------------------------------------------------
    auto *presetFrame = new QFrame(this);
    presetFrame->setStyleSheet("background-color: #171513; border: 1px solid #3A3222; border-radius: 5px; padding: 4px;");
    auto *presetLayout = new QHBoxLayout(presetFrame);
    presetLayout->setContentsMargins(6, 4, 6, 4);
    presetLayout->setSpacing(8);

    m_btnPrevPreset = new QPushButton("◀", this);
    m_btnPrevPreset->setFixedSize(28, 28);
    m_btnPrevPreset->setCursor(Qt::PointingHandCursor);
    m_btnPrevPreset->setStyleSheet("background-color: #2A241C; color: #D4AF37; border: 1px solid #66522E; border-radius: 3px; font-weight: bold;");
    connect(m_btnPrevPreset, &QPushButton::clicked, this, &MarshallCodeEditor::onPrevPresetClicked);
    presetLayout->addWidget(m_btnPrevPreset);

    m_lblPresetSlot = new QLabel("00", this);
    m_lblPresetSlot->setStyleSheet("background-color: #0E0C0A; color: #FACC15; border: 1px solid #CA8A04; border-radius: 3px; font-family: monospace; font-size: 16px; font-weight: 900; padding: 2px 8px;");
    presetLayout->addWidget(m_lblPresetSlot);

    m_btnNextPreset = new QPushButton("▶", this);
    m_btnNextPreset->setFixedSize(28, 28);
    m_btnNextPreset->setCursor(Qt::PointingHandCursor);
    m_btnNextPreset->setStyleSheet("background-color: #2A241C; color: #D4AF37; border: 1px solid #66522E; border-radius: 3px; font-weight: bold;");
    connect(m_btnNextPreset, &QPushButton::clicked, this, &MarshallCodeEditor::onNextPresetClicked);
    presetLayout->addWidget(m_btnNextPreset);

    auto *presetNameLayout = new QVBoxLayout();
    presetNameLayout->setSpacing(0);
    m_lblPresetName = new QLabel("JTM Chill", this);
    m_lblPresetName->setStyleSheet("color: #FFFFFF; font-size: 13px; font-weight: bold;");
    m_lblPresetSub = new QLabel("JTM45 2245 (Clean) | 1960 4x12 | Classic Marshall 100W", this);
    m_lblPresetSub->setStyleSheet("color: #A38B67; font-size: 9px; font-weight: 600;");
    presetNameLayout->addWidget(m_lblPresetName);
    presetNameLayout->addWidget(m_lblPresetSub);
    presetLayout->addLayout(presetNameLayout, 1);

    auto *btnBrowsePresets = new QPushButton("📚 BUSCADOR", this);
    btnBrowsePresets->setCursor(Qt::PointingHandCursor);
    btnBrowsePresets->setStyleSheet("background-color: #2D251A; color: #E5B842; border: 1px solid #8C6D2C; border-radius: 3px; font-size: 9px; font-weight: bold; padding: 5px 8px;");
    connect(btnBrowsePresets, &QPushButton::clicked, this, [this]() { switchView(5); });
    presetLayout->addWidget(btnBrowsePresets);

    m_btnStoreOnAmp = new QPushButton("💾 GUARDAR EN AMP", this);
    m_btnStoreOnAmp->setCursor(Qt::PointingHandCursor);
    m_btnStoreOnAmp->setStyleSheet("background-color: #713F12; color: #FEF08A; border: 1px solid #CA8A04; border-radius: 3px; font-size: 9px; font-weight: bold; padding: 5px 10px;");
    connect(m_btnStoreOnAmp, &QPushButton::clicked, this, &MarshallCodeEditor::onStoreOnAmpClicked);
    presetLayout->addWidget(m_btnStoreOnAmp);

    rootLayout->addWidget(presetFrame);

    // -----------------------------------------------------------------------
    // 3. Rig Strip: Complete 7-Block Signal Chain (Marshall Gateway Architecture)
    // [PRE-FX] -> [AMP] -> [MOD] -> [DELAY] -> [REVERB] -> [POWER AMP] -> [CAB]
    // -----------------------------------------------------------------------
    auto *rigFrame = new QFrame(this);
    rigFrame->setStyleSheet("background-color: #12100E; border: 1px solid #2B2317; border-radius: 4px; padding: 2px;");
    auto *rigLayout = new QHBoxLayout(rigFrame);
    rigLayout->setContentsMargins(4, 3, 4, 3);
    rigLayout->setSpacing(4);

    auto createRigCard = [this](const QString &typeTitle, const QString &defaultModel, int targetView, QLabel *&outModelLabel, QPushButton *&outPowerBtn) -> QFrame * {
        auto *card = new QFrame(this);
        card->setStyleSheet("QFrame { background-color: #1B1813; border: 1px solid #382E1E; border-radius: 3px; } QFrame:hover { border-color: #C5A059; background-color: #231E18; }");
        auto *cardL = new QVBoxLayout(card);
        cardL->setContentsMargins(4, 2, 4, 2);
        cardL->setSpacing(1);

        auto *topRow = new QHBoxLayout();
        auto *btnTitle = new QPushButton(typeTitle, card);
        btnTitle->setCursor(Qt::PointingHandCursor);
        btnTitle->setStyleSheet("background: transparent; border: none; color: #D4AF37; font-size: 8px; font-weight: 800; text-align: left; padding: 0;");
        connect(btnTitle, &QPushButton::clicked, this, [this, targetView]() { switchView(targetView); });
        topRow->addWidget(btnTitle);
        topRow->addStretch();

        outPowerBtn = new QPushButton("ON", card);
        outPowerBtn->setCheckable(true);
        outPowerBtn->setChecked(true);
        outPowerBtn->setFixedSize(26, 14);
        outPowerBtn->setCursor(Qt::PointingHandCursor);
        outPowerBtn->setStyleSheet(
            "QPushButton { background-color: #332612; color: #736248; border: 1px solid #4D3C20; border-radius: 2px; font-size: 7px; font-weight: bold; } "
            "QPushButton:checked { background-color: #15803D; color: #FFFFFF; border-color: #22C55E; }"
        );
        topRow->addWidget(outPowerBtn);
        cardL->addLayout(topRow);

        outModelLabel = new QLabel(defaultModel, card);
        outModelLabel->setStyleSheet("color: #FFFFFF; font-size: 9px; font-weight: bold;");
        outModelLabel->setAlignment(Qt::AlignCenter);
        cardL->addWidget(outModelLabel);

        return card;
    };

    rigLayout->addWidget(createRigCard("PRE-FX", "COMP", 1, m_lblRigPreFxModel, m_btnRigPreFxPower), 1);
    rigLayout->addWidget(createRigCard("PRE-AMP", "JTM45", 0, m_lblRigPreAmpModel, m_btnRigPreAmpPower), 1);
    rigLayout->addWidget(createRigCard("MOD", "CHORUS", 2, m_lblRigModModel, m_btnRigModPower), 1);
    rigLayout->addWidget(createRigCard("DELAY", "STUDIO", 3, m_lblRigDelayModel, m_btnRigDelayPower), 1);
    rigLayout->addWidget(createRigCard("REVERB", "ROOM", 4, m_lblRigRevModel, m_btnRigRevPower), 1);
    rigLayout->addWidget(createRigCard("PWR AMP", "100W", 0, m_lblRigPowerAmpModel, m_btnRigPowerAmpPower), 1);
    rigLayout->addWidget(createRigCard("CABINET", "1960", 0, m_lblRigCabModel, m_btnRigCabPower), 1);

    connect(m_btnRigPreFxPower, &QPushButton::toggled, this, &MarshallCodeEditor::onPreFxToggled);
    connect(m_btnRigPreAmpPower, &QPushButton::toggled, this, &MarshallCodeEditor::onPreAmpToggled);
    connect(m_btnRigModPower, &QPushButton::toggled, this, &MarshallCodeEditor::onModToggled);
    connect(m_btnRigDelayPower, &QPushButton::toggled, this, &MarshallCodeEditor::onDelayToggled);
    connect(m_btnRigRevPower, &QPushButton::toggled, this, &MarshallCodeEditor::onReverbToggled);
    connect(m_btnRigPowerAmpPower, &QPushButton::toggled, this, &MarshallCodeEditor::onPowerAmpToggled);
    connect(m_btnRigCabPower, &QPushButton::toggled, this, &MarshallCodeEditor::onCabToggled);

    rootLayout->addWidget(rigFrame);

    // -----------------------------------------------------------------------
    // 4. Central Stacked Workspace Views
    // -----------------------------------------------------------------------
    m_viewStack = new QStackedWidget(this);
    m_viewStack->setStyleSheet("background-color: #141210; border-radius: 5px;");

    // =======================================================================
    // VIEW 0: PRE-AMP & 6 MAIN GAUGES (Shot_4)
    // =======================================================================
    auto *view0 = new QWidget(this);
    auto *v0Layout = new QVBoxLayout(view0);
    v0Layout->setContentsMargins(10, 8, 10, 8);
    v0Layout->setSpacing(6);

    auto *preAmpSelectRow = new QHBoxLayout();
    auto *lblSelectPre = new QLabel("PRE-AMP MODEL:", this);
    lblSelectPre->setStyleSheet("color: #D4AF37; font-size: 9px; font-weight: bold;");
    preAmpSelectRow->addWidget(lblSelectPre);

    m_comboPreAmpModel = new QComboBox(this);
    m_comboPreAmpModel->addItems({
        "JTM45 2245 (Clean)", "Bluesbreaker 1962 (Clean)", "Plexi 1959 (Clean)",
        "JCM800 2203 (Lead)", "50s British (Clean)", "Silver Jubilee (Clean)",
        "CL DSL (Clean)", "JVM Clean", "Acoustic Simulator",
        "Clean American", "Crunch American", "50s British (OD)",
        "Silver Jubilee (Lead)", "DSL OD (Lead)", "American OD", "JVM OD (OD1)"
    });
    m_comboPreAmpModel->setStyleSheet("background-color: #0E0C0A; color: #FFFFFF; border: 1px solid #5C4620; border-radius: 3px; padding: 3px; font-weight: bold; font-size: 9px;");
    connect(m_comboPreAmpModel, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MarshallCodeEditor::onAmpModelChanged);
    preAmpSelectRow->addWidget(m_comboPreAmpModel, 1);
    preAmpSelectRow->addStretch();
    v0Layout->addLayout(preAmpSelectRow);

    // Row 1 of Knobs: GATE, GAIN, VOLUME, PRESENCE
    auto *knobsRow1 = new QHBoxLayout();
    knobsRow1->setSpacing(12);
    m_knobGate = new MarshallGatewayKnob("GATE", 0, 100, false, this);
    m_knobGain = new MarshallGatewayKnob("GAIN", 0, 100, false, this);
    m_knobVol = new MarshallGatewayKnob("VOLUME", 0, 100, false, this);
    m_knobPres = new MarshallGatewayKnob("PRESENCE", 0, 100, false, this);

    connect(m_knobGate, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobGateChanged);
    connect(m_knobGain, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobGainChanged);
    connect(m_knobVol, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobVolChanged);
    connect(m_knobPres, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobPresChanged);

    knobsRow1->addStretch();
    knobsRow1->addWidget(m_knobGate);
    knobsRow1->addWidget(m_knobGain);
    knobsRow1->addWidget(m_knobVol);
    knobsRow1->addWidget(m_knobPres);
    knobsRow1->addStretch();
    v0Layout->addLayout(knobsRow1);

    // Row 2 of Knobs: BASS, MIDDLE, TREBLE, RESONANCE
    auto *knobsRow2 = new QHBoxLayout();
    knobsRow2->setSpacing(12);
    m_knobBass = new MarshallGatewayKnob("BASS", 0, 100, false, this);
    m_knobMid = new MarshallGatewayKnob("MIDDLE", 0, 100, false, this);
    m_knobTreble = new MarshallGatewayKnob("TREBLE", 0, 100, false, this);
    m_knobRes = new MarshallGatewayKnob("RESONANCE", 0, 100, false, this);

    connect(m_knobBass, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobBassChanged);
    connect(m_knobMid, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobMidChanged);
    connect(m_knobTreble, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobTrebleChanged);
    connect(m_knobRes, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobResChanged);

    knobsRow2->addStretch();
    knobsRow2->addWidget(m_knobBass);
    knobsRow2->addWidget(m_knobMid);
    knobsRow2->addWidget(m_knobTreble);
    knobsRow2->addWidget(m_knobRes);
    knobsRow2->addStretch();
    v0Layout->addLayout(knobsRow2);

    m_viewStack->addWidget(view0);

    // =======================================================================
    // VIEW 1: PRE-FX (PEDALS) (Shot_5)
    // =======================================================================
    auto *view1 = new QWidget(this);
    auto *v1Layout = new QVBoxLayout(view1);
    v1Layout->setContentsMargins(10, 8, 10, 8);
    v1Layout->setSpacing(6);

    auto *preFxHeader = new QFrame(this);
    preFxHeader->setStyleSheet("background-color: #DC2626; border-radius: 4px; padding: 4px;");
    auto *preFxHeaderL = new QHBoxLayout(preFxHeader);
    preFxHeaderL->setContentsMargins(8, 4, 8, 4);

    auto *preFxTitleBox = new QVBoxLayout();
    m_lblPreFxTitle = new QLabel("Compressor", this);
    m_lblPreFxTitle->setStyleSheet("color: #FFFFFF; font-size: 13px; font-weight: 900;");
    m_lblPreFxSub = new QLabel("Compresses the peaks of your signal", this);
    m_lblPreFxSub->setStyleSheet("color: #FEE2E2; font-size: 8px; font-weight: 600;");
    preFxTitleBox->addWidget(m_lblPreFxTitle);
    preFxTitleBox->addWidget(m_lblPreFxSub);
    preFxHeaderL->addLayout(preFxTitleBox, 1);

    m_comboPreFxModel = new QComboBox(this);
    m_comboPreFxModel->addItems({"Compressor", "Distortion / Guv'nor", "Auto Wah", "Pitch Shifter"});
    m_comboPreFxModel->setStyleSheet("background-color: #7F1D1D; color: #FFFFFF; border: 1px solid #B91C1C; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 3px;");
    connect(m_comboPreFxModel, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MarshallCodeEditor::onPreFxModelChanged);
    preFxHeaderL->addWidget(m_comboPreFxModel);

    m_btnPreFxPower = new QPushButton("BYPASS", this);
    m_btnPreFxPower->setCheckable(true);
    m_btnPreFxPower->setFixedSize(56, 22);
    m_btnPreFxPower->setCursor(Qt::PointingHandCursor);
    m_btnPreFxPower->setStyleSheet(
        "QPushButton { background-color: #450A0A; color: #FCA5A5; border: 1px solid #991B1B; border-radius: 3px; font-size: 8px; font-weight: bold; } "
        "QPushButton:checked { background-color: #15803D; color: #FFFFFF; border-color: #22C55E; }"
    );
    connect(m_btnPreFxPower, &QPushButton::toggled, this, &MarshallCodeEditor::onPreFxToggled);
    preFxHeaderL->addWidget(m_btnPreFxPower);
    v1Layout->addWidget(preFxHeader);

    auto *preFxKnobsRow = new QHBoxLayout();
    preFxKnobsRow->setSpacing(16);
    m_knobPreFxP1 = new MarshallGatewayKnob("TONE", 0, 100, true, this);
    m_knobPreFxP2 = new MarshallGatewayKnob("RATIO", 0, 100, true, this);
    m_knobPreFxP3 = new MarshallGatewayKnob("COMP", 0, 100, true, this);
    m_knobPreFxP4 = new MarshallGatewayKnob("LEVEL", 0, 100, true, this);

    connect(m_knobPreFxP1, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobPreFxP1Changed);
    connect(m_knobPreFxP2, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobPreFxP2Changed);
    connect(m_knobPreFxP3, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobPreFxP3Changed);
    connect(m_knobPreFxP4, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobPreFxP4Changed);

    preFxKnobsRow->addStretch();
    preFxKnobsRow->addWidget(m_knobPreFxP1);
    preFxKnobsRow->addWidget(m_knobPreFxP2);
    preFxKnobsRow->addWidget(m_knobPreFxP3);
    preFxKnobsRow->addWidget(m_knobPreFxP4);
    preFxKnobsRow->addStretch();
    v1Layout->addLayout(preFxKnobsRow);
    v1Layout->addStretch();

    m_viewStack->addWidget(view1);

    // =======================================================================
    // VIEW 2: MODULATION
    // =======================================================================
    auto *view2 = new QWidget(this);
    auto *v2Layout = new QVBoxLayout(view2);
    v2Layout->setContentsMargins(10, 8, 10, 8);
    v2Layout->setSpacing(6);

    auto *modHeader = new QFrame(this);
    modHeader->setStyleSheet("background-color: #B91C1C; border-radius: 4px; padding: 4px;");
    auto *modHeaderL = new QHBoxLayout(modHeader);
    modHeaderL->setContentsMargins(8, 4, 8, 4);

    auto *modTitleBox = new QVBoxLayout();
    m_lblModTitle = new QLabel("Chorus", this);
    m_lblModTitle->setStyleSheet("color: #FFFFFF; font-size: 13px; font-weight: 900;");
    m_lblModSub = new QLabel("Lush stereo ensemble modulation", this);
    m_lblModSub->setStyleSheet("color: #FEE2E2; font-size: 8px; font-weight: 600;");
    modTitleBox->addWidget(m_lblModTitle);
    modTitleBox->addWidget(m_lblModSub);
    modHeaderL->addLayout(modTitleBox, 1);

    m_comboModModel = new QComboBox(this);
    m_comboModModel->addItems({"Chorus", "Flanger", "Phaser", "Tremolo"});
    m_comboModModel->setStyleSheet("background-color: #7F1D1D; color: #FFFFFF; border: 1px solid #B91C1C; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 3px;");
    connect(m_comboModModel, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MarshallCodeEditor::onModModelChanged);
    modHeaderL->addWidget(m_comboModModel);

    m_btnModPower = new QPushButton("BYPASS", this);
    m_btnModPower->setCheckable(true);
    m_btnModPower->setFixedSize(56, 22);
    m_btnModPower->setCursor(Qt::PointingHandCursor);
    m_btnModPower->setStyleSheet(
        "QPushButton { background-color: #450A0A; color: #FCA5A5; border: 1px solid #991B1B; border-radius: 3px; font-size: 8px; font-weight: bold; } "
        "QPushButton:checked { background-color: #15803D; color: #FFFFFF; border-color: #22C55E; }"
    );
    connect(m_btnModPower, &QPushButton::toggled, this, &MarshallCodeEditor::onModToggled);
    modHeaderL->addWidget(m_btnModPower);
    v2Layout->addWidget(modHeader);

    auto *modKnobsRow = new QHBoxLayout();
    modKnobsRow->setSpacing(16);
    m_knobModSpeed = new MarshallGatewayKnob("SPEED", 0, 100, true, this);
    m_knobModDepth = new MarshallGatewayKnob("DEPTH", 0, 100, true, this);
    m_knobModTone = new MarshallGatewayKnob("TONE", 0, 100, true, this);
    m_knobModRegen = new MarshallGatewayKnob("REGEN", 0, 100, true, this);

    connect(m_knobModSpeed, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobModSpeedChanged);
    connect(m_knobModDepth, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobModDepthChanged);
    connect(m_knobModTone, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobModToneChanged);
    connect(m_knobModRegen, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobModRegenChanged);

    modKnobsRow->addStretch();
    modKnobsRow->addWidget(m_knobModSpeed);
    modKnobsRow->addWidget(m_knobModDepth);
    modKnobsRow->addWidget(m_knobModTone);
    modKnobsRow->addWidget(m_knobModRegen);
    modKnobsRow->addStretch();
    v2Layout->addLayout(modKnobsRow);
    v2Layout->addStretch();

    m_viewStack->addWidget(view2);

    // =======================================================================
    // VIEW 3: DELAY
    // =======================================================================
    auto *view3 = new QWidget(this);
    auto *v3Layout = new QVBoxLayout(view3);
    v3Layout->setContentsMargins(10, 8, 10, 8);
    v3Layout->setSpacing(6);

    auto *delHeader = new QFrame(this);
    delHeader->setStyleSheet("background-color: #991B1B; border-radius: 4px; padding: 4px;");
    auto *delHeaderL = new QHBoxLayout(delHeader);
    delHeaderL->setContentsMargins(8, 4, 8, 4);

    auto *delTitleBox = new QVBoxLayout();
    m_lblDelayTitle = new QLabel("Studio Delay", this);
    m_lblDelayTitle->setStyleSheet("color: #FFFFFF; font-size: 13px; font-weight: 900;");
    m_lblDelaySub = new QLabel("Crystal clear digital delay repeats", this);
    m_lblDelaySub->setStyleSheet("color: #FEE2E2; font-size: 8px; font-weight: 600;");
    delTitleBox->addWidget(m_lblDelayTitle);
    delTitleBox->addWidget(m_lblDelaySub);
    delHeaderL->addLayout(delTitleBox, 1);

    m_comboDelayModel = new QComboBox(this);
    m_comboDelayModel->addItems({"Studio Delay", "Vintage Delay", "Multi-Tap", "Reverse"});
    m_comboDelayModel->setStyleSheet("background-color: #7F1D1D; color: #FFFFFF; border: 1px solid #B91C1C; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 3px;");
    connect(m_comboDelayModel, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MarshallCodeEditor::onDelayModelChanged);
    delHeaderL->addWidget(m_comboDelayModel);

    m_btnTapTempo = new QPushButton("TAP TEMPO", this);
    m_btnTapTempo->setCursor(Qt::PointingHandCursor);
    m_btnTapTempo->setStyleSheet("background-color: #B45309; color: #FEF08A; border: 1px solid #F59E0B; border-radius: 3px; font-size: 8px; font-weight: bold; padding: 3px 8px;");
    connect(m_btnTapTempo, &QPushButton::clicked, this, &MarshallCodeEditor::onTapTempoClicked);
    delHeaderL->addWidget(m_btnTapTempo);

    m_btnDelayPower = new QPushButton("BYPASS", this);
    m_btnDelayPower->setCheckable(true);
    m_btnDelayPower->setFixedSize(56, 22);
    m_btnDelayPower->setCursor(Qt::PointingHandCursor);
    m_btnDelayPower->setStyleSheet(
        "QPushButton { background-color: #450A0A; color: #FCA5A5; border: 1px solid #991B1B; border-radius: 3px; font-size: 8px; font-weight: bold; } "
        "QPushButton:checked { background-color: #15803D; color: #FFFFFF; border-color: #22C55E; }"
    );
    connect(m_btnDelayPower, &QPushButton::toggled, this, &MarshallCodeEditor::onDelayToggled);
    delHeaderL->addWidget(m_btnDelayPower);
    v3Layout->addWidget(delHeader);

    auto *delKnobsRow = new QHBoxLayout();
    delKnobsRow->setSpacing(16);
    m_knobDelayTime = new MarshallGatewayKnob("TIME", 0, 100, true, this);
    m_knobDelayFeedback = new MarshallGatewayKnob("FEEDBACK", 0, 100, true, this);
    m_knobDelayFreq = new MarshallGatewayKnob("FREQ", 0, 100, true, this);
    m_knobDelayLevel = new MarshallGatewayKnob("LEVEL", 0, 100, true, this);

    connect(m_knobDelayTime, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobDelayTimeChanged);
    connect(m_knobDelayFeedback, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobDelayFeedbackChanged);
    connect(m_knobDelayFreq, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobDelayFreqChanged);
    connect(m_knobDelayLevel, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobDelayLevelChanged);

    delKnobsRow->addStretch();
    delKnobsRow->addWidget(m_knobDelayTime);
    delKnobsRow->addWidget(m_knobDelayFeedback);
    delKnobsRow->addWidget(m_knobDelayFreq);
    delKnobsRow->addWidget(m_knobDelayLevel);
    delKnobsRow->addStretch();
    v3Layout->addLayout(delKnobsRow);
    v3Layout->addStretch();

    m_viewStack->addWidget(view3);

    // =======================================================================
    // VIEW 4: REVERB
    // =======================================================================
    auto *view4 = new QWidget(this);
    auto *v4Layout = new QVBoxLayout(view4);
    v4Layout->setContentsMargins(10, 8, 10, 8);
    v4Layout->setSpacing(6);

    auto *revHeader = new QFrame(this);
    revHeader->setStyleSheet("background-color: #7F1D1D; border-radius: 4px; padding: 4px;");
    auto *revHeaderL = new QHBoxLayout(revHeader);
    revHeaderL->setContentsMargins(8, 4, 8, 4);

    auto *revTitleBox = new QVBoxLayout();
    m_lblRevTitle = new QLabel("Room Reverb", this);
    m_lblRevTitle->setStyleSheet("color: #FFFFFF; font-size: 13px; font-weight: 900;");
    m_lblRevSub = new QLabel("Natural room acoustic ambience", this);
    m_lblRevSub->setStyleSheet("color: #FEE2E2; font-size: 8px; font-weight: 600;");
    revTitleBox->addWidget(m_lblRevTitle);
    revTitleBox->addWidget(m_lblRevSub);
    revHeaderL->addLayout(revTitleBox, 1);

    m_comboRevModel = new QComboBox(this);
    m_comboRevModel->addItems({"Room", "Hall", "Spring", "Plate", "Stadium"});
    m_comboRevModel->setStyleSheet("background-color: #450A0A; color: #FFFFFF; border: 1px solid #7F1D1D; border-radius: 3px; font-weight: bold; font-size: 9px; padding: 3px;");
    connect(m_comboRevModel, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MarshallCodeEditor::onReverbModelChanged);
    revHeaderL->addWidget(m_comboRevModel);

    m_btnRevPower = new QPushButton("BYPASS", this);
    m_btnRevPower->setCheckable(true);
    m_btnRevPower->setFixedSize(56, 22);
    m_btnRevPower->setCursor(Qt::PointingHandCursor);
    m_btnRevPower->setStyleSheet(
        "QPushButton { background-color: #450A0A; color: #FCA5A5; border: 1px solid #991B1B; border-radius: 3px; font-size: 8px; font-weight: bold; } "
        "QPushButton:checked { background-color: #15803D; color: #FFFFFF; border-color: #22C55E; }"
    );
    connect(m_btnRevPower, &QPushButton::toggled, this, &MarshallCodeEditor::onReverbToggled);
    revHeaderL->addWidget(m_btnRevPower);
    v4Layout->addWidget(revHeader);

    auto *revKnobsRow = new QHBoxLayout();
    revKnobsRow->setSpacing(16);
    m_knobRevDecay = new MarshallGatewayKnob("DECAY", 0, 100, true, this);
    m_knobRevPreDelay = new MarshallGatewayKnob("PRE-DEL", 0, 100, true, this);
    m_knobRevTone = new MarshallGatewayKnob("TONE", 0, 100, true, this);
    m_knobRevLevel = new MarshallGatewayKnob("LEVEL", 0, 100, true, this);

    connect(m_knobRevDecay, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobRevDecayChanged);
    connect(m_knobRevPreDelay, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobRevPreDelayChanged);
    connect(m_knobRevTone, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobRevToneChanged);
    connect(m_knobRevLevel, &MarshallGatewayKnob::valueChanged, this, &MarshallCodeEditor::onKnobRevLevelChanged);

    revKnobsRow->addStretch();
    revKnobsRow->addWidget(m_knobRevDecay);
    revKnobsRow->addWidget(m_knobRevPreDelay);
    revKnobsRow->addWidget(m_knobRevTone);
    revKnobsRow->addWidget(m_knobRevLevel);
    revKnobsRow->addStretch();
    v4Layout->addLayout(revKnobsRow);
    v4Layout->addStretch();

    m_viewStack->addWidget(view4);

    // =======================================================================
    // VIEW 5: PRESET LIBRARY & MARSHALL CLOUD (Shot_8 & Shot_9)
    // =======================================================================
    auto *view5 = new QWidget(this);
    auto *v5Layout = new QVBoxLayout(view5);
    v5Layout->setContentsMargins(10, 8, 10, 8);
    v5Layout->setSpacing(6);

    // Search Box
    auto *searchRow = new QHBoxLayout();
    auto *lblMag = new QLabel("🔍", this);
    lblMag->setStyleSheet("font-size: 14px;");
    searchRow->addWidget(lblMag);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText("Buscar patches por nombre, artista o banda (ej. Casiopea, AC/DC, Hendrix, Satriani, Metal)...");
    m_searchEdit->setStyleSheet("background-color: #0E0C0A; color: #FFFFFF; border: 1px solid #CA8A04; border-radius: 4px; padding: 5px 8px; font-size: 10px; font-weight: bold;");
    connect(m_searchEdit, &QLineEdit::textChanged, this, &MarshallCodeEditor::onSearchFilterChanged);
    searchRow->addWidget(m_searchEdit, 1);
    v5Layout->addLayout(searchRow);

    // Sub-Tabs for Library: [ Marshall CODE 00-99 ] | [ Comunidad (3,202 Patches) ] | [ Web Downloader ]
    auto *subTabsRow = new QHBoxLayout();
    subTabsRow->setSpacing(4);

    size_t patchCount = MarshallCodeController::instance().communityPatches().size();
    auto *btnSubFactory = new QPushButton("📻 SLOTS 00-99 (AMPLI)", this);
    auto *btnSubCommunity = new QPushButton(QString("🌐 COMUNIDAD (%1 PATCHES)").arg(patchCount), this);
    auto *btnSubWeb = new QPushButton("📥 DESCARGA WEB & ARTISTAS", this);

    for (auto *b : {btnSubFactory, btnSubCommunity, btnSubWeb}) {
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet("background-color: #262016; color: #E5B842; border: 1px solid #5C4620; border-radius: 3px; font-size: 9px; font-weight: bold; padding: 4px 8px;");
    }

    subTabsRow->addWidget(btnSubFactory);
    subTabsRow->addWidget(btnSubCommunity);
    subTabsRow->addWidget(btnSubWeb);
    subTabsRow->addStretch();
    v5Layout->addLayout(subTabsRow);

    m_libStack = new QStackedWidget(this);

    // Sub-Page 0: Factory Slots Table
    m_tableFactory = new QTableWidget(this);
    m_tableFactory->setColumnCount(4);
    m_tableFactory->setHorizontalHeaderLabels({"Slot", "Nombre del Preset", "Categoría / Estilo", "Pre-Amp"});
    m_tableFactory->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tableFactory->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tableFactory->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tableFactory->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_tableFactory->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableFactory->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tableFactory->setStyleSheet("background-color: #0E0C0A; color: #E8E2D9; gridline-color: #2D251A; selection-background-color: #713F12; selection-color: #FEF08A; font-size: 9px;");
    connect(m_tableFactory, &QTableWidget::cellDoubleClicked, this, &MarshallCodeEditor::onFactorySlotDoubleClicked);
    m_libStack->addWidget(m_tableFactory);

    // Sub-Page 1: Community Patches Table
    m_tableCommunity = new QTableWidget(this);
    m_tableCommunity->setColumnCount(4);
    m_tableCommunity->setHorizontalHeaderLabels({"ID", "Artista / Banda", "Título del Patch", "Acción"});
    m_tableCommunity->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tableCommunity->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tableCommunity->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_tableCommunity->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_tableCommunity->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableCommunity->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tableCommunity->setStyleSheet("background-color: #0E0C0A; color: #E8E2D9; gridline-color: #2D251A; selection-background-color: #713F12; selection-color: #FEF08A; font-size: 9px;");
    connect(m_tableCommunity, &QTableWidget::cellDoubleClicked, this, &MarshallCodeEditor::onCommunityPatchDoubleClicked);
    m_libStack->addWidget(m_tableCommunity);

    // Sub-Page 2: Web Downloader & Artist Shortcuts
    auto *webSubPage = new QWidget(this);
    auto *webL = new QVBoxLayout(webSubPage);
    webL->setSpacing(8);

    auto *webTitle = new QLabel("📥 CARGADOR DIRECTO MARSHALLCODE.TOOLS (WEB MIDI) & ATAJOS DE ARTISTAS", this);
    webTitle->setStyleSheet("color: #FACC15; font-size: 11px; font-weight: bold;");
    webL->addWidget(webTitle);

    auto *quickRow = new QHBoxLayout();
    m_btnCasiopea = new QPushButton("🎸 CARGAR CASIOPEA CLEAN (#12591)", this);
    m_btnCasiopea->setCursor(Qt::PointingHandCursor);
    m_btnCasiopea->setStyleSheet("background-color: #382A10; color: #FACC15; border: 1px solid #CA8A04; border-radius: 3px; font-size: 9px; font-weight: bold; padding: 4px 10px;");
    connect(m_btnCasiopea, &QPushButton::clicked, this, &MarshallCodeEditor::onSendCasiopeaClicked);
    quickRow->addWidget(m_btnCasiopea);
    quickRow->addStretch();
    webL->addLayout(quickRow);

    auto *artistShortcutsRow = new QHBoxLayout();
    artistShortcutsRow->setSpacing(4);
    auto *lblQuickArtists = new QLabel("Atajos:", this);
    lblQuickArtists->setStyleSheet("color: #D4AF37; font-size: 8px; font-weight: bold;");
    artistShortcutsRow->addWidget(lblQuickArtists);

    struct ArtistBtn { QString label; QString q; };
    std::vector<ArtistBtn> artistBtns = {
        {"AC/DC", "AC/DC"}, {"Hendrix", "Hendrix"}, {"Pink Floyd", "Pink Floyd"},
        {"Metallica", "Metallica"}, {"Van Halen", "Van Halen"}, {"SRV", "Stevie Ray"},
        {"Guns N' Roses", "Guns"}, {"Queen", "Queen"}, {"Iron Maiden", "Iron Maiden"}
    };

    for (const auto &ab : artistBtns) {
        auto *btnA = new QPushButton(ab.label, this);
        btnA->setCursor(Qt::PointingHandCursor);
        btnA->setStyleSheet("background-color: #1E1A14; color: #D4AF37; border: 1px solid #443722; border-radius: 2px; font-size: 8px; font-weight: bold; padding: 2px 6px;");
        QString q = ab.q;
        connect(btnA, &QPushButton::clicked, this, [this, q]() {
            m_searchEdit->setText(q);
            m_libStack->setCurrentIndex(1);
        });
        artistShortcutsRow->addWidget(btnA);
    }
    artistShortcutsRow->addStretch();
    webL->addLayout(artistShortcutsRow);

    m_patchUrlEdit = new QLineEdit(this);
    m_patchUrlEdit->setPlaceholderText("Pega la URL o ID del patch (ej: https://marshallcode.tools/patch/12591-casiopea-tim-maia-clean.html o 12591)");
    m_patchUrlEdit->setText("12591");
    m_patchUrlEdit->setStyleSheet("background-color: #0E0C0A; color: #FFFFFF; border: 1px solid #5C4620; border-radius: 3px; padding: 5px; font-size: 10px;");
    webL->addWidget(m_patchUrlEdit);

    auto *actionRow = new QHBoxLayout();
    m_btnSendPatch = new QPushButton("⚡ PROBAR EN AMPLI (LIVE PREVIEW)", this);
    m_btnSendPatch->setCursor(Qt::PointingHandCursor);
    m_btnSendPatch->setStyleSheet("background-color: #15803D; color: #FFFFFF; border: 1px solid #22C55E; border-radius: 3px; font-size: 9px; font-weight: bold; padding: 5px 12px;");
    connect(m_btnSendPatch, &QPushButton::clicked, this, &MarshallCodeEditor::onSendPatchFromUrlClicked);
    actionRow->addWidget(m_btnSendPatch);

    auto *lblSlot = new QLabel("Guardar en Slot:", this);
    lblSlot->setStyleSheet("color: #D4AF37; font-size: 9px; font-weight: bold;");
    actionRow->addWidget(lblSlot);

    m_saveSlotSpin = new QSpinBox(this);
    m_saveSlotSpin->setRange(0, 99);
    m_saveSlotSpin->setValue(0);
    m_saveSlotSpin->setStyleSheet("background-color: #0E0C0A; color: #FFFFFF; border: 1px solid #5C4620; border-radius: 3px; padding: 3px; font-weight: bold;");
    actionRow->addWidget(m_saveSlotSpin);

    m_btnSavePatch = new QPushButton("💾 GUARDAR EN MEMORIA (FLASH)", this);
    m_btnSavePatch->setCursor(Qt::PointingHandCursor);
    m_btnSavePatch->setStyleSheet("background-color: #B45309; color: #FFFFFF; border: 1px solid #F59E0B; border-radius: 3px; font-size: 9px; font-weight: bold; padding: 5px 12px;");
    connect(m_btnSavePatch, &QPushButton::clicked, this, &MarshallCodeEditor::onSavePatchFromUrlClicked);
    actionRow->addWidget(m_btnSavePatch);

    actionRow->addStretch();
    webL->addLayout(actionRow);

    m_patchStatusLabel = new QLabel(this);
    m_patchStatusLabel->setStyleSheet("color: #94A3B8; font-size: 9px; font-style: italic;");
    m_patchStatusLabel->setText("Ingresa el ID o enlace para preview o guardado permanente por SysEx.");
    webL->addWidget(m_patchStatusLabel);
    webL->addStretch();

    m_libStack->addWidget(webSubPage);

    connect(btnSubFactory, &QPushButton::clicked, this, [this]() { m_libStack->setCurrentIndex(0); });
    connect(btnSubCommunity, &QPushButton::clicked, this, [this]() { m_libStack->setCurrentIndex(1); });
    connect(btnSubWeb, &QPushButton::clicked, this, [this]() { m_libStack->setCurrentIndex(2); });

    v5Layout->addWidget(m_libStack, 1);
    m_viewStack->addWidget(view5);

    // =======================================================================
    // VIEW 6: GUITAR TUNER
    // =======================================================================
    auto *view6 = new QWidget(this);
    auto *v6Layout = new QVBoxLayout(view6);
    v6Layout->setContentsMargins(20, 15, 20, 15);
    v6Layout->setSpacing(10);

    auto *tunerTitle = new QLabel("GUITAR TUNER & REFERENCE PITCH", this);
    tunerTitle->setAlignment(Qt::AlignCenter);
    tunerTitle->setStyleSheet("color: #FACC15; font-size: 15px; font-weight: 900; letter-spacing: 1px;");
    v6Layout->addWidget(tunerTitle);

    m_tunerNoteLabel = new QLabel("E", this);
    m_tunerNoteLabel->setAlignment(Qt::AlignCenter);
    m_tunerNoteLabel->setStyleSheet("color: #FFFFFF; font-size: 64px; font-weight: 900;");
    v6Layout->addWidget(m_tunerNoteLabel);

    m_tunerCentsLabel = new QLabel("IN TUNE (±0 Cents) — Standard 440 Hz", this);
    m_tunerCentsLabel->setAlignment(Qt::AlignCenter);
    m_tunerCentsLabel->setStyleSheet("color: #4ADE80; font-size: 12px; font-weight: bold;");
    v6Layout->addWidget(m_tunerCentsLabel);

    m_tunerNeedle = new QSlider(Qt::Horizontal, this);
    m_tunerNeedle->setRange(-50, 50);
    m_tunerNeedle->setValue(0);
    m_tunerNeedle->setStyleSheet(
        "QSlider::groove:horizontal { height: 8px; background: #1C1917; border: 1px solid #443722; border-radius: 4px; } "
        "QSlider::handle:horizontal { background: #22C55E; border: 1px solid #15803D; width: 14px; margin: -5px 0; border-radius: 7px; }"
    );
    v6Layout->addWidget(m_tunerNeedle);

    auto *muteRow = new QHBoxLayout();
    muteRow->addStretch();
    m_btnTunerMute = new QPushButton("🔇 SILENCIAR SALIDA / MUTE AUDIO", this);
    m_btnTunerMute->setCheckable(true);
    m_btnTunerMute->setCursor(Qt::PointingHandCursor);
    m_btnTunerMute->setStyleSheet(
        "QPushButton { background-color: #262016; color: #D4AF37; border: 1px solid #5C4620; border-radius: 4px; padding: 5px 14px; font-weight: bold; font-size: 9px; } "
        "QPushButton:checked { background-color: #7F1D1D; color: #FFFFFF; border-color: #EF4444; }"
    );
    connect(m_btnTunerMute, &QPushButton::toggled, this, &MarshallCodeEditor::onTunerMuteToggled);
    muteRow->addWidget(m_btnTunerMute);
    muteRow->addStretch();
    v6Layout->addLayout(muteRow);

    auto *stringsRow = new QHBoxLayout();
    stringsRow->setSpacing(10);
    stringsRow->addStretch();
    QStringList standardTuning = {"E2 (82.4 Hz)", "A2 (110 Hz)", "D3 (146.8 Hz)", "G3 (196 Hz)", "B3 (246.9 Hz)", "E4 (329.6 Hz)"};
    for (const auto &strNote : standardTuning) {
        auto *btnNote = new QPushButton(strNote, this);
        btnNote->setCursor(Qt::PointingHandCursor);
        btnNote->setStyleSheet("background-color: #292524; color: #D4AF37; border: 1px solid #57534E; border-radius: 3px; font-size: 9px; font-weight: bold; padding: 6px 8px;");
        connect(btnNote, &QPushButton::clicked, this, [this, strNote]() {
            m_tunerNoteLabel->setText(strNote.left(2).trimmed());
            m_tunerCentsLabel->setText(QString("Nota seleccionada: %1 (Afinación Estándar)").arg(strNote));
        });
        stringsRow->addWidget(btnNote);
    }
    stringsRow->addStretch();
    v6Layout->addLayout(stringsRow);

    auto *tunerTip = new QLabel("TIP: Para activar el afinador en la pantalla física del Marshall CODE 50, pulsa PRE-FX y AMP simultáneamente.", this);
    tunerTip->setAlignment(Qt::AlignCenter);
    tunerTip->setStyleSheet("color: #A8A29E; font-size: 9px; font-style: italic;");
    v6Layout->addWidget(tunerTip);
    v6Layout->addStretch();

    m_viewStack->addWidget(view6);

    rootLayout->addWidget(m_viewStack, 1);

    // -----------------------------------------------------------------------
    // 5. Marshall Gateway Bottom FX Tabs Bar (Shot_4 & Shot_5)
    // -----------------------------------------------------------------------
    auto *tabsBar = new QFrame(this);
    tabsBar->setStyleSheet("background-color: #171513; border: 1px solid #332B20; border-radius: 4px; padding: 2px;");
    auto *tabsLayout = new QHBoxLayout(tabsBar);
    tabsLayout->setContentsMargins(4, 2, 4, 2);
    tabsLayout->setSpacing(4);

    m_btnTabRig = new QPushButton("🎛 PRE-AMP / RIG", this);
    m_btnTabPreFx = new QPushButton("🎸 PRE-FX", this);
    m_btnTabMod = new QPushButton("〰 MOD", this);
    m_btnTabDelay = new QPushButton("⏱ DELAY", this);
    m_btnTabReverb = new QPushButton("🧊 REVERB", this);
    m_btnTabPresets = new QPushButton("📚 PRESETS & CLOUD", this);
    m_btnTabTuner = new QPushButton("🎵 AFINADOR", this);

    connect(m_btnTabRig, &QPushButton::clicked, this, [this]() { switchView(0); });
    connect(m_btnTabPreFx, &QPushButton::clicked, this, [this]() { switchView(1); });
    connect(m_btnTabMod, &QPushButton::clicked, this, [this]() { switchView(2); });
    connect(m_btnTabDelay, &QPushButton::clicked, this, [this]() { switchView(3); });
    connect(m_btnTabReverb, &QPushButton::clicked, this, [this]() { switchView(4); });
    connect(m_btnTabPresets, &QPushButton::clicked, this, [this]() { switchView(5); });
    connect(m_btnTabTuner, &QPushButton::clicked, this, [this]() { switchView(6); });

    tabsLayout->addWidget(m_btnTabRig, 1);
    tabsLayout->addWidget(m_btnTabPreFx, 1);
    tabsLayout->addWidget(m_btnTabMod, 1);
    tabsLayout->addWidget(m_btnTabDelay, 1);
    tabsLayout->addWidget(m_btnTabReverb, 1);
    tabsLayout->addWidget(m_btnTabPresets, 1);
    tabsLayout->addWidget(m_btnTabTuner, 1);

    rootLayout->addWidget(tabsBar);

    populateFactoryPresetsTable();
    populateCommunityPatchesTable();
    switchView(0);
}

void MarshallCodeEditor::switchView(int viewIndex)
{
    m_viewStack->setCurrentIndex(viewIndex);

    auto setTabStyle = [](QPushButton *btn, bool active) {
        if (active) {
            btn->setStyleSheet("background-color: #8C6D2C; color: #FFFFFF; border: 1px solid #D4AF37; border-radius: 3px; font-size: 8px; font-weight: 900; padding: 6px 2px;");
        } else {
            btn->setStyleSheet("background-color: #211C15; color: #9C896B; border: 1px solid #382E1E; border-radius: 3px; font-size: 8px; font-weight: bold; padding: 6px 2px;");
        }
    };

    setTabStyle(m_btnTabRig, viewIndex == 0);
    setTabStyle(m_btnTabPreFx, viewIndex == 1);
    setTabStyle(m_btnTabMod, viewIndex == 2);
    setTabStyle(m_btnTabDelay, viewIndex == 3);
    setTabStyle(m_btnTabReverb, viewIndex == 4);
    setTabStyle(m_btnTabPresets, viewIndex == 5);
    setTabStyle(m_btnTabTuner, viewIndex == 6);
}

void MarshallCodeEditor::populateCompactPresetCombo()
{
    if (!m_compactPresetCombo) return;
    m_compactPresetCombo->blockSignals(true);
    m_compactPresetCombo->clear();
    const auto &presets = MarshallCodeController::instance().factoryPresets();
    for (int i = 0; i < 100; ++i) {
        QString name = (i < static_cast<int>(presets.size())) ? presets[i].name : QString("Preset %1").arg(i);
        m_compactPresetCombo->addItem(QString("%1: %2").arg(i, 2, 10, QChar('0')).arg(name));
    }
    m_compactPresetCombo->setCurrentIndex(MarshallCodeController::instance().currentPresetIndex());
    m_compactPresetCombo->blockSignals(false);
}

void MarshallCodeEditor::setViewMode(MarshallViewMode mode)
{
    m_viewMode = mode;
    int idx = static_cast<int>(mode);
    if (m_modeStack && m_modeStack->currentIndex() != idx) {
        m_modeStack->setCurrentIndex(idx);
    }
}

void MarshallCodeEditor::resizeEvent(QResizeEvent *event)
{
    QFrame::resizeEvent(event);
    int h = event->size().height();
    if (h < 320 && m_viewMode != MarshallViewMode::Compact) {
        setViewMode(MarshallViewMode::Compact);
    } else if (h >= 320 && m_viewMode != MarshallViewMode::Full) {
        setViewMode(MarshallViewMode::Full);
    }
}

void MarshallCodeEditor::showEvent(QShowEvent *event)
{
    QFrame::showEvent(event);
    hookDockWidget();
    QDockWidget *dock = findParentDock();
    if (dock) {
        updateDockButtons(dock->isFloating());
    }
    int h = height();
    if (h > 0) {
        setViewMode(h < 320 ? MarshallViewMode::Compact : MarshallViewMode::Full);
    }
}

QDockWidget *MarshallCodeEditor::findParentDock()
{
    QWidget *p = parentWidget();
    while (p) {
        if (auto *dock = qobject_cast<QDockWidget *>(p)) {
            return dock;
        }
        p = p->parentWidget();
    }
    QMainWindow *mw = static_cast<QMainWindow *>(obs_frontend_get_main_window());
    if (mw) {
        return mw->findChild<QDockWidget *>("obs_marshall_code_dock");
    }
    return nullptr;
}

void MarshallCodeEditor::hookDockWidget()
{
    if (m_dockHooked) return;
    QDockWidget *dock = findParentDock();
    if (dock) {
        m_dockHooked = true;
        connect(dock, &QDockWidget::topLevelChanged, this, &MarshallCodeEditor::onDockFloatingChanged);
        updateDockButtons(dock->isFloating());
    }
}

void MarshallCodeEditor::onDockFloatingChanged(bool floating)
{
    if (floating) {
        QDockWidget *dock = findParentDock();
        if (dock && (dock->height() < 350 || dock->width() < 700)) {
            QMainWindow *mw = static_cast<QMainWindow *>(obs_frontend_get_main_window());
            if (mw) {
                dock->setGeometry(mw->x() + 60, mw->y() + 60, 880, 700);
            } else {
                dock->resize(880, 700);
            }
        }
        setViewMode(MarshallViewMode::Full);
    } else {
        if (height() < 320) {
            setViewMode(MarshallViewMode::Compact);
        }
    }
    updateDockButtons(floating);
}

void MarshallCodeEditor::toggleDockFloating()
{
    QDockWidget *dock = findParentDock();
    if (!dock) return;

    bool floating = dock->isFloating();
    if (!floating) {
        dock->setFloating(true);
        QMainWindow *mw = static_cast<QMainWindow *>(obs_frontend_get_main_window());
        if (mw) {
            dock->setGeometry(mw->x() + 60, mw->y() + 60, 880, 700);
        } else {
            dock->resize(880, 700);
        }
        dock->show();
        dock->raise();
        dock->activateWindow();
        setViewMode(MarshallViewMode::Full);
        updateDockButtons(true);
    } else {
        dock->setFloating(false);
        QMainWindow *mw = static_cast<QMainWindow *>(obs_frontend_get_main_window());
        if (mw) {
            mw->addDockWidget(Qt::BottomDockWidgetArea, dock);
            QDockWidget *mixerDock = mw->findChild<QDockWidget *>("mixerDock");
            if (mixerDock) {
                mw->tabifyDockWidget(mixerDock, dock);
            }
            QDockWidget *dawDock = mw->findChild<QDockWidget *>("obs_daw_mixer_dock");
            if (dawDock) {
                mw->tabifyDockWidget(dawDock, dock);
            }
        }
        dock->show();
        dock->raise();
        setViewMode(MarshallViewMode::Compact);
        updateDockButtons(false);
    }
}

void MarshallCodeEditor::updateDockButtons(bool floating)
{
    if (floating) {
        if (m_compactBtnDockToggle) {
            m_compactBtnDockToggle->setText("🗗 Minimizar a Barra");
            m_compactBtnDockToggle->setToolTip("Dock back to OBS bottom tray");
        }
        if (m_btnFullDockToggle) {
            m_btnFullDockToggle->setText("🗗 Minimizar a Barra");
            m_btnFullDockToggle->setToolTip("Dock back to OBS bottom tray");
        }
    } else {
        if (m_compactBtnDockToggle) {
            m_compactBtnDockToggle->setText("⛶ Expandir a Gateway");
            m_compactBtnDockToggle->setToolTip("Undock and expand to full Marshall Gateway Live Rig app");
        }
        if (m_btnFullDockToggle) {
            m_btnFullDockToggle->setText("⛶ Desacoplar / Gateway Completo");
            m_btnFullDockToggle->setToolTip("Undock to separate floating Gateway window");
        }
    }
}

void MarshallCodeEditor::onConnectionChanged(bool connected, const QString &deviceName)
{
    auto &ctrl = MarshallCodeController::instance();
    onConnectionStatusUpdated(ctrl.state(), deviceName, ctrl.statusDetails());
}

void MarshallCodeEditor::onConnectionStatusUpdated(MarshallConnectionState state, const QString &deviceName, const QString &details)
{
    if (state == MarshallConnectionState::Connected) {
        m_statusBadge->setText(QString("● CONECTADO (%1)").arg(deviceName));
        m_statusBadge->setStyleSheet("background-color: #14532D; color: #4ADE80; border: 1px solid #22C55E; padding: 3px 8px; border-radius: 4px; font-weight: bold; font-size: 9px;");
        m_statusDetailsLabel->setText(details);
        m_statusDetailsLabel->setStyleSheet("color: #4ADE80; font-size: 8px;");
        if (m_compactStatusBadge) {
            m_compactStatusBadge->setText(QString("● CONECTADO (%1)").arg(deviceName));
            m_compactStatusBadge->setStyleSheet("background-color: #14532D; color: #4ADE80; border: 1px solid #22C55E; padding: 2px 6px; border-radius: 3px; font-weight: bold; font-size: 8px;");
        }
    } else if (state == MarshallConnectionState::PortBusy) {
        m_statusBadge->setText(QString("⚠ PUERTO OCUPADO (%1)").arg(deviceName));
        m_statusBadge->setStyleSheet("background-color: #713F12; color: #FACC15; border: 1px solid #EAB308; padding: 3px 8px; border-radius: 4px; font-weight: bold; font-size: 9px;");
        m_statusDetailsLabel->setText(details);
        m_statusDetailsLabel->setStyleSheet("color: #FACC15; font-size: 8px; font-weight: bold;");
        if (m_compactStatusBadge) {
            m_compactStatusBadge->setText("⚠ OCUPADO");
            m_compactStatusBadge->setStyleSheet("background-color: #713F12; color: #FACC15; border: 1px solid #EAB308; padding: 2px 6px; border-radius: 3px; font-weight: bold; font-size: 8px;");
        }
    } else {
        m_statusBadge->setText("○ DESCONECTADO (USB)");
        m_statusBadge->setStyleSheet("background-color: #451A03; color: #FDBA74; border: 1px solid #F97316; padding: 3px 8px; border-radius: 4px; font-weight: bold; font-size: 9px;");
        m_statusDetailsLabel->setText(details);
        m_statusDetailsLabel->setStyleSheet("color: #94A3B8; font-size: 8px;");
        if (m_compactStatusBadge) {
            m_compactStatusBadge->setText("○ DESCONECTADO");
            m_compactStatusBadge->setStyleSheet("background-color: #451A03; color: #FDBA74; border: 1px solid #F97316; padding: 2px 6px; border-radius: 3px; font-weight: bold; font-size: 8px;");
        }
    }
}

void MarshallCodeEditor::onRescanClicked()
{
    m_btnRescan->setText("Buscando...");
    m_btnRescan->setEnabled(false);
    MarshallCodeController::instance().rescanDevices();
    QTimer::singleShot(350, this, [this]() {
        m_btnRescan->setText("RESCAN USB");
        m_btnRescan->setEnabled(true);
    });
}

void MarshallCodeEditor::onPrevPresetClicked()
{
    auto &ctrl = MarshallCodeController::instance();
    int cur = ctrl.currentPresetIndex();
    if (cur > 0) {
        onPresetSelected(cur - 1);
    }
}

void MarshallCodeEditor::onNextPresetClicked()
{
    auto &ctrl = MarshallCodeController::instance();
    int cur = ctrl.currentPresetIndex();
    if (cur < static_cast<int>(ctrl.factoryPresets().size()) - 1) {
        onPresetSelected(cur + 1);
    }
}

void MarshallCodeEditor::onStoreOnAmpClicked()
{
    auto &ctrl = MarshallCodeController::instance();
    bool ok = false;
    int slot = QInputDialog::getInt(this, "Guardar Preset en Marshall CODE",
                                   "Selecciona el Slot de memoria del amplificador (00-99):",
                                   ctrl.currentPresetIndex(), 0, 99, 1, &ok);
    if (!ok) return;

    QString defaultName = ctrl.activePreset().name.isEmpty() ? QString("Preset %1").arg(slot, 2, 10, QChar('0')) : ctrl.activePreset().name;
    QString name = QInputDialog::getText(this, "Nombre del Preset",
                                         "Introduce el nombre para el preset (máx 18 caracteres):",
                                         QLineEdit::Normal, defaultName, &ok);
    if (!ok) return;

    MarshallCodePreset p = ctrl.activePreset();
    p.name = name.trimmed().left(18);
    p.index = slot;

    bool directOk = ctrl.savePresetToSlotDirect(p, slot);
    if (directOk) {
        populateFactoryPresetsTable();
        populateCompactPresetCombo();
        m_lblPresetSlot->setText(QString("%1").arg(slot, 2, 10, QChar('0')));
        m_lblPresetName->setText(p.name);
        QMessageBox::information(this, "Preset Guardado en Hardware",
                                 QString("¡Preset '%1' guardado exitosamente en el Slot [%2] de la memoria Flash del Marshall CODE 50!")
                                 .arg(p.name).arg(slot, 2, 10, QChar('0')));
    } else {
        QMessageBox::warning(this, "Error de Guardado",
                             QString("No se pudo transmitir el comando SysEx al amplificador: %1").arg(ctrl.statusDetails()));
    }
}

void MarshallCodeEditor::onPresetSelected(int index)
{
    MarshallCodeController::instance().selectPreset(index);
}

void MarshallCodeEditor::updateUIFromPreset(const MarshallCodePreset &p)
{
    m_lblPresetSlot->setText(QString("%1").arg(p.index, 2, 10, QChar('0')));
    m_lblPresetName->setText(p.name);
    m_lblPresetSub->setText(QString("%1 | %2 | %3").arg(p.ampModel, p.cabModel, p.powerAmpModel));

    // Update 7-Block Rig Strip
    m_lblRigPreFxModel->setText(p.preFxModel.left(8));
    m_btnRigPreFxPower->setChecked(p.preFxOn);

    m_lblRigPreAmpModel->setText(p.ampModel.left(8));
    m_btnRigPreAmpPower->setChecked(p.ampOn);

    m_lblRigModModel->setText(p.modModel.left(8));
    m_btnRigModPower->setChecked(p.modOn);

    m_lblRigDelayModel->setText(p.delayModel.left(8));
    m_btnRigDelayPower->setChecked(p.delayOn);

    m_lblRigRevModel->setText(p.revModel.left(8));
    m_btnRigRevPower->setChecked(p.revOn);

    m_lblRigPowerAmpModel->setText(p.powerAmpModel.left(8));
    m_btnRigPowerAmpPower->setChecked(p.powerAmpOn);

    m_lblRigCabModel->setText(p.cabModel.left(8));
    m_btnRigCabPower->setChecked(p.cabOn);

    m_knobGain->setValue(p.gain);
    m_knobBass->setValue(p.bass);
    m_knobMid->setValue(p.middle);
    m_knobTreble->setValue(p.treble);
    m_knobVol->setValue(p.volume);
    m_knobGate->setValue(p.gate);
    m_knobPres->setValue(p.presence);
    m_knobRes->setValue(p.resonance);

    if (m_compactKnobGate) m_compactKnobGate->setValue(p.gate);
    if (m_compactKnobGain) m_compactKnobGain->setValue(p.gain);
    if (m_compactKnobBass) m_compactKnobBass->setValue(p.bass);
    if (m_compactKnobMid) m_compactKnobMid->setValue(p.middle);
    if (m_compactKnobTreble) m_compactKnobTreble->setValue(p.treble);
    if (m_compactKnobVol) m_compactKnobVol->setValue(p.volume);
    if (m_compactKnobMaster) m_compactKnobMaster->setValue(m_sliderMasterVol ? m_sliderMasterVol->value() : 100);

    if (m_compactPresetCombo) {
        m_compactPresetCombo->blockSignals(true);
        m_compactPresetCombo->setCurrentIndex(p.index);
        m_compactPresetCombo->blockSignals(false);
    }

    m_comboPreAmpModel->blockSignals(true);
    if (p.ampModelIndex >= 0 && p.ampModelIndex < m_comboPreAmpModel->count()) {
        m_comboPreAmpModel->setCurrentIndex(p.ampModelIndex);
    }
    m_comboPreAmpModel->blockSignals(false);

    // Pre-FX
    m_btnPreFxPower->setChecked(p.preFxOn);
    m_comboPreFxModel->blockSignals(true);
    m_comboPreFxModel->setCurrentIndex(std::clamp(p.preFxModelIndex, 0, 3));
    m_comboPreFxModel->blockSignals(false);
    m_knobPreFxP1->setValue(p.preFxP1);
    m_knobPreFxP2->setValue(p.preFxP2);
    m_knobPreFxP3->setValue(p.preFxP3);
    m_knobPreFxP4->setValue(p.preFxP4);

    // Mod
    m_btnModPower->setChecked(p.modOn);
    m_comboModModel->blockSignals(true);
    m_comboModModel->setCurrentIndex(std::clamp(p.modModelIndex, 0, 3));
    m_comboModModel->blockSignals(false);
    m_knobModSpeed->setValue(p.modSpeed);
    m_knobModDepth->setValue(p.modDepth);
    m_knobModTone->setValue(p.modTone);
    m_knobModRegen->setValue(p.modRegen);

    // Delay
    m_btnDelayPower->setChecked(p.delayOn);
    m_comboDelayModel->blockSignals(true);
    m_comboDelayModel->setCurrentIndex(std::clamp(p.delayModelIndex, 0, 3));
    m_comboDelayModel->blockSignals(false);
    m_knobDelayTime->setValue(p.delayTime);
    m_knobDelayFeedback->setValue(p.delayFeedback);
    m_knobDelayFreq->setValue(p.delayFrequency);
    m_knobDelayLevel->setValue(p.delayLevel);

    // Reverb
    m_btnRevPower->setChecked(p.revOn);
    m_comboRevModel->blockSignals(true);
    m_comboRevModel->setCurrentIndex(std::clamp(p.revModelIndex, 0, 4));
    m_comboRevModel->blockSignals(false);
    m_knobRevDecay->setValue(p.revDecay);
    m_knobRevPreDelay->setValue(p.revPreDelay);
    m_knobRevTone->setValue(p.revTone);
    m_knobRevLevel->setValue(p.revLevel);

    // Update Pre-FX dynamic titles
    if (p.preFxModelIndex == 0) { // Compressor
        m_lblPreFxTitle->setText("Compressor");
        m_lblPreFxSub->setText("Compresses the peaks of your signal");
        m_knobPreFxP1->setTitle("TONE");
        m_knobPreFxP2->setTitle("RATIO");
        m_knobPreFxP3->setTitle("COMP");
        m_knobPreFxP4->setTitle("LEVEL");
    } else if (p.preFxModelIndex == 1) { // Distortion / Guv'nor
        m_lblPreFxTitle->setText("Distortion / Guv'nor");
        m_lblPreFxSub->setText("Marshall Guv'nor & stompbox drive");
        m_knobPreFxP1->setTitle("DRIVE");
        m_knobPreFxP2->setTitle("TONE");
        m_knobPreFxP3->setTitle("LEVEL");
        m_knobPreFxP4->setTitle("CONTOUR");
    } else if (p.preFxModelIndex == 2) { // Auto Wah
        m_lblPreFxTitle->setText("Auto Wah");
        m_lblPreFxSub->setText("Dynamic envelope filter / LFO wah");
        m_knobPreFxP1->setTitle("FREQ");
        m_knobPreFxP2->setTitle("SENS");
        m_knobPreFxP3->setTitle("RES");
        m_knobPreFxP4->setTitle("MODE");
    } else { // Pitch Shifter
        m_lblPreFxTitle->setText("Pitch Shifter");
        m_lblPreFxSub->setText("Harmonizer & pitch interval generator");
        m_knobPreFxP1->setTitle("SEMI");
        m_knobPreFxP2->setTitle("FINE");
        m_knobPreFxP3->setTitle("MIX");
        m_knobPreFxP4->setTitle("REGEN");
    }

    // Update bottom tabs LED indicators
    m_btnTabPreFx->setText(p.preFxOn ? "● PRE-FX" : "○ PRE-FX");
    m_btnTabRig->setText(p.ampOn ? "● PRE-AMP" : "○ PRE-AMP");
    m_btnTabMod->setText(p.modOn ? "● MOD" : "○ MOD");
    m_btnTabDelay->setText(p.delayOn ? "● DELAY" : "○ DELAY");
    m_btnTabReverb->setText(p.revOn ? "● REVERB" : "○ REVERB");
}

// ---------------------------------------------------------------------------
// Block toggles & models
// ---------------------------------------------------------------------------
void MarshallCodeEditor::onPreAmpToggled(bool on) { MarshallCodeController::instance().setAmpEnabled(on); }
void MarshallCodeEditor::onPowerAmpToggled(bool on) { MarshallCodeController::instance().setPowerAmpEnabled(on); }
void MarshallCodeEditor::onCabToggled(bool on) { MarshallCodeController::instance().setCabEnabled(on); }
void MarshallCodeEditor::onPreFxToggled(bool on) { MarshallCodeController::instance().setPreFxEnabled(on); }
void MarshallCodeEditor::onModToggled(bool on) { MarshallCodeController::instance().setModEnabled(on); }
void MarshallCodeEditor::onDelayToggled(bool on) { MarshallCodeController::instance().setDelayEnabled(on); }
void MarshallCodeEditor::onReverbToggled(bool on) { MarshallCodeController::instance().setReverbEnabled(on); }

void MarshallCodeEditor::onAmpModelChanged(int index) { MarshallCodeController::instance().setAmpModel(index); }
void MarshallCodeEditor::onPowerAmpModelChanged(int index) { MarshallCodeController::instance().setPowerAmpModel(index); }
void MarshallCodeEditor::onCabModelChanged(int index) { MarshallCodeController::instance().setCabModel(index); }
void MarshallCodeEditor::onPreFxModelChanged(int index) { MarshallCodeController::instance().setPreFxModel(index); }
void MarshallCodeEditor::onModModelChanged(int index) { MarshallCodeController::instance().setModModel(index); }
void MarshallCodeEditor::onDelayModelChanged(int index) { MarshallCodeController::instance().setDelayModel(index); }
void MarshallCodeEditor::onReverbModelChanged(int index) { MarshallCodeController::instance().setReverbModel(index); }

void MarshallCodeEditor::onKnobGainChanged(int val)
{
    MarshallCodeController::instance().setGain(val);
    if (m_knobGain && m_knobGain->value() != val) {
        m_knobGain->blockSignals(true);
        m_knobGain->setValue(val);
        m_knobGain->blockSignals(false);
    }
    if (m_compactKnobGain && m_compactKnobGain->value() != val) {
        m_compactKnobGain->blockSignals(true);
        m_compactKnobGain->setValue(val);
        m_compactKnobGain->blockSignals(false);
    }
}

void MarshallCodeEditor::onKnobBassChanged(int val)
{
    MarshallCodeController::instance().setBass(val);
    if (m_knobBass && m_knobBass->value() != val) {
        m_knobBass->blockSignals(true);
        m_knobBass->setValue(val);
        m_knobBass->blockSignals(false);
    }
    if (m_compactKnobBass && m_compactKnobBass->value() != val) {
        m_compactKnobBass->blockSignals(true);
        m_compactKnobBass->setValue(val);
        m_compactKnobBass->blockSignals(false);
    }
}

void MarshallCodeEditor::onKnobMidChanged(int val)
{
    MarshallCodeController::instance().setMiddle(val);
    if (m_knobMid && m_knobMid->value() != val) {
        m_knobMid->blockSignals(true);
        m_knobMid->setValue(val);
        m_knobMid->blockSignals(false);
    }
    if (m_compactKnobMid && m_compactKnobMid->value() != val) {
        m_compactKnobMid->blockSignals(true);
        m_compactKnobMid->setValue(val);
        m_compactKnobMid->blockSignals(false);
    }
}

void MarshallCodeEditor::onKnobTrebleChanged(int val)
{
    MarshallCodeController::instance().setTreble(val);
    if (m_knobTreble && m_knobTreble->value() != val) {
        m_knobTreble->blockSignals(true);
        m_knobTreble->setValue(val);
        m_knobTreble->blockSignals(false);
    }
    if (m_compactKnobTreble && m_compactKnobTreble->value() != val) {
        m_compactKnobTreble->blockSignals(true);
        m_compactKnobTreble->setValue(val);
        m_compactKnobTreble->blockSignals(false);
    }
}

void MarshallCodeEditor::onKnobVolChanged(int val)
{
    MarshallCodeController::instance().setVolume(val);
    if (m_knobVol && m_knobVol->value() != val) {
        m_knobVol->blockSignals(true);
        m_knobVol->setValue(val);
        m_knobVol->blockSignals(false);
    }
    if (m_compactKnobVol && m_compactKnobVol->value() != val) {
        m_compactKnobVol->blockSignals(true);
        m_compactKnobVol->setValue(val);
        m_compactKnobVol->blockSignals(false);
    }
}

void MarshallCodeEditor::onKnobGateChanged(int val)
{
    MarshallCodeController::instance().setGate(val);
    if (m_knobGate && m_knobGate->value() != val) {
        m_knobGate->blockSignals(true);
        m_knobGate->setValue(val);
        m_knobGate->blockSignals(false);
    }
    if (m_compactKnobGate && m_compactKnobGate->value() != val) {
        m_compactKnobGate->blockSignals(true);
        m_compactKnobGate->setValue(val);
        m_compactKnobGate->blockSignals(false);
    }
}

void MarshallCodeEditor::onParameterChanged(const QString &param, int val)
{
    if (param == "Gain") {
        if (m_knobGain && m_knobGain->value() != val) { m_knobGain->blockSignals(true); m_knobGain->setValue(val); m_knobGain->blockSignals(false); }
        if (m_compactKnobGain && m_compactKnobGain->value() != val) { m_compactKnobGain->blockSignals(true); m_compactKnobGain->setValue(val); m_compactKnobGain->blockSignals(false); }
    } else if (param == "Bass") {
        if (m_knobBass && m_knobBass->value() != val) { m_knobBass->blockSignals(true); m_knobBass->setValue(val); m_knobBass->blockSignals(false); }
        if (m_compactKnobBass && m_compactKnobBass->value() != val) { m_compactKnobBass->blockSignals(true); m_compactKnobBass->setValue(val); m_compactKnobBass->blockSignals(false); }
    } else if (param == "Middle") {
        if (m_knobMid && m_knobMid->value() != val) { m_knobMid->blockSignals(true); m_knobMid->setValue(val); m_knobMid->blockSignals(false); }
        if (m_compactKnobMid && m_compactKnobMid->value() != val) { m_compactKnobMid->blockSignals(true); m_compactKnobMid->setValue(val); m_compactKnobMid->blockSignals(false); }
    } else if (param == "Treble") {
        if (m_knobTreble && m_knobTreble->value() != val) { m_knobTreble->blockSignals(true); m_knobTreble->setValue(val); m_knobTreble->blockSignals(false); }
        if (m_compactKnobTreble && m_compactKnobTreble->value() != val) { m_compactKnobTreble->blockSignals(true); m_compactKnobTreble->setValue(val); m_compactKnobTreble->blockSignals(false); }
    } else if (param == "Volume") {
        if (m_knobVol && m_knobVol->value() != val) { m_knobVol->blockSignals(true); m_knobVol->setValue(val); m_knobVol->blockSignals(false); }
        if (m_compactKnobVol && m_compactKnobVol->value() != val) { m_compactKnobVol->blockSignals(true); m_compactKnobVol->setValue(val); m_compactKnobVol->blockSignals(false); }
    } else if (param == "Gate") {
        if (m_knobGate && m_knobGate->value() != val) { m_knobGate->blockSignals(true); m_knobGate->setValue(val); m_knobGate->blockSignals(false); }
        if (m_compactKnobGate && m_compactKnobGate->value() != val) { m_compactKnobGate->blockSignals(true); m_compactKnobGate->setValue(val); m_compactKnobGate->blockSignals(false); }
    } else if (param == "MasterVolume") {
        if (m_sliderMasterVol && m_sliderMasterVol->value() != val) { m_sliderMasterVol->blockSignals(true); m_sliderMasterVol->setValue(val); m_sliderMasterVol->blockSignals(false); }
        if (m_compactKnobMaster && m_compactKnobMaster->value() != val) { m_compactKnobMaster->blockSignals(true); m_compactKnobMaster->setValue(val); m_compactKnobMaster->blockSignals(false); }
    } else if (param == "Tuner") {
        bool muted = (val > 0);
        if (m_btnTunerMute && m_btnTunerMute->isChecked() != muted) { m_btnTunerMute->blockSignals(true); m_btnTunerMute->setChecked(muted); m_btnTunerMute->blockSignals(false); }
        if (m_compactBtnTunerMute && m_compactBtnTunerMute->isChecked() != muted) { m_compactBtnTunerMute->blockSignals(true); m_compactBtnTunerMute->setChecked(muted); m_compactBtnTunerMute->blockSignals(false); }
    }
}
void MarshallCodeEditor::onKnobPresChanged(int val) { MarshallCodeController::instance().setPresence(val); }
void MarshallCodeEditor::onKnobResChanged(int val) { MarshallCodeController::instance().setResonance(val); }

void MarshallCodeEditor::onKnobPreFxP1Changed(int val) { MarshallCodeController::instance().setPreFxP1(val); }
void MarshallCodeEditor::onKnobPreFxP2Changed(int val) { MarshallCodeController::instance().setPreFxP2(val); }
void MarshallCodeEditor::onKnobPreFxP3Changed(int val) { MarshallCodeController::instance().setPreFxP3(val); }
void MarshallCodeEditor::onKnobPreFxP4Changed(int val) { MarshallCodeController::instance().setPreFxP4(val); }

void MarshallCodeEditor::onKnobModSpeedChanged(int val) { MarshallCodeController::instance().setModSpeed(val); }
void MarshallCodeEditor::onKnobModDepthChanged(int val) { MarshallCodeController::instance().setModDepth(val); }
void MarshallCodeEditor::onKnobModToneChanged(int val) { MarshallCodeController::instance().setModTone(val); }
void MarshallCodeEditor::onKnobModRegenChanged(int val) { MarshallCodeController::instance().setModRegen(val); }

void MarshallCodeEditor::onKnobDelayTimeChanged(int val) { MarshallCodeController::instance().setDelayTime(val); }
void MarshallCodeEditor::onKnobDelayFeedbackChanged(int val) { MarshallCodeController::instance().setDelayFeedback(val); }
void MarshallCodeEditor::onKnobDelayFreqChanged(int val) { MarshallCodeController::instance().setDelayFrequency(val); }
void MarshallCodeEditor::onKnobDelayLevelChanged(int val) { MarshallCodeController::instance().setDelayLevel(val); }

void MarshallCodeEditor::onKnobRevDecayChanged(int val) { MarshallCodeController::instance().setReverbDecay(val); }
void MarshallCodeEditor::onKnobRevPreDelayChanged(int val) { MarshallCodeController::instance().setReverbPreDelay(val); }
void MarshallCodeEditor::onKnobRevToneChanged(int val) { MarshallCodeController::instance().setReverbTone(val); }
void MarshallCodeEditor::onKnobRevLevelChanged(int val) { MarshallCodeController::instance().setReverbLevel(val); }

void MarshallCodeEditor::onMasterVolumeChanged(int val)
{
    MarshallCodeController::instance().setMasterVolume(val);
    if (m_sliderMasterVol && m_sliderMasterVol->value() != val) {
        m_sliderMasterVol->blockSignals(true);
        m_sliderMasterVol->setValue(val);
        m_sliderMasterVol->blockSignals(false);
    }
    if (m_compactKnobMaster && m_compactKnobMaster->value() != val) {
        m_compactKnobMaster->blockSignals(true);
        m_compactKnobMaster->setValue(val);
        m_compactKnobMaster->blockSignals(false);
    }
}

void MarshallCodeEditor::onTapTempoClicked()
{
    MarshallCodeController::instance().triggerTapTempo();
}

void MarshallCodeEditor::onTunerMuteToggled(bool muted)
{
    MarshallCodeController::instance().setTunerEnabled(muted);
    if (m_btnTunerMute && m_btnTunerMute->isChecked() != muted) {
        m_btnTunerMute->blockSignals(true);
        m_btnTunerMute->setChecked(muted);
        m_btnTunerMute->blockSignals(false);
    }
    if (m_compactBtnTunerMute && m_compactBtnTunerMute->isChecked() != muted) {
        m_compactBtnTunerMute->blockSignals(true);
        m_compactBtnTunerMute->setChecked(muted);
        m_compactBtnTunerMute->blockSignals(false);
    }
}

// ---------------------------------------------------------------------------
// Library & Community Tables
// ---------------------------------------------------------------------------
void MarshallCodeEditor::populateFactoryPresetsTable()
{
    const auto &presets = MarshallCodeController::instance().factoryPresets();
    m_tableFactory->setRowCount(static_cast<int>(presets.size()));

    for (size_t i = 0; i < presets.size(); ++i) {
        const auto &p = presets[i];
        auto *itemSlot = new QTableWidgetItem(QString("[%1]").arg(static_cast<int>(i), 2, 10, QChar('0')));
        itemSlot->setTextAlignment(Qt::AlignCenter);
        itemSlot->setForeground(QColor(250, 204, 21));

        auto *itemName = new QTableWidgetItem(p.name);
        itemName->setFont(QFont("Segoe UI", 9, QFont::Bold));

        auto *itemCat = new QTableWidgetItem(p.category);
        auto *itemAmp = new QTableWidgetItem(p.ampModel);

        m_tableFactory->setItem(static_cast<int>(i), 0, itemSlot);
        m_tableFactory->setItem(static_cast<int>(i), 1, itemName);
        m_tableFactory->setItem(static_cast<int>(i), 2, itemCat);
        m_tableFactory->setItem(static_cast<int>(i), 3, itemAmp);
    }
}

void MarshallCodeEditor::populateCommunityPatchesTable(const QString &filter)
{
    const auto &patches = MarshallCodeController::instance().communityPatches();
    m_tableCommunity->setRowCount(0);

    QString filterLower = filter.trimmed().toLower();
    int row = 0;

    for (const auto &patch : patches) {
        if (!filterLower.isEmpty()) {
            bool matches = patch.title.toLower().contains(filterLower) ||
                           patch.artist.toLower().contains(filterLower) ||
                           patch.id.contains(filterLower);
            if (!matches) continue;
        }

        m_tableCommunity->insertRow(row);

        auto *itemId = new QTableWidgetItem(QString("#%1").arg(patch.id));
        itemId->setTextAlignment(Qt::AlignCenter);
        itemId->setForeground(QColor(250, 204, 21));

        auto *itemArtist = new QTableWidgetItem(patch.artist.isEmpty() ? "Comunidad" : patch.artist);
        itemArtist->setForeground(QColor(212, 175, 55));

        auto *itemTitle = new QTableWidgetItem(patch.title);
        itemTitle->setFont(QFont("Segoe UI", 9, QFont::Bold));

        auto *btnLoad = new QPushButton("⚡ PROBAR", this);
        btnLoad->setCursor(Qt::PointingHandCursor);
        btnLoad->setStyleSheet("background-color: #15803D; color: #FFFFFF; border-radius: 2px; font-size: 8px; font-weight: bold; padding: 2px 6px;");
        QString pid = patch.id;
        connect(btnLoad, &QPushButton::clicked, this, [this, pid]() {
            m_patchUrlEdit->setText(pid);
            onSendPatchFromUrlClicked();
        });

        m_tableCommunity->setItem(row, 0, itemId);
        m_tableCommunity->setItem(row, 1, itemArtist);
        m_tableCommunity->setItem(row, 2, itemTitle);
        m_tableCommunity->setCellWidget(row, 3, btnLoad);

        row++;
        if (row >= 250) break; // Display top 250 matching entries for ultra responsiveness
    }
}

void MarshallCodeEditor::onSearchFilterChanged(const QString &text)
{
    populateCommunityPatchesTable(text);
}

void MarshallCodeEditor::onFactorySlotDoubleClicked(int row, int)
{
    onPresetSelected(row);
    switchView(0);
}

void MarshallCodeEditor::onCommunityPatchDoubleClicked(int row, int)
{
    auto *idItem = m_tableCommunity->item(row, 0);
    if (!idItem) return;
    QString id = idItem->text().remove('#');
    m_patchUrlEdit->setText(id);
    onSendPatchFromUrlClicked();
}

void MarshallCodeEditor::onSendPatchFromUrlClicked()
{
    QString input = m_patchUrlEdit->text().trimmed();
    if (input.isEmpty()) {
        m_patchStatusLabel->setText("Ingresa una URL o ID de patch válido.");
        m_patchStatusLabel->setStyleSheet("color: #EF4444; font-size: 9px;");
        return;
    }

    m_btnSendPatch->setEnabled(false);
    m_patchStatusLabel->setText("Descargando y transmitiendo comandos al CODE 50...");
    m_patchStatusLabel->setStyleSheet("color: #FACC15; font-size: 9px;");

    MarshallCodeController::instance().fetchAndApplyPatch(input, [this](bool ok, const QString &msg) {
        m_btnSendPatch->setEnabled(true);
        m_patchStatusLabel->setText(msg);
        m_patchStatusLabel->setStyleSheet(ok ? "color: #4ADE80; font-size: 9px; font-weight: bold;"
                                             : "color: #EF4444; font-size: 9px; font-weight: bold;");
    });
}

void MarshallCodeEditor::onSavePatchFromUrlClicked()
{
    QString input = m_patchUrlEdit->text().trimmed();
    int slot = m_saveSlotSpin->value();

    m_btnSavePatch->setEnabled(false);
    m_patchStatusLabel->setText(QString("Guardando patch en el slot [%1] del amplificador...").arg(slot));

    MarshallCodeController::instance().savePatchToAmp(input, slot, [this, slot](bool ok, const QString &msg) {
        m_btnSavePatch->setEnabled(true);
        m_patchStatusLabel->setText(msg);
        m_patchStatusLabel->setStyleSheet(ok ? "color: #4ADE80; font-size: 9px; font-weight: bold;"
                                             : "color: #EF4444; font-size: 9px; font-weight: bold;");
        if (ok) {
            onPresetSelected(slot);
        }
    });
}

void MarshallCodeEditor::onSendCasiopeaClicked()
{
    m_patchUrlEdit->setText("12591");
    onSendPatchFromUrlClicked();
    onPresetSelected(0);
}
