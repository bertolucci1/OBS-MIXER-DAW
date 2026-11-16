#include "daw-compact-strip.hpp"
#include "daw-meter-widget.hpp"
#include "daw-plugin-picker.hpp"
#include "marshall-code-editor.hpp"
#include "daw-fader-math.hpp"
#include "daw-main-workspace.hpp"

#include <QColorDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QMouseEvent>
#include <QFontMetrics>
#include <QPointer>
#include <algorithm>

DAWCompactStrip::DAWCompactStrip(obs_source_t *source, int channelIndex, QWidget *parent)
    : QFrame(parent)
    , m_source(source)
    , m_channelIndex(channelIndex)
{
    setObjectName("DAWCompactStrip");
    setFixedHeight(28);
    setStyleSheet("QFrame#DAWCompactStrip { background-color: #121417; border-bottom: 1px solid #1E222A; }");
    setFocusPolicy(Qt::ClickFocus);

    if (m_source) {
        obs_source_get_ref(m_source);
    }

    // Colors cycle matching full strip
    static const QColor s_defaultColors[] = {
        QColor("#E53935"), QColor("#E53935"),
        QColor("#FB8C00"), QColor("#FB8C00"),
        QColor("#8E24AA"), QColor("#8E24AA"),
        QColor("#00ACC1"), QColor("#00ACC1"),
        QColor("#43A047"), QColor("#43A047"),
        QColor("#FDD835"), QColor("#FDD835"),
        QColor("#D81B60"), QColor("#D81B60"),
        QColor("#3949AB"), QColor("#3949AB"),
        QColor("#00D4FF"), QColor("#00D4FF")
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

DAWCompactStrip::~DAWCompactStrip()
{
    prepareForRemoval();
}

void DAWCompactStrip::prepareForRemoval()
{
    blockSignals(true);
    unhookSourceSignals();
    if (m_meterWidget) {
        m_meterWidget->detachSource();
    }
    if (m_source) {
        obs_source_release(m_source);
        m_source = nullptr;
    }
}

void DAWCompactStrip::setSelected(bool selected)
{
    if (m_isSelected == selected) return;
    m_isSelected = selected;
    setProperty("selected", selected);
    if (selected) {
        setStyleSheet(
            "QFrame#DAWCompactStrip {"
            "    background-color: #172433;"
            "    border: 1px solid #00D4FF;"
            "    border-left: 4px solid #00D4FF;"
            "}"
        );
    } else {
        setStyleSheet(
            "QFrame#DAWCompactStrip {"
            "    background-color: #121417;"
            "    border-bottom: 1px solid #1E222A;"
            "}"
        );
    }
    style()->unpolish(this);
    style()->polish(this);
    update();
}

void DAWCompactStrip::initUI()
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(5);

    // 1. Clickable Color Tag (opens QColorDialog)
    m_colorTag = new QPushButton(this);
    m_colorTag->setFixedSize(10, 20);
    m_colorTag->setCursor(Qt::PointingHandCursor);
    m_colorTag->setToolTip("Elegir color de la pista (Color Picker)");
    connect(m_colorTag, &QPushButton::clicked, this, &DAWCompactStrip::onColorTagClicked);
    layout->addWidget(m_colorTag);

    // 2. Track Index Label
    m_indexLabel = new QLabel(QString("CH %1").arg(m_channelIndex, 2, 10, QChar('0')), this);
    m_indexLabel->setStyleSheet("color: #64748B; font-family: monospace; font-size: 9px; font-weight: bold;");
    m_indexLabel->setFixedWidth(34);
    layout->addWidget(m_indexLabel);

    // 3. Track Name Label (double click or pencil to rename)
    m_nameLabel = new QLabel(this);
    m_nameLabel->setStyleSheet("color: #FFFFFF; font-weight: bold; font-size: 10px;");
    m_nameLabel->setFixedWidth(110);
    m_nameLabel->setCursor(Qt::PointingHandCursor);
    m_nameLabel->setToolTip("Doble clic o clic en ✎ para renombrar");
    layout->addWidget(m_nameLabel);

    m_btnRename = new QPushButton("✎", this);
    m_btnRename->setFixedSize(14, 18);
    m_btnRename->setCursor(Qt::PointingHandCursor);
    m_btnRename->setToolTip("Renombrar pista");
    m_btnRename->setStyleSheet("background-color: transparent; color: #64748B; border: none; font-size: 10px;");
    connect(m_btnRename, &QPushButton::clicked, this, &DAWCompactStrip::onRenameClicked);
    layout->addWidget(m_btnRename);

    // 4. Source Type Badge
    m_typeBadge = new QLabel("AUDIO", this);
    m_typeBadge->setStyleSheet("background-color: #0E1013; color: #94A3B8; font-size: 8px; font-weight: 800; border-radius: 2px; padding: 1px 4px;");
    m_typeBadge->setAlignment(Qt::AlignCenter);
    m_typeBadge->setFixedWidth(46);
    layout->addWidget(m_typeBadge);

    // 5. Horizontal Fader Slider
    m_faderSlider = new QSlider(Qt::Horizontal, this);
    m_faderSlider->setRange(0, 1000);
    m_faderSlider->setValue(750); // 0 dB
    m_faderSlider->setMinimumWidth(80);
    m_faderSlider->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_faderSlider->setStyleSheet(
        "QSlider::groove:horizontal { height: 4px; background: #0E1013; border: 1px solid #252A32; border-radius: 2px; }"
        "QSlider::sub-page:horizontal { background: #00D4FF; border-radius: 2px; }"
        "QSlider::handle:horizontal { background: #E2E8F0; border: 1px solid #FFFFFF; width: 10px; margin: -5px 0; border-radius: 2px; }"
    );
    m_faderSlider->setToolTip("Volumen del Canal (Doble clic: 0.0 dB)");
    layout->addWidget(m_faderSlider, 1);
    connect(m_faderSlider, &QSlider::valueChanged, this, &DAWCompactStrip::onFaderChanged);

    // 6. Integrated Horizontal VU Meter
    m_meterWidget = new DAWMeterWidget(this);
    m_meterWidget->setOrientation(Qt::Horizontal);
    m_meterWidget->setFixedWidth(85);
    m_meterWidget->setFixedHeight(14);
    if (m_source) {
        m_meterWidget->attachSource(m_source);
    }
    layout->addWidget(m_meterWidget);

    // 7. Digital dB Readout Label
    m_dbLabel = new QLabel("0.0 dB", this);
    m_dbLabel->setStyleSheet("color: #94A3B8; font-family: monospace; font-size: 9px;");
    m_dbLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_dbLabel->setFixedWidth(42);
    layout->addWidget(m_dbLabel);

    // 8. Compact FX Button [FX: N]
    m_btnFX = new QPushButton("FX: 0", this);
    m_btnFX->setFixedSize(38, 20);
    m_btnFX->setCursor(Qt::PointingHandCursor);
    m_btnFX->setStyleSheet("background-color: #1E222A; color: #64748B; border: 1px solid #333946; font-weight: bold; font-size: 8px; border-radius: 2px; padding: 0;");
    m_btnFX->setToolTip("Insert FX Slots & VST Plugins");
    layout->addWidget(m_btnFX);
    connect(m_btnFX, &QPushButton::clicked, this, &DAWCompactStrip::onFXClicked);

    // 9. Compact Mute Button [M]
    m_btnMute = new QPushButton("M", this);
    m_btnMute->setFixedSize(20, 20);
    m_btnMute->setCursor(Qt::PointingHandCursor);
    m_btnMute->setStyleSheet("background-color: #1E222A; color: #94A3B8; border: 1px solid #333946; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
    m_btnMute->setToolTip("Mute Channel (M)");
    layout->addWidget(m_btnMute);
    connect(m_btnMute, &QPushButton::clicked, this, &DAWCompactStrip::onMuteClicked);

    // 10. Compact Solo Button [S]
    m_btnSolo = new QPushButton("S", this);
    m_btnSolo->setFixedSize(20, 20);
    m_btnSolo->setCursor(Qt::PointingHandCursor);
    m_btnSolo->setStyleSheet("background-color: #1E222A; color: #94A3B8; border: 1px solid #333946; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
    m_btnSolo->setToolTip("Solo Channel (S)");
    layout->addWidget(m_btnSolo);
    connect(m_btnSolo, &QPushButton::clicked, this, &DAWCompactStrip::onSoloClicked);

    // 11. Compact Monitoring Button [🎧]
    m_btnMon = new QPushButton("🎧", this);
    m_btnMon->setFixedSize(22, 20);
    m_btnMon->setCursor(Qt::PointingHandCursor);
    m_btnMon->setStyleSheet("background-color: #1E222A; color: #64748B; border: 1px solid #333946; font-size: 10px; border-radius: 2px; padding: 0;");
    m_btnMon->setToolTip("Audio Monitoring (Off / Mon Only / Mon + Out)");
    layout->addWidget(m_btnMon);
    connect(m_btnMon, &QPushButton::clicked, this, &DAWCompactStrip::onMonitoringClicked);

    // 12. Marshall CODE Shortcut Button [🎸] (hidden until Marshall device detected)
    m_btnMarshall = new QPushButton("🎸", this);
    m_btnMarshall->setFixedSize(22, 20);
    m_btnMarshall->setCursor(Qt::PointingHandCursor);
    m_btnMarshall->setStyleSheet("background-color: #33240F; color: #FACC15; border: 1px solid #CA8A04; font-size: 10px; border-radius: 2px; padding: 0;");
    m_btnMarshall->setToolTip("Open Marshall CODE 50 Gateway");
    m_btnMarshall->setVisible(false);
    layout->addWidget(m_btnMarshall);
    connect(m_btnMarshall, &QPushButton::clicked, this, &DAWCompactStrip::onMarshallClicked);

    // 13. Remove / Delete Source Button [✕]
    m_btnDelete = new QPushButton("✕", this);
    m_btnDelete->setFixedSize(18, 20);
    m_btnDelete->setCursor(Qt::PointingHandCursor);
    m_btnDelete->setToolTip("Eliminar esta entrada de audio");
    m_btnDelete->setStyleSheet("background-color: #2D1418; color: #FFA2B0; border: 1px solid #5C1D24; border-radius: 2px; font-weight: bold; font-size: 9px; padding: 0;");
    layout->addWidget(m_btnDelete);
    connect(m_btnDelete, &QPushButton::clicked, this, &DAWCompactStrip::onDeleteClicked);

    m_indexLabel->installEventFilter(this);
    m_nameLabel->installEventFilter(this);
    m_typeBadge->installEventFilter(this);
    m_dbLabel->installEventFilter(this);
    if (m_meterWidget) m_meterWidget->installEventFilter(this);

    applyTrackColor(m_channelColor, false);
}

void DAWCompactStrip::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        emit stripClicked(this, event->modifiers());
    }
    QFrame::mousePressEvent(event);
}

bool DAWCompactStrip::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        auto *mouseEv = static_cast<QMouseEvent *>(event);
        if (mouseEv->button() == Qt::LeftButton) {
            emit stripClicked(this, mouseEv->modifiers());
        }
    }
    return QFrame::eventFilter(obj, event);
}

void DAWCompactStrip::keyPressEvent(QKeyEvent *event)
{
    event->ignore();
    QFrame::keyPressEvent(event);
}

void DAWCompactStrip::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (m_faderSlider && m_faderSlider->rect().contains(m_faderSlider->mapFrom(this, event->pos()))) {
        m_faderSlider->setValue(750); // 0.0 dB
        return;
    }
    if (m_nameLabel && m_nameLabel->rect().contains(m_nameLabel->mapFrom(this, event->pos()))) {
        onRenameClicked();
        return;
    }
    QFrame::mouseDoubleClickEvent(event);
}

void DAWCompactStrip::setChannelIndex(int index)
{
    m_channelIndex = index;
    if (m_indexLabel) {
        m_indexLabel->setText(QString("CH %1").arg(index, 2, 10, QChar('0')));
    }
}

void DAWCompactStrip::applyTrackColor(const QColor &color, bool saveToSettings)
{
    m_channelColor = color;
    m_colorTag->setStyleSheet(QString("background-color: %1; border: 1px solid rgba(255,255,255,0.4); border-radius: 2px;").arg(color.name()));

    if (saveToSettings && m_source) {
        obs_data_t *priv = obs_source_get_private_settings(m_source);
        if (priv) {
            obs_data_set_string(priv, "daw_track_color", color.name().toUtf8().constData());
            obs_data_release(priv);
        }
        emit colorChanged(m_source, color);
    }
}

void DAWCompactStrip::onColorTagClicked()
{
    QColor c = QColorDialog::getColor(m_channelColor, this, tr("Seleccionar Color del Canal"), QColorDialog::ShowAlphaChannel);
    if (c.isValid()) {
        applyTrackColor(c, true);
    }
}

void DAWCompactStrip::onRenameClicked()
{
    if (!m_source) return;
    const char *name = obs_source_get_name(m_source);
    QString curName = QString::fromUtf8(name ? name : "");
    bool ok = false;
    QString newName = QInputDialog::getText(this, tr("Renombrar Canal"), tr("Nuevo nombre para la entrada de audio:"), QLineEdit::Normal, curName, &ok);
    if (ok && !newName.trimmed().isEmpty()) {
        obs_source_set_name(m_source, newName.trimmed().toUtf8().constData());
        detectHardwareType(newName.trimmed(), QString::fromUtf8(obs_source_get_id(m_source)));
        emit nameChanged(this, newName.trimmed());
    }
}

void DAWCompactStrip::onDeleteClicked()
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

void DAWCompactStrip::refreshFromSource()
{
    if (!m_source) return;

    m_updatingFromSignal.store(true);

    const char *name = obs_source_get_name(m_source);
    const char *id = obs_source_get_id(m_source);
    QString srcName = QString::fromUtf8(name ? name : "Audio Track");
    QString srcId = QString::fromUtf8(id ? id : "");

    QFontMetrics fm(m_nameLabel->font());
    m_nameLabel->setText(fm.elidedText(srcName, Qt::ElideRight, 105));
    m_nameLabel->setToolTip(srcName);

    detectHardwareType(srcName, srcId);

    // Saved color
    obs_data_t *priv = obs_source_get_private_settings(m_source);
    if (priv) {
        const char *savedColor = obs_data_get_string(priv, "daw_track_color");
        if (savedColor && *savedColor) {
            applyTrackColor(QColor(savedColor), false);
        }
        obs_data_release(priv);
    }

    // Volume with Master Gain
    float vol = obs_source_get_volume(m_source);
    float masterMul = DAWMainWorkspace::masterGainMul();
    float userMul = vol;
    if (!DAWMainWorkspace::masterMuted() && masterMul > 1e-4f) {
        userMul = vol / masterMul;
    }
    m_userMul = userMul;
    m_lastAppliedObsMul.store(vol);
    m_faderSlider->setValue(dawMulToFaderPos(userMul));
    updateVolumeDisplay(userMul);

    // Mute
    bool muted = obs_source_muted(m_source);
    if (muted) {
        m_btnMute->setStyleSheet("background-color: #DC2626; color: #FFFFFF; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
    } else {
        m_btnMute->setStyleSheet("background-color: #1E222A; color: #94A3B8; border: 1px solid #333946; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
    }

    // Monitoring
    bool monEnabled = obs_source_get_monitoring_enabled(m_source);
    updateMonitoringButton(monEnabled ? OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT : OBS_MONITORING_TYPE_NONE);

    // Filters
    updateFilterCount();

    m_updatingFromSignal.store(false);
}

void DAWCompactStrip::detectHardwareType(const QString &sourceName, const QString &sourceId)
{
    QString n = sourceName.toLower();
    QString id = sourceId.toLower();

    if (n.contains("marshall") || n.contains("code") || id.contains("code")) {
        m_typeBadge->setText("CODE 50");
        m_typeBadge->setStyleSheet("background-color: #2D2214; color: #FACC15; border: 1px solid #CA8A04; font-size: 8px; font-weight: 800; border-radius: 2px; padding: 1px 4px;");
        m_isMarshallDevice = true;
        m_btnMarshall->setVisible(true);
        applyTrackColor(QColor("#D4AF37"), false);
    } else if (n.contains("mr18") || n.contains("xr18") || n.contains("x32") || n.contains("midas") || n.contains("behringer")) {
        m_typeBadge->setText("MR18");
        m_typeBadge->setStyleSheet("background-color: #0E2538; color: #00D4FF; border: 1px solid #0284C7; font-size: 8px; font-weight: 800; border-radius: 2px; padding: 1px 4px;");
    } else if (n.contains("scarlett") || n.contains("focusrite")) {
        m_typeBadge->setText("SCARLETT");
        m_typeBadge->setStyleSheet("background-color: #381414; color: #EF4444; border: 1px solid #B91C1C; font-size: 8px; font-weight: 800; border-radius: 2px; padding: 1px 4px;");
    } else if (id.contains("wasapi_input")) {
        m_typeBadge->setText("INPUT");
        m_typeBadge->setStyleSheet("background-color: #1E2814; color: #A3E635; border: 1px solid #65A30D; font-size: 8px; font-weight: 800; border-radius: 2px; padding: 1px 4px;");
    } else if (id.contains("wasapi_output")) {
        m_typeBadge->setText("DESK");
        m_typeBadge->setStyleSheet("background-color: #301424; color: #F472B6; border: 1px solid #DB2777; font-size: 8px; font-weight: 800; border-radius: 2px; padding: 1px 4px;");
    } else {
        m_typeBadge->setText("AUDIO");
        m_typeBadge->setStyleSheet("background-color: #0E1013; color: #94A3B8; font-size: 8px; font-weight: 800; border-radius: 2px; padding: 1px 4px;");
    }
}

void DAWCompactStrip::updateVolumeDisplay(float volMul)
{
    m_dbLabel->setText(dawMulToDbString(volMul));
}

void DAWCompactStrip::updateMonitoringButton(obs_monitoring_type type)
{
    if (type == OBS_MONITORING_TYPE_NONE) {
        m_btnMon->setStyleSheet("background-color: #1E222A; color: #64748B; border: 1px solid #333946; font-size: 10px; border-radius: 2px; padding: 0;");
        m_btnMon->setToolTip("Monitoreo: Desactivado");
    } else if (type == OBS_MONITORING_TYPE_MONITOR_ONLY) {
        m_btnMon->setStyleSheet("background-color: #0E2538; color: #38BDF8; border: 1px solid #0284C7; font-size: 10px; border-radius: 2px; padding: 0;");
        m_btnMon->setToolTip("Monitoreo: Solo Monitor");
    } else {
        m_btnMon->setStyleSheet("background-color: #042F2E; color: #2DD4BF; border: 1px solid #0D9488; font-size: 10px; border-radius: 2px; padding: 0;");
        m_btnMon->setToolTip("Monitoreo: Monitor y Salida");
    }
}

void DAWCompactStrip::updateFilterCount()
{
    if (!m_source) return;
    int count = 0;
    obs_source_enum_filters(m_source, [](obs_source_t *, obs_source_t *, void *param) {
        int *c = static_cast<int *>(param);
        (*c)++;
    }, &count);

    m_btnFX->setText(QString("FX: %1").arg(count));
    if (count > 0) {
        m_btnFX->setStyleSheet("background-color: #1E293B; color: #38BDF8; border: 1px solid #0284C7; font-weight: bold; font-size: 8px; border-radius: 2px; padding: 0;");
    } else {
        m_btnFX->setStyleSheet("background-color: #1E222A; color: #64748B; border: 1px solid #333946; font-weight: bold; font-size: 8px; border-radius: 2px; padding: 0;");
    }
}

void DAWCompactStrip::onMuteClicked()
{
    if (!m_source) return;
    bool cur = obs_source_muted(m_source);
    obs_source_set_muted(m_source, !cur);

    if (!cur) {
        m_btnMute->setStyleSheet("background-color: #DC2626; color: #FFFFFF; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
    } else {
        m_btnMute->setStyleSheet("background-color: #1E222A; color: #94A3B8; border: 1px solid #333946; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
    }
}

void DAWCompactStrip::onSoloClicked()
{
    setSoloed(!m_soloed, true);
}

void DAWCompactStrip::setSoloed(bool soloed, bool notify)
{
    if (m_soloed == soloed) return;
    m_soloed = soloed;

    if (soloed) {
        m_btnSolo->setStyleSheet("background-color: #D97706; color: #FFFFFF; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
    } else {
        m_btnSolo->setStyleSheet("background-color: #1E222A; color: #94A3B8; border: 1px solid #333946; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
    }

    if (notify) {
        emit soloChanged(this, soloed);
    }
}

void DAWCompactStrip::onMonitoringClicked()
{
    if (!m_source) return;

    bool currentEnabled = obs_source_get_monitoring_enabled(m_source);
    bool nextEnabled = !currentEnabled;
    obs_source_set_monitoring_enabled(m_source, nextEnabled);
    updateMonitoringButton(nextEnabled ? OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT : OBS_MONITORING_TYPE_NONE);
}

void DAWCompactStrip::setUserVolumeUI(float mul)
{
    if (m_inFaderChange.load()) return;
    m_userMul = mul;
    float masterMul = DAWMainWorkspace::masterGainMul();
    bool masterMuted = DAWMainWorkspace::masterMuted();
    float eff = masterMuted ? 0.0f : (mul * masterMul);
    m_lastAppliedObsMul.store(eff);
    if (m_faderSlider) {
        m_faderSlider->blockSignals(true);
        m_faderSlider->setValue(dawMulToFaderPos(mul));
        m_faderSlider->blockSignals(false);
    }
    updateVolumeDisplay(mul);
}

void DAWCompactStrip::syncMasterGainUI(float masterMul, bool masterMuted)
{
    float eff = masterMuted ? 0.0f : (m_userMul * masterMul);
    m_lastAppliedObsMul.store(eff);
    updateVolumeDisplay(m_userMul);
}

void DAWCompactStrip::applyMasterGain(float masterMul, bool masterMuted)
{
    if (!m_source) return;
    float eff = masterMuted ? 0.0f : (m_userMul * masterMul);
    m_lastAppliedObsMul.store(eff);
    obs_source_set_volume(m_source, eff);
}

void DAWCompactStrip::onFaderChanged(int value)
{
    if (m_updatingFromSignal.load() || m_inSignalChange.load() || !m_source || m_inFaderChange.exchange(true)) return;

    m_userMul = dawFaderPosToMul(value);
    updateVolumeDisplay(m_userMul);

    float masterMul = DAWMainWorkspace::masterGainMul();
    bool masterMuted = DAWMainWorkspace::masterMuted();
    float eff = masterMuted ? 0.0f : (m_userMul * masterMul);
    m_lastAppliedObsMul.store(eff);

    // Sync sister full strip BEFORE obs_source_set_volume
    emit userVolumeChanged(m_source, m_userMul);

    obs_source_set_volume(m_source, eff);

    m_inFaderChange.store(false);
}

void DAWCompactStrip::onFXClicked()
{
    if (!m_source) return;
    obs_frontend_open_source_filters(m_source);
}

void DAWCompactStrip::onMarshallClicked()
{
    MarshallCodeEditor::openGlobalEditor();
}

void DAWCompactStrip::hookSourceSignals()
{
    if (!m_source) return;
    signal_handler_t *sh = obs_source_get_signal_handler(m_source);
    if (!sh) return;

    signal_handler_connect(sh, "mute", onMuteSignal, this);
    signal_handler_connect(sh, "volume", onVolumeSignal, this);
    signal_handler_connect(sh, "rename", onRenameSignal, this);
    signal_handler_connect(sh, "audio_monitoring", onMonitoringSignal, this);
    signal_handler_connect(sh, "filter_add", onFiltersChangedSignal, this);
    signal_handler_connect(sh, "filter_remove", onFiltersChangedSignal, this);
    signal_handler_connect(sh, "remove", onRemoveSignal, this);
}

void DAWCompactStrip::unhookSourceSignals()
{
    if (!m_source) return;
    signal_handler_t *sh = obs_source_get_signal_handler(m_source);
    if (!sh) return;

    signal_handler_disconnect(sh, "mute", onMuteSignal, this);
    signal_handler_disconnect(sh, "volume", onVolumeSignal, this);
    signal_handler_disconnect(sh, "rename", onRenameSignal, this);
    signal_handler_disconnect(sh, "audio_monitoring", onMonitoringSignal, this);
    signal_handler_disconnect(sh, "filter_add", onFiltersChangedSignal, this);
    signal_handler_disconnect(sh, "filter_remove", onFiltersChangedSignal, this);
    signal_handler_disconnect(sh, "remove", onRemoveSignal, this);
}

void DAWCompactStrip::onMuteSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWCompactStrip *>(param);
    if (!self) return;
    bool muted = calldata_bool(data, "muted");
    QMetaObject::invokeMethod(self, [self, muted]() {
        if (muted) {
            self->m_btnMute->setStyleSheet("background-color: #DC2626; color: #FFFFFF; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
        } else {
            self->m_btnMute->setStyleSheet("background-color: #1E222A; color: #94A3B8; border: 1px solid #333946; font-weight: bold; font-size: 9px; border-radius: 2px; padding: 0;");
        }
    }, Qt::QueuedConnection);
}

void DAWCompactStrip::onVolumeSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWCompactStrip *>(param);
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
            self->m_faderSlider->setValue(dawMulToFaderPos(userMul));
            self->m_faderSlider->blockSignals(false);
        }
        self->updateVolumeDisplay(userMul);
        self->m_inSignalChange.store(false);
    }, Qt::QueuedConnection);
}

void DAWCompactStrip::onRenameSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWCompactStrip *>(param);
    if (!self) return;
    const char *newName = calldata_string(data, "new_name");
    QString str = QString::fromUtf8(newName ? newName : "");
    QMetaObject::invokeMethod(self, [self, str]() {
        QFontMetrics fm(self->m_nameLabel->font());
        self->m_nameLabel->setText(fm.elidedText(str, Qt::ElideRight, 105));
        self->m_nameLabel->setToolTip(str);
        self->detectHardwareType(str, QString::fromUtf8(obs_source_get_id(self->m_source)));
        emit self->nameChanged(self, str);
    }, Qt::QueuedConnection);
}

void DAWCompactStrip::onMonitoringSignal(void *param, calldata_t *data)
{
    auto *self = static_cast<DAWCompactStrip *>(param);
    if (!self) return;
    int type = static_cast<int>(calldata_int(data, "type"));
    QMetaObject::invokeMethod(self, [self, type]() {
        self->updateMonitoringButton(static_cast<obs_monitoring_type>(type));
    }, Qt::QueuedConnection);
}

void DAWCompactStrip::onFiltersChangedSignal(void *param, calldata_t *)
{
    auto *self = static_cast<DAWCompactStrip *>(param);
    if (!self) return;
    QMetaObject::invokeMethod(self, [self]() {
        self->updateFilterCount();
    }, Qt::QueuedConnection);
}

void DAWCompactStrip::onRemoveSignal(void *param, calldata_t *)
{
    auto *self = static_cast<DAWCompactStrip *>(param);
    if (!self) return;
    obs_source_t *s = self->m_source;
    QMetaObject::invokeMethod(self, [self, s]() {
        emit self->deleteRequested(s);
    }, Qt::QueuedConnection);
}
