#include "daw-channel-strip.hpp"
#include "daw-insert-rack.hpp"
#include "daw-meter-widget.hpp"
#include "marshall-code-editor.hpp"
#include "daw-fader-math.hpp"
#include "daw-main-workspace.hpp"

#include <QColorDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QMouseEvent>
#include <QMenu>
#include <QPointer>
#include <cmath>
#include <algorithm>

static inline float faderPosToMul(int pos) { return dawFaderPosToMul(pos); }
static inline int mulToFaderPos(float mul) { return dawMulToFaderPos(mul); }

DAWChannelStrip::DAWChannelStrip(obs_source_t *source, int channelIndex, QWidget *parent)
    : QFrame(parent)
    , m_source(source)
    , m_channelIndex(channelIndex)
{
    setObjectName("DAWChannelStrip");
    setFixedWidth(130);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    setFocusPolicy(Qt::ClickFocus);

    if (m_source) {
        obs_source_get_ref(m_source);
    }

    // Multi-color grouping cycle
    static const QColor s_defaultColors[] = {
        QColor("#E53935"), QColor("#E53935"), // Red
        QColor("#FB8C00"), QColor("#FB8C00"), // Orange
        QColor("#8E24AA"), QColor("#8E24AA"), // Purple
        QColor("#00ACC1"), QColor("#00ACC1"), // Cyan
        QColor("#43A047"), QColor("#43A047"), // Green
        QColor("#FDD835"), QColor("#FDD835"), // Gold
        QColor("#D81B60"), QColor("#D81B60"), // Magenta
        QColor("#3949AB"), QColor("#3949AB"), // Indigo
        QColor("#00D4FF"), QColor("#00D4FF")  // Sky Blue
    };
    int colorIdx = (channelIndex - 1) % (sizeof(s_defaultColors) / sizeof(s_defaultColors[0]));
    if (colorIdx < 0) colorIdx = 0;
    m_channelColor = s_defaultColors[colorIdx];

    // Check if color was persisted in private settings
    if (m_source) {
        obs_data_t *priv = obs_source_get_private_settings(m_source);
        if (priv) {
            const char *savedColor = obs_data_get_string(priv, "daw_track_color");
            if (savedColor && *savedColor) {
                m_channelColor = QColor(savedColor);
            }
            obs_data_release(priv);
        }
    }

    initUI();
    hookSourceSignals();
    refreshFromSource();
}

DAWChannelStrip::~DAWChannelStrip()
{
    prepareForRemoval();
}

void DAWChannelStrip::prepareForRemoval()
{
    blockSignals(true);
    unhookSourceSignals();
    if (m_meterWidget) {
        m_meterWidget->detachSource();
    }
    if (m_insertRack) {
        m_insertRack->detachSource();
    }
    if (m_source) {
        obs_source_release(m_source);
        m_source = nullptr;
    }
}

void DAWChannelStrip::setSelected(bool selected)
{
    if (m_isSelected == selected) return;
    m_isSelected = selected;
    setProperty("selected", selected);
    if (selected) {
        setStyleSheet(
            "QFrame#DAWChannelStrip {"
            "    background-color: #172433;"
            "    border: 2px solid #00D4FF;"
            "    margin: 0px 1px;"
            "}"
        );
    } else {
        setStyleSheet("");
    }
    style()->unpolish(this);
    style()->polish(this);
    update();
}

void DAWChannelStrip::initUI()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(3, 4, 3, 4);
    mainLayout->setSpacing(4);

    // 1. Header Frame
    m_headerFrame = new QFrame(this);
    m_headerFrame->setObjectName("DAWTrackHeader");
    auto *headerLayout = new QVBoxLayout(m_headerFrame);
    headerLayout->setContentsMargins(2, 2, 2, 2);
    headerLayout->setSpacing(2);

    auto *topHeaderRow = new QHBoxLayout();
    topHeaderRow->setContentsMargins(0, 0, 0, 0);
    topHeaderRow->setSpacing(3);

    // Clickable Color Tag (opens QColorDialog)
    m_colorTag = new QPushButton(this);
    m_colorTag->setObjectName("DAWColorTag");
    m_colorTag->setFixedSize(14, 14);
    m_colorTag->setCursor(Qt::PointingHandCursor);
    m_colorTag->setToolTip("Elegir color de la pista (Color Picker)");
    connect(m_colorTag, &QPushButton::clicked, this, &DAWChannelStrip::onColorTagClicked);
    topHeaderRow->addWidget(m_colorTag);

    m_trackIndexLabel = new QLabel(QString("CH %1").arg(m_channelIndex, 2, 10, QChar('0')), this);
    m_trackIndexLabel->setObjectName("DAWTrackIndex");
    topHeaderRow->addWidget(m_trackIndexLabel);

    topHeaderRow->addStretch();

    m_typeBadge = new QLabel("AUDIO", this);
    m_typeBadge->setObjectName("DAWSourceTypeBadge");
    topHeaderRow->addWidget(m_typeBadge);

    // Remove / Delete Source Button
    m_btnDelete = new QPushButton("✕", this);
    m_btnDelete->setObjectName("DAWBtnDeleteSource");
    m_btnDelete->setFixedSize(14, 14);
    m_btnDelete->setCursor(Qt::PointingHandCursor);
    m_btnDelete->setToolTip("Eliminar esta entrada de audio");
    m_btnDelete->setStyleSheet("background-color: #2D1418; color: #FFA2B0; border: 1px solid #5C1D24; border-radius: 2px; font-size: 8px; font-weight: bold; padding: 0px;");
    connect(m_btnDelete, &QPushButton::clicked, this, &DAWChannelStrip::onDeleteSourceClicked);
    topHeaderRow->addWidget(m_btnDelete);

    headerLayout->addLayout(topHeaderRow);

    // Track Name Row (in-place text edit + rename prompt button)
    auto *nameRow = new QHBoxLayout();
    nameRow->setContentsMargins(0, 0, 0, 0);
    nameRow->setSpacing(2);

    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setObjectName("DAWTrackNameEdit");
    m_nameEdit->setToolTip("Doble clic o clic en el lápiz para renombrar");
    connect(m_nameEdit, &QLineEdit::editingFinished, this, &DAWChannelStrip::onTrackNameEdited);
    nameRow->addWidget(m_nameEdit, 1);

    m_btnRename = new QPushButton("✎", this);
    m_btnRename->setFixedSize(14, 14);
    m_btnRename->setCursor(Qt::PointingHandCursor);
    m_btnRename->setToolTip("Renombrar pista");
    m_btnRename->setStyleSheet("background-color: transparent; color: #64748B; border: none; font-size: 10px;");
    connect(m_btnRename, &QPushButton::clicked, this, &DAWChannelStrip::onRenameClicked);
    nameRow->addWidget(m_btnRename);

    headerLayout->addLayout(nameRow);

    // Marshall CODE 50 quick link button (visible when Marshall device detected)
    m_btnMarshallFX = new QPushButton("⚡ CODE 50 FX", this);
    m_btnMarshallFX->setStyleSheet("background-color: #33240F; color: #FACC15; border: 1px solid #CA8A04; border-radius: 2px; font-weight: bold; font-size: 8px; padding: 2px;");
    m_btnMarshallFX->setCursor(Qt::PointingHandCursor);
    m_btnMarshallFX->setVisible(false);
    connect(m_btnMarshallFX, &QPushButton::clicked, this, &DAWChannelStrip::onMarshallCodeClicked);
    headerLayout->addWidget(m_btnMarshallFX);

    mainLayout->addWidget(m_headerFrame);

    // 2. Inline Insert Rack (8 slots)
    m_insertRack = new DAWInsertRack(this);
    if (m_source) {
        m_insertRack->attachSource(m_source);
    }
    mainLayout->addWidget(m_insertRack);

    // 3. Channel Controls (Polarity, Pan, Sync)
    auto *controlsFrame = new QFrame(this);
    controlsFrame->setObjectName("DAWControlsSection");
    auto *controlsLayout = new QVBoxLayout(controlsFrame);
    controlsLayout->setContentsMargins(2, 2, 2, 2);
    controlsLayout->setSpacing(3);

    auto *panRow = new QHBoxLayout();
    panRow->setContentsMargins(0, 0, 0, 0);
    panRow->setSpacing(2);

    m_btnPolarity = new QPushButton("Ø", this);
    m_btnPolarity->setObjectName("DAWBtnPolarity");
    m_btnPolarity->setToolTip("Invert Polarity (Phase Flip)");
    panRow->addWidget(m_btnPolarity);
    connect(m_btnPolarity, &QPushButton::clicked, this, &DAWChannelStrip::onPolarityClicked);

    m_panSlider = new QSlider(Qt::Horizontal, this);
    m_panSlider->setObjectName("DAWPanSlider");
    m_panSlider->setRange(0, 1000);
    m_panSlider->setValue(500);
    m_panSlider->setToolTip("Pan / Balance (Double-click to center)");
    panRow->addWidget(m_panSlider);
    connect(m_panSlider, &QSlider::valueChanged, this, &DAWChannelStrip::onPanSliderChanged);

    m_panLabel = new QLabel("C", this);
    m_panLabel->setObjectName("DAWPanLabel");
    m_panLabel->setFixedWidth(20);
    m_panLabel->setAlignment(Qt::AlignCenter);
    panRow->addWidget(m_panLabel);

    controlsLayout->addLayout(panRow);

    // Sync Offset Row
    auto *syncRow = new QHBoxLayout();
    syncRow->setContentsMargins(0, 0, 0, 0);
    syncRow->setSpacing(2);
    auto *syncLabel = new QLabel("SYNC", this);
    syncLabel->setStyleSheet("color: #64748B; font-size: 8px; font-weight: bold;");
    syncRow->addWidget(syncLabel);

    m_syncSpinBox = new QSpinBox(this);
    m_syncSpinBox->setObjectName("DAWSyncOffsetBox");
    m_syncSpinBox->setRange(-5000, 5000);
    m_syncSpinBox->setSingleStep(5);
    m_syncSpinBox->setSuffix(" ms");
    m_syncSpinBox->setToolTip("Audio Delay / Sync Offset (ms)");
    syncRow->addWidget(m_syncSpinBox, 1);
    connect(m_syncSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, &DAWChannelStrip::onSyncOffsetChanged);
    controlsLayout->addLayout(syncRow);

    // Monitoring Button
    m_btnMonitoring = new QPushButton("🎧 MON: OFF", this);
    m_btnMonitoring->setObjectName("DAWBtnMonitoring");
    m_btnMonitoring->setToolTip("Cycle: Monitor Off / Monitor Only / Monitor and Output");
    m_btnMonitoring->setCursor(Qt::PointingHandCursor);
    controlsLayout->addWidget(m_btnMonitoring);
    connect(m_btnMonitoring, &QPushButton::clicked, this, &DAWChannelStrip::onMonitoringClicked);

    // Track Matrix (1 to 6) in styled frame
    auto *matrixFrame = new QFrame(controlsFrame);
    matrixFrame->setObjectName("DAWTrackMatrixFrame");
    auto *matrixRow = new QHBoxLayout(matrixFrame);
    matrixRow->setContentsMargins(1, 1, 1, 1);
    matrixRow->setSpacing(2);
    for (int i = 1; i <= 6; ++i) {
        auto *btnTrack = new QPushButton(QString::number(i), matrixFrame);
        btnTrack->setObjectName("DAWTrackBitBtn");
        btnTrack->setCursor(Qt::PointingHandCursor);
        btnTrack->setToolTip(QString("Assign to Output Track %1").arg(i));
        connect(btnTrack, &QPushButton::clicked, this, [this, i]() {
            onTrackMatrixClicked(i);
        });
        matrixRow->addWidget(btnTrack);
        m_trackButtons.push_back(btnTrack);
    }
    controlsLayout->addWidget(matrixFrame);

    mainLayout->addWidget(controlsFrame);

    // 4. Mute & Solo Row
    auto *msRow = new QHBoxLayout();
    msRow->setContentsMargins(0, 0, 0, 0);
    msRow->setSpacing(3);

    m_btnMute = new QPushButton("MUTE", this);
    m_btnMute->setObjectName("DAWBtnMute");
    m_btnMute->setCursor(Qt::PointingHandCursor);
    m_btnMute->setToolTip("Mute Channel (M)");
    msRow->addWidget(m_btnMute);
    connect(m_btnMute, &QPushButton::clicked, this, &DAWChannelStrip::onMuteClicked);

    m_btnSolo = new QPushButton("SOLO", this);
    m_btnSolo->setObjectName("DAWBtnSolo");
    m_btnSolo->setCursor(Qt::PointingHandCursor);
    m_btnSolo->setToolTip("Solo Channel (S)");
    msRow->addWidget(m_btnSolo);
    connect(m_btnSolo, &QPushButton::clicked, this, &DAWChannelStrip::onSoloClicked);

    mainLayout->addLayout(msRow);

    // 5. Vertical Fader & Meter Section (100mm studio fader travel)
    auto *faderMeterLayout = new QHBoxLayout();
    faderMeterLayout->setContentsMargins(0, 0, 0, 0);
    faderMeterLayout->setSpacing(4);

    m_meterWidget = new DAWMeterWidget(this);
    m_meterWidget->setFixedWidth(20);
    m_meterWidget->setMinimumHeight(130);
    m_meterWidget->setStereo(true);
    if (m_source) {
        m_meterWidget->attachSource(m_source);
    }
    faderMeterLayout->addWidget(m_meterWidget);

    m_faderSlider = new QSlider(Qt::Vertical, this);
    m_faderSlider->setObjectName("DAWFaderSlider");
    m_faderSlider->setRange(0, 1000);
    m_faderSlider->setValue(750); // 0.0 dB
    m_faderSlider->setMinimumHeight(130);
    m_faderSlider->setCursor(Qt::SizeVerCursor);
    m_faderSlider->setToolTip("Volume Fader (Double-click: 0 dB)");
    faderMeterLayout->addWidget(m_faderSlider, 1, Qt::AlignHCenter);
    connect(m_faderSlider, &QSlider::valueChanged, this, &DAWChannelStrip::onFaderSliderChanged);

    mainLayout->addLayout(faderMeterLayout, 1);

    // 6. Digital dB Readout Label
    m_faderDbLabel = new QLabel("0.0 dB", this);
    m_faderDbLabel->setObjectName("DAWFaderDbReadout");
    m_faderDbLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(m_faderDbLabel);

    m_headerFrame->installEventFilter(this);
    m_trackIndexLabel->installEventFilter(this);
    m_typeBadge->installEventFilter(this);
    m_faderDbLabel->installEventFilter(this);
    controlsFrame->installEventFilter(this);
    if (m_panLabel) m_panLabel->installEventFilter(this);
    if (m_meterWidget) m_meterWidget->installEventFilter(this);

    applyTrackColor(m_channelColor, false);
}

void DAWChannelStrip::detectHardwareType(const QString &sourceName, const QString &sourceId)
{
    QString name = sourceName.toLower();
    QString id = sourceId.toLower();

    if (name.contains("marshall") || name.contains("code") || id.contains("code")) {
        m_typeBadge->setText("CODE 50");
        m_typeBadge->setStyleSheet("color: #FACC15; font-weight: 800;");
        m_btnMarshallFX->setVisible(true);
        m_isMarshallDevice = true;
        applyTrackColor(QColor("#D4AF37"), false);
    } else if (name.contains("mr18") || name.contains("xr18") || name.contains("x32") || name.contains("midas") || name.contains("behringer")) {
        m_typeBadge->setText("MR18");
        m_typeBadge->setStyleSheet("color: #00D4FF; font-weight: 800;");
    } else if (name.contains("scarlett") || name.contains("focusrite")) {
        m_typeBadge->setText("SCARLETT");
        m_typeBadge->setStyleSheet("color: #EF4444; font-weight: 800;");
    } else if (id.contains("wasapi_input")) {
        m_typeBadge->setText("INPUT");
        m_typeBadge->setStyleSheet("color: #A3E635; font-weight: 800;");
    } else if (id.contains("wasapi_output")) {
        m_typeBadge->setText("DESK");
        m_typeBadge->setStyleSheet("color: #F472B6; font-weight: 800;");
    } else {
        m_typeBadge->setText("AUDIO");
        m_typeBadge->setStyleSheet("color: #94A3B8; font-weight: 800;");
    }
}

void DAWChannelStrip::onMarshallCodeClicked()
{
    MarshallCodeEditor::openGlobalEditor();
}

void DAWChannelStrip::setChannelIndex(int index)
{
    m_channelIndex = index;
    if (m_trackIndexLabel) {
        m_trackIndexLabel->setText(QString("CH %1").arg(index, 2, 10, QChar('0')));
    }
}

void DAWChannelStrip::applyTrackColor(const QColor &color, bool saveToSettings)
{
    m_channelColor = color;
    m_colorTag->setStyleSheet(QString("background-color: %1; border: 1px solid rgba(255,255,255,0.4); border-radius: 2px;").arg(color.name()));
    m_headerFrame->setStyleSheet(QString("QFrame#DAWTrackHeader { border-left: 3px solid %1; }").arg(color.name()));

    if (saveToSettings && m_source) {
        obs_data_t *priv = obs_source_get_private_settings(m_source);
        if (priv) {
            obs_data_set_string(priv, "daw_track_color", color.name().toUtf8().constData());
            obs_data_release(priv);
        }
        emit colorChanged(m_source, color);
    }
}

void DAWChannelStrip::onColorTagClicked()
{
    QColor c = QColorDialog::getColor(m_channelColor, this, tr("Seleccionar Color del Canal"), QColorDialog::ShowAlphaChannel);
    if (c.isValid()) {
        applyTrackColor(c, true);
    }
}

void DAWChannelStrip::onRenameClicked()
{
    if (!m_source) return;
    const char *name = obs_source_get_name(m_source);
    QString curName = QString::fromUtf8(name ? name : "");
    bool ok = false;
    QString newName = QInputDialog::getText(this, tr("Renombrar Canal"), tr("Nuevo nombre para la entrada de audio:"), QLineEdit::Normal, curName, &ok);
    if (ok && !newName.trimmed().isEmpty()) {
        m_nameEdit->setText(newName.trimmed());
        onTrackNameEdited();
    }
}

void DAWChannelStrip::onDeleteSourceClicked()
{
    if (!m_source) return;
    const char *name = obs_source_get_name(m_source);
    QString srcName = QString::fromUtf8(name ? name : "esta pista");

    auto reply = QMessageBox::question(
        this,
        tr("Eliminar Entrada de Audio"),
        tr("¿Estás seguro de que deseas eliminar la entrada de audio \"%1\"?\nEsta acción no se puede deshacer.").arg(srcName),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );

    if (reply == QMessageBox::Yes) {
        obs_source_t *s = m_source;
        if (s) {
            obs_source_get_ref(s);
            prepareForRemoval();
            obs_source_remove(s);
            emit deleteRequested(s);
            obs_source_release(s);
        }
    }
}

void DAWChannelStrip::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        emit stripClicked(this, event->modifiers());
    }
    QFrame::mousePressEvent(event);
}

bool DAWChannelStrip::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        auto *mouseEv = static_cast<QMouseEvent *>(event);
        if (mouseEv->button() == Qt::LeftButton) {
            emit stripClicked(this, mouseEv->modifiers());
        }
    }
    return QFrame::eventFilter(obj, event);
}

void DAWChannelStrip::keyPressEvent(QKeyEvent *event)
{
    event->ignore();
    QFrame::keyPressEvent(event);
}

void DAWChannelStrip::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (m_faderSlider && m_faderSlider->rect().contains(m_faderSlider->mapFrom(this, event->pos()))) {
        m_faderSlider->setValue(750); // 0.0 dB
        return;
    }
    if (m_panSlider && m_panSlider->rect().contains(m_panSlider->mapFrom(this, event->pos()))) {
        m_panSlider->setValue(500); // Center Pan
        return;
    }
    if (m_nameEdit && m_nameEdit->rect().contains(m_nameEdit->mapFrom(this, event->pos()))) {
        onRenameClicked();
        return;
    }
    QFrame::mouseDoubleClickEvent(event);
}

void DAWChannelStrip::refreshFromSource()
{
    if (!m_source) return;

    m_updatingFromSignal.store(true);

    const char *name = obs_source_get_name(m_source);
    const char *id = obs_source_get_id(m_source);
    QString nameStr = QString::fromUtf8(name);
    QString idStr = QString::fromUtf8(id);

    m_nameEdit->setText(nameStr);
    detectHardwareType(nameStr, idStr);

    // Load saved color if present
    obs_data_t *priv = obs_source_get_private_settings(m_source);
    if (priv) {
        const char *savedColor = obs_data_get_string(priv, "daw_track_color");
        if (savedColor && *savedColor) {
            applyTrackColor(QColor(savedColor), false);
        }
        obs_data_release(priv);
    }

    float vol = obs_source_get_volume(m_source);
    float masterMul = DAWMainWorkspace::masterGainMul();
    float userMul = vol;
    if (!DAWMainWorkspace::masterMuted() && masterMul > 1e-4f) {
        userMul = vol / masterMul;
    }
    m_userMul = userMul;
    m_lastAppliedObsMul.store(vol);
    m_faderSlider->setValue(mulToFaderPos(userMul));
    updateVolumeDisplay(userMul);

    bool muted = obs_source_muted(m_source);
    m_btnMute->setProperty("active", muted);
    style()->unpolish(m_btnMute);
    style()->polish(m_btnMute);

    float balance = obs_source_get_balance_value(m_source);
    m_panSlider->setValue(static_cast<int>(balance * 1000.0f));
    int panVal = static_cast<int>(balance * 100.0f);
    if (panVal == 50) m_panLabel->setText("C");
    else if (panVal < 50) m_panLabel->setText(QString("L%1").arg((50 - panVal) * 2));
    else m_panLabel->setText(QString("R%1").arg((panVal - 50) * 2));

    int64_t syncNs = obs_source_get_sync_offset(m_source);
    m_syncSpinBox->setValue(static_cast<int>(syncNs / 1000000LL));

    bool monEnabled = obs_source_get_monitoring_enabled(m_source);
    updateMonitoringButton(monEnabled ? OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT : OBS_MONITORING_TYPE_NONE);

    uint32_t mixers = obs_source_get_audio_mixers(m_source);
    updateTrackMatrixUI(mixers);

    m_updatingFromSignal.store(false);
}

void DAWChannelStrip::updateVolumeDisplay(float volMul)
{
    if (volMul <= 1e-4f) {
        m_faderDbLabel->setText("-inf dB");
    } else {
        float db = 20.0f * std::log10(volMul);
        m_faderDbLabel->setText(QString("%1%2 dB")
            .arg(db >= 0.05f ? "+" : "")
            .arg(db, 0, 'f', 1));
    }
}

void DAWChannelStrip::updateMonitoringButton(obs_monitoring_type type)
{
    if (type == OBS_MONITORING_TYPE_NONE) {
        m_btnMonitoring->setText("🎧 MON: OFF");
        m_btnMonitoring->setProperty("monType", "none");
    } else if (type == OBS_MONITORING_TYPE_MONITOR_ONLY) {
        m_btnMonitoring->setText("🎧 MON ONLY");
        m_btnMonitoring->setProperty("monType", "mon_only");
    } else {
        m_btnMonitoring->setText("🎧 MON + OUT");
        m_btnMonitoring->setProperty("monType", "mon_and_out");
    }
    style()->unpolish(m_btnMonitoring);
    style()->polish(m_btnMonitoring);
}

void DAWChannelStrip::updateTrackMatrixUI(uint32_t mixers)
{
    for (size_t i = 0; i < m_trackButtons.size(); ++i) {
        bool active = (mixers & (1 << i)) != 0;
        m_trackButtons[i]->setProperty("active", active);
        style()->unpolish(m_trackButtons[i]);
        style()->polish(m_trackButtons[i]);
    }
}

void DAWChannelStrip::onTrackNameEdited()
{
    if (!m_source) return;
    QString newName = m_nameEdit->text().trimmed();
    if (!newName.isEmpty()) {
        obs_source_set_name(m_source, newName.toUtf8().constData());
        detectHardwareType(newName, QString::fromUtf8(obs_source_get_id(m_source)));
        emit nameChanged(this, newName);
    }
}

void DAWChannelStrip::onPolarityClicked()
{
    if (!m_source) return;

    obs_source_t *existingFilter = obs_source_get_filter_by_name(m_source, "DAW Invert Polarity");
    if (existingFilter) {
        bool en = obs_source_enabled(existingFilter);
        obs_source_set_enabled(existingFilter, !en);
        m_btnPolarity->setProperty("active", !en);
        obs_source_release(existingFilter);
    } else {
        obs_data_t *settings = obs_data_create();
        obs_data_set_double(settings, "gain_db", 0.0);
        obs_source_t *newFilter = obs_source_create("gain_filter", "DAW Invert Polarity", settings, nullptr);
        obs_data_release(settings);
        if (newFilter) {
            obs_source_filter_add(m_source, newFilter);
            obs_source_release(newFilter);
            m_btnPolarity->setProperty("active", true);
        }
    }
    style()->unpolish(m_btnPolarity);
    style()->polish(m_btnPolarity);
}

void DAWChannelStrip::onPanSliderChanged(int value)
{
    if (m_updatingFromSignal || !m_source) return;

    float balance = static_cast<float>(value) / 1000.0f;
    obs_source_set_balance_value(m_source, balance);

    int panVal = value / 10;
    if (panVal == 50) m_panLabel->setText("C");
    else if (panVal < 50) m_panLabel->setText(QString("L%1").arg((50 - panVal) * 2));
    else m_panLabel->setText(QString("R%1").arg((panVal - 50) * 2));
}

void DAWChannelStrip::onSyncOffsetChanged(int ms)
{
    if (m_updatingFromSignal || !m_source) return;
    int64_t ns = static_cast<int64_t>(ms) * 1000000LL;
    obs_source_set_sync_offset(m_source, ns);
}

void DAWChannelStrip::onMonitoringClicked()
{
    if (!m_source) return;

    bool currentEnabled = obs_source_get_monitoring_enabled(m_source);
    bool nextEnabled = !currentEnabled;
    obs_source_set_monitoring_enabled(m_source, nextEnabled);
    updateMonitoringButton(nextEnabled ? OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT : OBS_MONITORING_TYPE_NONE);
}

void DAWChannelStrip::onTrackMatrixClicked(int trackNumber)
{
    if (!m_source || trackNumber < 1 || trackNumber > 6) return;

    uint32_t currentMixers = obs_source_get_audio_mixers(m_source);
    uint32_t bit = (1 << (trackNumber - 1));
    uint32_t newMixers = currentMixers ^ bit;

    obs_source_set_audio_mixers(m_source, newMixers);
    updateTrackMatrixUI(newMixers);
}

void DAWChannelStrip::onMuteClicked()
{
    if (!m_source) return;
    bool current = obs_source_muted(m_source);
    obs_source_set_muted(m_source, !current);

    m_btnMute->setProperty("active", !current);
    style()->unpolish(m_btnMute);
    style()->polish(m_btnMute);
}

void DAWChannelStrip::onSoloClicked()
{
    setSoloed(!m_soloed, true);
}

void DAWChannelStrip::setSoloed(bool soloed, bool notify)
{
    if (m_soloed == soloed) return;
    m_soloed = soloed;

    m_btnSolo->setProperty("active", soloed);
    style()->unpolish(m_btnSolo);
    style()->polish(m_btnSolo);

    if (notify) {
        emit soloChanged(this, soloed);
    }
}

void DAWChannelStrip::setUserVolumeUI(float mul)
{
    if (m_inFaderChange.load()) return;
    m_userMul = mul;
    float masterMul = DAWMainWorkspace::masterGainMul();
    bool masterMuted = DAWMainWorkspace::masterMuted();
    float eff = masterMuted ? 0.0f : (mul * masterMul);
    m_lastAppliedObsMul.store(eff);
    if (m_faderSlider) {
        m_faderSlider->blockSignals(true);
        m_faderSlider->setValue(mulToFaderPos(mul));
        m_faderSlider->blockSignals(false);
    }
    updateVolumeDisplay(mul);
}

void DAWChannelStrip::applyMasterGain(float masterMul, bool masterMuted)
{
    if (!m_source) return;
    float eff = masterMuted ? 0.0f : (m_userMul * masterMul);
    m_lastAppliedObsMul.store(eff);
    obs_source_set_volume(m_source, eff);
}

void DAWChannelStrip::onFaderSliderChanged(int value)
{
    if (m_updatingFromSignal.load() || m_inSignalChange.load() || !m_source || m_inFaderChange.exchange(true)) return;

    m_userMul = faderPosToMul(value);
    updateVolumeDisplay(m_userMul);

    float masterMul = DAWMainWorkspace::masterGainMul();
    bool masterMuted = DAWMainWorkspace::masterMuted();
    float eff = masterMuted ? 0.0f : (m_userMul * masterMul);
    m_lastAppliedObsMul.store(eff);

    // Sync sister compact strip BEFORE obs_source_set_volume to pre-emptively match m_lastAppliedObsMul
    emit userVolumeChanged(m_source, m_userMul);

    obs_source_set_volume(m_source, eff);

    m_inFaderChange.store(false);
}

void DAWChannelStrip::hookSourceSignals()
{
    if (!m_source) return;
    signal_handler_t *sh = obs_source_get_signal_handler(m_source);
    if (!sh) return;

    signal_handler_connect(sh, "mute", onMuteSignal, this);
    signal_handler_connect(sh, "volume", onVolumeSignal, this);
    signal_handler_connect(sh, "rename", onRenameSignal, this);
    signal_handler_connect(sh, "audio_sync", onSyncSignal, this);
    signal_handler_connect(sh, "audio_balance", onBalanceSignal, this);
    signal_handler_connect(sh, "audio_mixers", onMixersSignal, this);
    signal_handler_connect(sh, "audio_monitoring", onMonitoringSignal, this);
    signal_handler_connect(sh, "remove", onRemoveSignal, this);
}

void DAWChannelStrip::unhookSourceSignals()
{
    if (!m_source) return;
    signal_handler_t *sh = obs_source_get_signal_handler(m_source);
    if (!sh) return;

    signal_handler_disconnect(sh, "mute", onMuteSignal, this);
    signal_handler_disconnect(sh, "volume", onVolumeSignal, this);
    signal_handler_disconnect(sh, "rename", onRenameSignal, this);
    signal_handler_disconnect(sh, "audio_sync", onSyncSignal, this);
    signal_handler_disconnect(sh, "audio_balance", onBalanceSignal, this);
    signal_handler_disconnect(sh, "audio_mixers", onMixersSignal, this);
    signal_handler_disconnect(sh, "audio_monitoring", onMonitoringSignal, this);
    signal_handler_disconnect(sh, "remove", onRemoveSignal, this);
}

void DAWChannelStrip::onMuteSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWChannelStrip *>(param);
    if (!self) return;
    bool muted = calldata_bool(data, "muted");
    QMetaObject::invokeMethod(self, [self, muted]() {
        self->m_btnMute->setProperty("active", muted);
        self->style()->unpolish(self->m_btnMute);
        self->style()->polish(self->m_btnMute);
    }, Qt::QueuedConnection);
}

void DAWChannelStrip::onVolumeSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWChannelStrip *>(param);
    if (!self) return;
    if (DAWMainWorkspace::isApplyingMasterGain()) return;

    float obsMul = static_cast<float>(calldata_float(data, "volume"));
    float lastMul = self->m_lastAppliedObsMul.load();
    if (lastMul >= 0.0f && fabsf(obsMul - lastMul) < 1e-4f) {
        return;
    }

    QMetaObject::invokeMethod(self, [self, obsMul]() {
        if (self->m_inFaderChange.load()) return;

        self->m_inSignalChange.store(true);
        float masterMul = DAWMainWorkspace::masterGainMul();
        float userMul = obsMul;
        if (!DAWMainWorkspace::masterMuted() && masterMul > 1e-4f) {
            userMul = qBound(0.0f, obsMul / masterMul, 2.0f);
        }
        self->m_userMul = userMul;
        self->m_lastAppliedObsMul.store(obsMul);
        if (self->m_faderSlider) {
            self->m_faderSlider->blockSignals(true);
            self->m_faderSlider->setValue(mulToFaderPos(userMul));
            self->m_faderSlider->blockSignals(false);
        }
        self->updateVolumeDisplay(userMul);
        self->m_inSignalChange.store(false);
    }, Qt::QueuedConnection);
}

void DAWChannelStrip::onRenameSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWChannelStrip *>(param);
    if (!self) return;
    const char *newName = calldata_string(data, "new_name");
    QString str = QString::fromUtf8(newName ? newName : "");
    QMetaObject::invokeMethod(self, [self, str]() {
        self->m_nameEdit->setText(str);
        self->detectHardwareType(str, QString::fromUtf8(obs_source_get_id(self->m_source)));
        emit self->nameChanged(self, str);
    }, Qt::QueuedConnection);
}

void DAWChannelStrip::onSyncSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWChannelStrip *>(param);
    if (!self) return;
    int64_t offset = calldata_int(data, "offset");
    QMetaObject::invokeMethod(self, [self, offset]() {
        self->m_inSignalChange.store(true);
        self->m_syncSpinBox->setValue(static_cast<int>(offset / 1000000LL));
        self->m_inSignalChange.store(false);
    }, Qt::QueuedConnection);
}

void DAWChannelStrip::onBalanceSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWChannelStrip *>(param);
    if (!self) return;
    double balance = calldata_float(data, "balance");
    QMetaObject::invokeMethod(self, [self, balance]() {
        self->m_inSignalChange.store(true);
        self->m_panSlider->setValue(static_cast<int>(balance * 1000.0));
        int panVal = static_cast<int>(balance * 100.0);
        if (panVal == 50) self->m_panLabel->setText("C");
        else if (panVal < 50) self->m_panLabel->setText(QString("L%1").arg((50 - panVal) * 2));
        else self->m_panLabel->setText(QString("R%1").arg((panVal - 50) * 2));
        self->m_inSignalChange.store(false);
    }, Qt::QueuedConnection);
}

void DAWChannelStrip::onMixersSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWChannelStrip *>(param);
    if (!self) return;
    int mixers = static_cast<int>(calldata_int(data, "mixers"));
    QMetaObject::invokeMethod(self, [self, mixers]() {
        self->updateTrackMatrixUI(static_cast<uint32_t>(mixers));
    }, Qt::QueuedConnection);
}

void DAWChannelStrip::onMonitoringSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWChannelStrip *>(param);
    if (!self) return;
    int type = static_cast<int>(calldata_int(data, "type"));
    QMetaObject::invokeMethod(self, [self, type]() {
        self->updateMonitoringButton(static_cast<obs_monitoring_type>(type));
    }, Qt::QueuedConnection);
}

void DAWChannelStrip::onRemoveSignal(void *param, calldata_t *)
{
    auto *self = static_cast<DAWChannelStrip *>(param);
    if (!self) return;
    obs_source_t *s = self->m_source;
    QMetaObject::invokeMethod(self, [self, s]() {
        emit self->deleteRequested(s);
    }, Qt::QueuedConnection);
}
