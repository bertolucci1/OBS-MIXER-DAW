#include "marshall-code-controller.hpp"

#include <obs.h>
#include <QDebug>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>
#include <QFile>
#include <algorithm>

MarshallCodeController &MarshallCodeController::instance()
{
    static MarshallCodeController s_instance;
    return s_instance;
}

MarshallCodeController::MarshallCodeController(QObject *parent)
    : QObject(parent)
{
    m_netManager = new QNetworkAccessManager(this);
    initFactoryPresets();
    loadCommunityPatches();
    rescanDevices();

    m_autoScanTimer = new QTimer(this);
    connect(m_autoScanTimer, &QTimer::timeout, this, &MarshallCodeController::onAutoScanTimer);
    m_autoScanTimer->start(1500);

    if (!m_presets.empty()) {
        m_activePreset = m_presets[0];
    }
}

MarshallCodeController::~MarshallCodeController()
{
#ifdef _WIN32
    if (m_hMidiOut) {
        midiOutClose(m_hMidiOut);
        m_hMidiOut = nullptr;
    }
#endif
}

void MarshallCodeController::onAutoScanTimer()
{
    if (m_state != MarshallConnectionState::Connected) {
        rescanDevices();
    }
}

void MarshallCodeController::rescanDevices()
{
#ifdef _WIN32
    if (m_hMidiOut) {
        midiOutClose(m_hMidiOut);
        m_hMidiOut = nullptr;
    }
    m_deviceDetected = false;
    m_outDevIdValid = false;
    m_deviceName.clear();

    UINT numDevs = midiOutGetNumDevs();
    int codeIndex = -1;
    QString detectedName;

    for (UINT i = 0; i < numDevs; ++i) {
        MIDIOUTCAPSW caps;
        ZeroMemory(&caps, sizeof(caps));
        MMRESULT res = midiOutGetDevCapsW(i, &caps, sizeof(caps));
        if (res == MMSYSERR_NOERROR) {
            QString name = QString::fromWCharArray(caps.szPname).trimmed();
            if (name.contains("CODE", Qt::CaseInsensitive) ||
                name.contains("Marshall", Qt::CaseInsensitive)) {
                codeIndex = static_cast<int>(i);
                detectedName = name;
                break;
            }
        }
    }

    if (codeIndex >= 0) {
        m_deviceDetected = true;
        m_deviceName = detectedName;
        m_outDevId = static_cast<UINT>(codeIndex);
        m_outDevIdValid = true;

        MMRESULT openRes = midiOutOpen(&m_hMidiOut, m_outDevId, 0, 0, CALLBACK_NULL);
        if (openRes == MMSYSERR_NOERROR) {
            m_state = MarshallConnectionState::Connected;
            m_statusDetails = QString("Conectado a '%1' (Puerto USB MIDI listo)").arg(m_deviceName);
            blog(LOG_INFO, "[marshall-code] Connected to %s on MIDI OUT port %u",
                 m_deviceName.toUtf8().constData(), m_outDevId);
            emit connectionChanged(true, m_deviceName);
            emit connectionStatusUpdated(m_state, m_deviceName, m_statusDetails);
            return;
        } else if (openRes == MMSYSERR_ALLOCATED) {
            m_state = MarshallConnectionState::PortBusy;
            m_statusDetails = QString("'%1' detectado, pero ocupado por otra app (ej. Chrome / Web MIDI). Cierra pestañas de navegador.").arg(m_deviceName);
            blog(LOG_WARNING, "[marshall-code] Port %u is occupied (MMSYSERR_ALLOCATED).", m_outDevId);
            emit connectionChanged(false, m_deviceName);
            emit connectionStatusUpdated(m_state, m_deviceName, m_statusDetails);
            return;
        } else {
            m_state = MarshallConnectionState::Disconnected;
            m_statusDetails = QString("Error al abrir puerto '%1' (código: %2)").arg(m_deviceName).arg(openRes);
            emit connectionChanged(false, "");
            emit connectionStatusUpdated(m_state, "", m_statusDetails);
            return;
        }
    } else {
        m_state = MarshallConnectionState::Disconnected;
        m_statusDetails = "No se detectó ningún amplificador Marshall CODE en USB. Conecta el cable USB y enciende el amplificador.";
        emit connectionChanged(false, "");
        emit connectionStatusUpdated(m_state, "", m_statusDetails);
    }
#else
    m_state = MarshallConnectionState::Disconnected;
    emit connectionChanged(false, "");
#endif
}

bool MarshallCodeController::ensurePortOpen()
{
#ifdef _WIN32
    if (m_hMidiOut) return true;
    if (!m_outDevIdValid) {
        rescanDevices();
        return (m_hMidiOut != nullptr);
    }

    MMRESULT openRes = midiOutOpen(&m_hMidiOut, m_outDevId, 0, 0, CALLBACK_NULL);
    if (openRes == MMSYSERR_NOERROR) {
        m_state = MarshallConnectionState::Connected;
        emit connectionChanged(true, m_deviceName);
        emit connectionStatusUpdated(m_state, m_deviceName, "Conectado");
        return true;
    } else if (openRes == MMSYSERR_ALLOCATED) {
        m_state = MarshallConnectionState::PortBusy;
        m_statusDetails = "Puerto MIDI ocupado por otra aplicación.";
        emit connectionStatusUpdated(m_state, m_deviceName, m_statusDetails);
        return false;
    }
#endif
    return false;
}

void MarshallCodeController::sendShortMsg(unsigned char status, unsigned char data1, unsigned char data2)
{
#ifdef _WIN32
    if (!ensurePortOpen()) return;
    DWORD msg = (static_cast<DWORD>(status)) |
                (static_cast<DWORD>(data1) << 8) |
                (static_cast<DWORD>(data2) << 16);
    midiOutShortMsg(m_hMidiOut, msg);
#else
    Q_UNUSED(status);
    Q_UNUSED(data1);
    Q_UNUSED(data2);
#endif
}

void MarshallCodeController::sendCC(int cc, int value)
{
    unsigned char valClamped = static_cast<unsigned char>(std::clamp(value, 0, 127));
    sendShortMsg(0xB0, static_cast<unsigned char>(cc), valClamped);
}

bool MarshallCodeController::sendSysEx(const std::vector<unsigned char> &data)
{
#ifdef _WIN32
    if (data.empty()) return false;
    if (!ensurePortOpen()) return false;

    MIDIHDR midiHdr = {};
    std::vector<char> buffer(data.begin(), data.end());
    midiHdr.lpData = buffer.data();
    midiHdr.dwBufferLength = static_cast<DWORD>(buffer.size());
    midiHdr.dwBytesRecorded = static_cast<DWORD>(buffer.size());
    midiHdr.dwFlags = 0;

    MMRESULT prepRes = midiOutPrepareHeader(m_hMidiOut, &midiHdr, sizeof(MIDIHDR));
    if (prepRes != MMSYSERR_NOERROR) {
        blog(LOG_WARNING, "[marshall-code] midiOutPrepareHeader failed: %u", prepRes);
        return false;
    }

    MMRESULT sendRes = midiOutLongMsg(m_hMidiOut, &midiHdr, sizeof(MIDIHDR));
    if (sendRes != MMSYSERR_NOERROR) {
        blog(LOG_WARNING, "[marshall-code] midiOutLongMsg failed: %u", sendRes);
        midiOutUnprepareHeader(m_hMidiOut, &midiHdr, sizeof(MIDIHDR));
        return false;
    }

    int retries = 50;
    while ((midiHdr.dwFlags & MHDR_DONE) == 0 && retries-- > 0) {
        Sleep(5);
    }
    midiOutUnprepareHeader(m_hMidiOut, &midiHdr, sizeof(MIDIHDR));
    blog(LOG_INFO, "[marshall-code] SysEx sent successfully (%zu bytes)", data.size());
    return true;
#else
    Q_UNUSED(data);
    return false;
#endif
}

bool MarshallCodeController::sendRawCommands(const std::vector<std::vector<int>> &commands)
{
    if (commands.empty()) return false;
    if (!ensurePortOpen()) {
        blog(LOG_WARNING, "[marshall-code] Cannot send commands: port not open");
        return false;
    }

    for (const auto &cmd : commands) {
        if (cmd.empty()) continue;
        if (cmd[0] == 240 || cmd[0] == 0xF0) {
            // SysEx message
            std::vector<unsigned char> bytes;
            bytes.reserve(cmd.size());
            for (int b : cmd) bytes.push_back(static_cast<unsigned char>(b & 0xFF));
            sendSysEx(bytes);
        } else if (cmd.size() >= 3) {
            sendShortMsg(static_cast<unsigned char>(cmd[0]),
                         static_cast<unsigned char>(cmd[1]),
                         static_cast<unsigned char>(cmd[2]));
        } else if (cmd.size() == 2) {
            sendShortMsg(static_cast<unsigned char>(cmd[0]),
                         static_cast<unsigned char>(cmd[1]),
                         0);
        }
    }
    blog(LOG_INFO, "[marshall-code] Sent %zu MIDI commands to amp", commands.size());
    return true;
}

void MarshallCodeController::fetchAndApplyPatch(const QString &urlOrId, std::function<void(bool ok, const QString &msg)> callback)
{
    QString id = urlOrId.trimmed();
    QRegularExpression rx(R"((\d{4,6}))");
    auto match = rx.match(id);
    if (match.hasMatch()) {
        id = match.captured(1);
    }

    if (id.isEmpty()) {
        if (callback) callback(false, "ID o URL de patch no válido.");
        return;
    }

    QString fetchUrl = QString("https://marshallcode.tools/mi.php?id=%1").arg(id);
    QNetworkRequest req(fetchUrl);
    req.setHeader(QNetworkRequest::UserAgentHeader, "Mozilla/5.0 (Windows NT 10.0; Win64; x64) OBS-DAW-Workspace");

    QNetworkReply *reply = m_netManager->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, id, callback]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            QString err = QString("Error al descargar patch de marshallcode.tools: %1").arg(reply->errorString());
            blog(LOG_WARNING, "[marshall-code] %s", err.toUtf8().constData());
            if (callback) callback(false, err);
            emit patchFetchFinished(false, err);
            return;
        }

        QByteArray data = reply->readAll();
        QJsonDocument doc = QJsonDocument::fromJson(data);
        if (!doc.isObject()) {
            QString err = "Respuesta de patch no válida recibida del servidor.";
            if (callback) callback(false, err);
            emit patchFetchFinished(false, err);
            return;
        }

        QJsonObject root = doc.object();
        QJsonArray cmdsArray = root["commands"].toArray();
        if (cmdsArray.isEmpty()) {
            QString err = QString("El patch #%1 no contiene comandos MIDI.").arg(id);
            if (callback) callback(false, err);
            emit patchFetchFinished(false, err);
            return;
        }

        std::vector<std::vector<int>> commands;
        for (const auto &item : cmdsArray) {
            QJsonArray cmdItem = item.toArray();
            std::vector<int> bytes;
            for (const auto &byteVal : cmdItem) {
                QString s = byteVal.toString();
                if (s.startsWith("x", Qt::CaseInsensitive)) {
                    s = s.mid(1);
                    bytes.push_back(s.toInt(nullptr, 16));
                } else {
                    bytes.push_back(s.toInt());
                }
            }
            if (!bytes.empty()) {
                commands.push_back(bytes);
            }
        }

        bool ok = sendRawCommands(commands);
        QString msg;
        if (ok) {
            QString patchTitle = QString("Patch #%1").arg(id);
            QString patchArtist = "Comunidad";
            for (const auto &cp : m_communityPatches) {
                if (cp.id == id) {
                    patchTitle = cp.title;
                    patchArtist = cp.artist;
                    break;
                }
            }
            m_activePreset = parsePresetFromCommands(commands, patchTitle, patchArtist);
            m_activePreset.index = m_currentPreset;
            emit presetChanged(m_currentPreset, m_activePreset);

            msg = QString("¡Patch #%1 (%2 - %3) cargado y aplicado al Marshall CODE 50! (%4 comandos)")
                .arg(id).arg(patchArtist).arg(patchTitle).arg(commands.size());
            blog(LOG_INFO, "[marshall-code] %s", msg.toUtf8().constData());
        } else {
            msg = QString("No se pudo transmitir el patch al ampli: %1").arg(m_statusDetails);
        }

        if (callback) callback(ok, msg);
        emit patchFetchFinished(ok, msg);
    });
}

void MarshallCodeController::savePatchToAmp(const QString &urlOrId, int slotIndex, std::function<void(bool ok, const QString &msg)> callback)
{
    QString id = urlOrId.trimmed();
    QRegularExpression rx(R"((\d{4,6}))");
    auto match = rx.match(id);
    if (match.hasMatch()) {
        id = match.captured(1);
    }

    int slotClamped = std::clamp(slotIndex, 0, 99);

    // If ID is empty or offline, save the current live active preset directly via SysEx
    if (id.isEmpty()) {
        bool directOk = savePresetToSlotDirect(m_activePreset, slotClamped);
        QString msg = directOk ? QString("¡Preset actual guardado directamente en Slot [%1] del Marshall CODE!")
                                     .arg(slotClamped, 2, 10, QChar('0'))
                               : QString("Fallo al guardar preset en slot [%1]: %2").arg(slotClamped).arg(m_statusDetails);
        if (callback) callback(directOk, msg);
        emit patchSaveFinished(directOk, msg);
        return;
    }

    QString saveUrl = QString("https://marshallcode.tools/sv.php?id=%1&number=%2").arg(id).arg(slotClamped);
    QNetworkRequest req(saveUrl);
    req.setHeader(QNetworkRequest::UserAgentHeader, "Mozilla/5.0 (Windows NT 10.0; Win64; x64) OBS-DAW-Workspace");

    QNetworkReply *reply = m_netManager->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, id, slotClamped, callback]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            // Network fallback: try saving current active preset via direct SysEx
            bool directOk = savePresetToSlotDirect(m_activePreset, slotClamped);
            QString msg = directOk ? QString("¡Preset guardado en Slot [%1] mediante SysEx directo (modo offline)!").arg(slotClamped, 2, 10, QChar('0'))
                                   : QString("Error de red y fallo al guardar: %1").arg(reply->errorString());
            if (callback) callback(directOk, msg);
            emit patchSaveFinished(directOk, msg);
            return;
        }

        QByteArray data = reply->readAll();
        QJsonDocument doc = QJsonDocument::fromJson(data);
        if (!doc.isObject()) {
            bool directOk = savePresetToSlotDirect(m_activePreset, slotClamped);
            QString msg = directOk ? QString("¡Preset guardado en Slot [%1] mediante SysEx directo!").arg(slotClamped, 2, 10, QChar('0'))
                                   : "Respuesta inválida del servidor para guardar preset.";
            if (callback) callback(directOk, msg);
            emit patchSaveFinished(directOk, msg);
            return;
        }

        QJsonArray cmdsArray = doc.object()["commands"].toArray();
        std::vector<std::vector<int>> commands;
        for (const auto &item : cmdsArray) {
            QJsonArray cmdItem = item.toArray();
            std::vector<int> bytes;
            for (const auto &bVal : cmdItem) {
                bytes.push_back(bVal.toInt());
            }
            if (!bytes.empty()) commands.push_back(bytes);
        }

        bool ok = sendRawCommands(commands);
        QString msg;
        if (ok) {
            m_currentPreset = slotClamped;
            m_activePreset.index = slotClamped;
            if (slotClamped >= 0 && slotClamped < static_cast<int>(m_presets.size())) {
                m_presets[slotClamped] = m_activePreset;
            }
            emit presetChanged(slotClamped, m_activePreset);

            msg = QString("¡Patch #%1 guardado permanentemente en el Slot [%2] de la memoria de tu CODE 50!")
                .arg(id).arg(slotClamped, 2, 10, QChar('0'));
            blog(LOG_INFO, "[marshall-code] %s", msg.toUtf8().constData());
        } else {
            msg = QString("Fallo al guardar preset en slot [%1]: %2").arg(slotClamped).arg(m_statusDetails);
        }

        if (callback) callback(ok, msg);
        emit patchSaveFinished(ok, msg);
    });
}

void MarshallCodeController::selectPreset(int presetIndex)
{
    m_currentPreset = std::clamp(presetIndex, 0, static_cast<int>(m_presets.size()) - 1);
    m_activePreset = m_presets[m_currentPreset];

    // Send Program Change on MIDI Channel 1 (0xC0, presetIndex)
    sendShortMsg(0xC0, static_cast<unsigned char>(m_currentPreset), 0);
    applyPreset(m_activePreset);

    emit presetChanged(m_currentPreset, m_activePreset);
}

void MarshallCodeController::applyPreset(const MarshallCodePreset &p)
{
    m_activePreset = p;

    // Tone Stack & Preamp
    sendCC(81, p.ampOn ? 1 : 0);
    sendCC(82, p.ampModelIndex);
    sendCC(70, p.gain);
    sendCC(71, p.bass);
    sendCC(72, p.middle);
    sendCC(73, p.treble);
    sendCC(74, p.volume);
    sendCC(83, p.gate);

    // Power Amp & Cabinet
    sendCC(114, p.powerAmpOn ? 1 : 0);
    sendCC(115, p.powerAmpModelIndex);
    sendCC(118, p.presence);
    sendCC(119, p.resonance);
    sendCC(116, p.cabOn ? 1 : 0);
    sendCC(117, p.cabModelIndex);

    // Pre-FX
    sendCC(75, p.preFxOn ? 1 : 0);
    sendCC(76, p.preFxModelIndex);
    sendCC(77, p.preFxP1);
    sendCC(78, p.preFxP2);
    sendCC(79, p.preFxP3);
    sendCC(80, p.preFxP4);

    // Modulation
    sendCC(103, p.modOn ? 1 : 0);
    sendCC(104, p.modModelIndex);
    sendCC(105, p.modDepth);
    sendCC(106, p.modTone);
    sendCC(107, p.modRegen);

    // Delay
    sendCC(85, p.delayOn ? 1 : 0);
    sendCC(86, p.delayModelIndex);
    sendCC(87, p.delayTime);
    sendCC(89, p.delayFeedback);
    sendCC(90, p.delayFrequency);
    sendCC(102, p.delayLevel);

    // Reverb
    sendCC(108, p.revOn ? 1 : 0);
    sendCC(109, p.revModelIndex);
    sendCC(110, p.revDecay);
    sendCC(111, p.revPreDelay);
    sendCC(112, p.revTone);
    sendCC(113, p.revLevel);
}

void MarshallCodeController::updateCurrentPresetData(const MarshallCodePreset &p)
{
    m_activePreset = p;
    if (m_currentPreset >= 0 && m_currentPreset < static_cast<int>(m_presets.size())) {
        m_presets[m_currentPreset] = p;
    }
}

// ---------------------------------------------------------------------------
// CC Parameter Setters
// ---------------------------------------------------------------------------
void MarshallCodeController::setGain(int value)
{
    m_activePreset.gain = value;
    sendCC(70, value);
    emit parameterChanged("Gain", value);
}

void MarshallCodeController::setBass(int value)
{
    m_activePreset.bass = value;
    sendCC(71, value);
    emit parameterChanged("Bass", value);
}

void MarshallCodeController::setMiddle(int value)
{
    m_activePreset.middle = value;
    sendCC(72, value);
    emit parameterChanged("Middle", value);
}

void MarshallCodeController::setTreble(int value)
{
    m_activePreset.treble = value;
    sendCC(73, value);
    emit parameterChanged("Treble", value);
}

void MarshallCodeController::setVolume(int value)
{
    m_activePreset.volume = value;
    sendCC(74, value);
    emit parameterChanged("Volume", value);
}

void MarshallCodeController::setPresence(int value)
{
    m_activePreset.presence = value;
    sendCC(118, value);
    emit parameterChanged("Presence", value);
}

void MarshallCodeController::setResonance(int value)
{
    m_activePreset.resonance = value;
    sendCC(119, value);
    emit parameterChanged("Resonance", value);
}

void MarshallCodeController::setGate(int value)
{
    m_activePreset.gate = value;
    sendCC(83, value);
    emit parameterChanged("Gate", value);
}

void MarshallCodeController::setPreFxEnabled(bool enabled)
{
    m_activePreset.preFxOn = enabled;
    sendCC(75, enabled ? 1 : 0);
    emit parameterChanged("PreFx", enabled ? 1 : 0);
}

void MarshallCodeController::setAmpEnabled(bool enabled)
{
    m_activePreset.ampOn = enabled;
    sendCC(81, enabled ? 1 : 0);
    emit parameterChanged("Amp", enabled ? 1 : 0);
}

void MarshallCodeController::setModEnabled(bool enabled)
{
    m_activePreset.modOn = enabled;
    sendCC(103, enabled ? 1 : 0);
    emit parameterChanged("Mod", enabled ? 1 : 0);
}

void MarshallCodeController::setDelayEnabled(bool enabled)
{
    m_activePreset.delayOn = enabled;
    sendCC(85, enabled ? 1 : 0);
    emit parameterChanged("Delay", enabled ? 1 : 0);
}

void MarshallCodeController::setReverbEnabled(bool enabled)
{
    m_activePreset.revOn = enabled;
    sendCC(108, enabled ? 1 : 0);
    emit parameterChanged("Reverb", enabled ? 1 : 0);
}

void MarshallCodeController::setPowerAmpEnabled(bool enabled)
{
    m_activePreset.powerAmpOn = enabled;
    sendCC(114, enabled ? 1 : 0);
    emit parameterChanged("PowerAmp", enabled ? 1 : 0);
}

void MarshallCodeController::setCabEnabled(bool enabled)
{
    m_activePreset.cabOn = enabled;
    sendCC(116, enabled ? 1 : 0);
    emit parameterChanged("Cab", enabled ? 1 : 0);
}

void MarshallCodeController::setAmpModel(int modelIndex)
{
    m_activePreset.ampModelIndex = modelIndex;
    sendCC(82, modelIndex);
    emit parameterChanged("AmpModel", modelIndex);
}

void MarshallCodeController::setPowerAmpModel(int modelIndex)
{
    m_activePreset.powerAmpModelIndex = modelIndex;
    sendCC(115, modelIndex);
    emit parameterChanged("PowerAmpModel", modelIndex);
}

void MarshallCodeController::setCabModel(int modelIndex)
{
    m_activePreset.cabModelIndex = modelIndex;
    sendCC(117, modelIndex);
    emit parameterChanged("CabModel", modelIndex);
}

void MarshallCodeController::setPreFxModel(int modelIndex)
{
    m_activePreset.preFxModelIndex = modelIndex;
    sendCC(76, modelIndex);
    emit parameterChanged("PreFxModel", modelIndex);
}

void MarshallCodeController::setModModel(int modelIndex)
{
    m_activePreset.modModelIndex = modelIndex;
    sendCC(104, modelIndex);
    emit parameterChanged("ModModel", modelIndex);
}

void MarshallCodeController::setDelayModel(int modelIndex)
{
    m_activePreset.delayModelIndex = modelIndex;
    sendCC(86, modelIndex);
    emit parameterChanged("DelayModel", modelIndex);
}

void MarshallCodeController::setReverbModel(int modelIndex)
{
    m_activePreset.revModelIndex = modelIndex;
    sendCC(109, modelIndex);
    emit parameterChanged("ReverbModel", modelIndex);
}

void MarshallCodeController::setPreFxP1(int value) { m_activePreset.preFxP1 = value; sendCC(77, value); }
void MarshallCodeController::setPreFxP2(int value) { m_activePreset.preFxP2 = value; sendCC(78, value); }
void MarshallCodeController::setPreFxP3(int value) { m_activePreset.preFxP3 = value; sendCC(79, value); }
void MarshallCodeController::setPreFxP4(int value) { m_activePreset.preFxP4 = value; sendCC(80, value); }

void MarshallCodeController::setModSpeed(int value) { m_activePreset.modSpeed = value; sendCC(63, value); }
void MarshallCodeController::setModDepth(int value) { m_activePreset.modDepth = value; sendCC(105, value); }
void MarshallCodeController::setModTone(int value)  { m_activePreset.modTone = value;  sendCC(106, value); }
void MarshallCodeController::setModRegen(int value) { m_activePreset.modRegen = value; sendCC(107, value); }

void MarshallCodeController::setDelayTime(int value)      { m_activePreset.delayTime = value; sendCC(87, value); }
void MarshallCodeController::setDelayFeedback(int value)  { m_activePreset.delayFeedback = value; sendCC(89, value); }
void MarshallCodeController::setDelayFrequency(int value) { m_activePreset.delayFrequency = value; sendCC(90, value); }
void MarshallCodeController::setDelayLevel(int value)     { m_activePreset.delayLevel = value; sendCC(102, value); }

void MarshallCodeController::setReverbDecay(int value)    { m_activePreset.revDecay = value; sendCC(110, value); }
void MarshallCodeController::setReverbPreDelay(int value) { m_activePreset.revPreDelay = value; sendCC(111, value); }
void MarshallCodeController::setReverbTone(int value)     { m_activePreset.revTone = value; sendCC(112, value); }
void MarshallCodeController::setReverbLevel(int value)    { m_activePreset.revLevel = value; sendCC(113, value); }

void MarshallCodeController::setMasterVolume(int value)
{
    sendCC(7, std::clamp(value, 0, 127));
    emit parameterChanged("MasterVolume", value);
}

void MarshallCodeController::triggerTapTempo()
{
    sendCC(88, 127);
    emit parameterChanged("TapTempo", 127);
}

void MarshallCodeController::setTunerEnabled(bool enabled)
{
    sendCC(64, enabled ? 127 : 0);
    emit parameterChanged("Tuner", enabled ? 1 : 0);
}

std::vector<unsigned char> MarshallCodeController::buildSysExFromPreset(const MarshallCodePreset &p, int slotIndex)
{
    std::vector<unsigned char> sysex(75, 0);
    sysex[0] = 0xF0;
    sysex[1] = 0x00;
    sysex[2] = 0x21;
    sysex[3] = 0x15;
    sysex[4] = 0x7F;
    sysex[5] = 0x7F;
    sysex[6] = 0x7F;
    sysex[7] = 0x73; // Preset slot
    sysex[8] = 0x02; // Set / Save
    sysex[9] = static_cast<unsigned char>(std::clamp(slotIndex, 0, 99));

    // Preset Name (18 ASCII characters padded with spaces)
    QByteArray nameBytes = p.name.toLatin1().left(18).leftJustified(18, ' ');
    for (int i = 0; i < 18; ++i) {
        sysex[10 + i] = static_cast<unsigned char>(nameBytes[i]);
    }
    sysex[28] = 0x00;

    sysex[29] = static_cast<unsigned char>(std::clamp(p.gain, 0, 100));
    sysex[30] = static_cast<unsigned char>(std::clamp(p.bass, 0, 100));
    sysex[31] = static_cast<unsigned char>(std::clamp(p.middle, 0, 100));
    sysex[32] = static_cast<unsigned char>(std::clamp(p.treble, 0, 100));
    sysex[33] = static_cast<unsigned char>(std::clamp(p.volume, 0, 100));

    sysex[34] = p.preFxOn ? 1 : 0;
    sysex[35] = static_cast<unsigned char>(p.preFxModelIndex);
    sysex[36] = static_cast<unsigned char>(std::clamp(p.preFxP1, 0, 100));
    sysex[37] = static_cast<unsigned char>(std::clamp(p.preFxP2, 0, 100));
    sysex[38] = static_cast<unsigned char>(std::clamp(p.preFxP3, 0, 100));
    sysex[39] = static_cast<unsigned char>(std::clamp(p.preFxP4, 0, 100));

    sysex[40] = p.ampOn ? 1 : 0;
    sysex[41] = static_cast<unsigned char>(p.ampModelIndex);
    sysex[42] = static_cast<unsigned char>(std::clamp(p.gate, 0, 100));

    sysex[43] = p.modOn ? 1 : 0;
    sysex[44] = static_cast<unsigned char>(p.modModelIndex);
    sysex[45] = static_cast<unsigned char>(std::clamp(p.modSpeed, 0, 100));
    sysex[46] = static_cast<unsigned char>(std::clamp(p.modDepth, 0, 100));
    sysex[47] = 0x00;
    sysex[48] = static_cast<unsigned char>(std::clamp(p.modTone, 0, 100));

    sysex[49] = p.delayOn ? 1 : 0;
    sysex[50] = static_cast<unsigned char>(p.delayModelIndex);
    sysex[51] = 0x02;
    sysex[52] = static_cast<unsigned char>(std::clamp(p.delayTime, 0, 100));
    sysex[53] = static_cast<unsigned char>(std::clamp(p.delayFeedback, 0, 100));
    sysex[54] = static_cast<unsigned char>(std::clamp(p.delayFrequency, 0, 100));
    sysex[55] = static_cast<unsigned char>(std::clamp(p.delayLevel, 0, 100));

    sysex[56] = p.revOn ? 1 : 0;
    sysex[57] = static_cast<unsigned char>(p.revModelIndex);
    sysex[58] = static_cast<unsigned char>(std::clamp(p.revDecay, 0, 100));
    sysex[59] = static_cast<unsigned char>(std::clamp(p.revPreDelay, 0, 100));
    sysex[60] = static_cast<unsigned char>(std::clamp(p.revTone, 0, 100));
    sysex[61] = static_cast<unsigned char>(std::clamp(p.revLevel, 0, 100));

    sysex[62] = p.cabOn ? 1 : 0;
    sysex[63] = static_cast<unsigned char>(p.cabModelIndex);
    sysex[64] = p.powerAmpOn ? 1 : 0;
    sysex[65] = static_cast<unsigned char>(p.powerAmpModelIndex);
    sysex[66] = static_cast<unsigned char>(std::clamp(p.presence, 0, 100));
    sysex[67] = static_cast<unsigned char>(std::clamp(p.resonance, 0, 100));

    sysex[68] = 0x0C;
    sysex[69] = 0x0D;
    sysex[70] = 0x1A;
    sysex[71] = 0x1B;
    sysex[72] = 0x1C;
    sysex[73] = 0x1D;
    sysex[74] = 0xF7; // EOX
    return sysex;
}

bool MarshallCodeController::savePresetToSlotDirect(const MarshallCodePreset &p, int slotIndex)
{
    int slot = std::clamp(slotIndex, 0, 99);
    auto sysex = buildSysExFromPreset(p, slot);
    bool ok = sendSysEx(sysex);
    if (ok) {
        sendShortMsg(0xC0, static_cast<unsigned char>(slot), 0);
        m_currentPreset = slot;
        m_activePreset = p;
        m_activePreset.index = slot;
        if (slot >= 0 && slot < static_cast<int>(m_presets.size())) {
            m_presets[slot] = m_activePreset;
        }
        emit presetChanged(slot, m_activePreset);
    }
    return ok;
}

MarshallCodePreset MarshallCodeController::parsePresetFromCommands(const std::vector<std::vector<int>> &commands,
                                                                   const QString &name,
                                                                   const QString &artist)
{
    MarshallCodePreset p;
    if (!name.isEmpty()) p.name = name;
    if (!artist.isEmpty()) p.artist = artist;

    for (const auto &cmd : commands) {
        if (cmd.size() < 3) continue;
        if (cmd[0] != 0xB0) continue;
        int cc = cmd[1];
        int val = cmd[2];

        switch (cc) {
        case 70: p.gain = val; break;
        case 71: p.bass = val; break;
        case 72: p.middle = val; break;
        case 73: p.treble = val; break;
        case 74: p.volume = val; break;
        case 83: p.gate = val; p.gateOn = (val > 0); break;

        case 81: p.ampOn = (val != 0); break;
        case 82: p.ampModelIndex = val; break;

        case 114: p.powerAmpOn = (val != 0); break;
        case 115: p.powerAmpModelIndex = val; break;
        case 118: p.presence = val; break;
        case 119: p.resonance = val; break;

        case 116: p.cabOn = (val != 0); break;
        case 117: p.cabModelIndex = val; break;

        case 75: p.preFxOn = (val != 0); break;
        case 76: p.preFxModelIndex = val; break;
        case 77: p.preFxP1 = val; break;
        case 78: p.preFxP2 = val; break;
        case 79: p.preFxP3 = val; break;
        case 80: p.preFxP4 = val; break;

        case 103: p.modOn = (val != 0); break;
        case 104: p.modModelIndex = val; break;
        case 63:  p.modSpeed = val; break;
        case 105: p.modDepth = val; break;
        case 106: p.modTone = val; break;
        case 107: p.modRegen = val; break;

        case 85: p.delayOn = (val != 0); break;
        case 86: p.delayModelIndex = val; break;
        case 87: p.delayTime = val; break;
        case 89: p.delayFeedback = val; break;
        case 90: p.delayFrequency = val; break;
        case 102: p.delayLevel = val; break;

        case 108: p.revOn = (val != 0); break;
        case 109: p.revModelIndex = val; break;
        case 110: p.revDecay = val; break;
        case 111: p.revPreDelay = val; break;
        case 112: p.revTone = val; break;
        case 113: p.revLevel = val; break;
        default: break;
        }
    }

    static const QStringList s_ampNames = {
        "JTM45 2245 (Clean)", "Bluesbreaker 1962 (Clean)", "Plexi 1959 (Clean)",
        "JCM800 2203 (Lead)", "50s British (Clean)", "Silver Jubilee (Clean)",
        "CL DSL (Clean)", "JVM Clean", "Acoustic Simulator",
        "Clean American", "Crunch American", "50s British (OD)",
        "Silver Jubilee (Lead)", "DSL OD (Lead)", "American OD", "JVM OD (OD1)"
    };
    if (p.ampModelIndex >= 0 && p.ampModelIndex < s_ampNames.size()) {
        p.ampModel = s_ampNames[p.ampModelIndex];
    }

    static const QStringList s_powerAmpNames = {
        "Classic Marshall 100W", "Vintage Marshall 30W",
        "British Class A 30W", "American Clean 100W"
    };
    if (p.powerAmpModelIndex >= 0 && p.powerAmpModelIndex < s_powerAmpNames.size()) {
        p.powerAmpModel = s_powerAmpNames[p.powerAmpModelIndex];
    }

    static const QStringList s_cabNames = {
        "1960 4x12", "1960V 4x12", "1960AX 4x12", "1960HW 4x12",
        "1936 2x12", "1936V 2x12", "1912 1x12", "1974CX 1x12"
    };
    if (p.cabModelIndex >= 0 && p.cabModelIndex < s_cabNames.size()) {
        p.cabModel = s_cabNames[p.cabModelIndex];
    }

    static const QStringList s_preFxNames = {
        "Compressor", "Distortion / Guv'nor", "Auto Wah", "Pitch Shifter"
    };
    if (p.preFxModelIndex >= 0 && p.preFxModelIndex < s_preFxNames.size()) {
        p.preFxModel = s_preFxNames[p.preFxModelIndex];
    }

    static const QStringList s_modNames = {
        "Chorus", "Flanger", "Phaser", "Tremolo"
    };
    if (p.modModelIndex >= 0 && p.modModelIndex < s_modNames.size()) {
        p.modModel = s_modNames[p.modModelIndex];
    }

    static const QStringList s_delayNames = {
        "Studio Delay", "Vintage Delay", "Multi-Tap", "Reverse"
    };
    if (p.delayModelIndex >= 0 && p.delayModelIndex < s_delayNames.size()) {
        p.delayModel = s_delayNames[p.delayModelIndex];
    }

    static const QStringList s_revNames = {
        "Room", "Hall", "Spring", "Plate", "Stadium"
    };
    if (p.revModelIndex >= 0 && p.revModelIndex < s_revNames.size()) {
        p.revModel = s_revNames[p.revModelIndex];
    }

    return p;
}

MarshallCodePreset MarshallCodeController::getPreset(int index) const
{
    if (index >= 0 && index < static_cast<int>(m_presets.size())) {
        return m_presets[index];
    }
    return m_activePreset;
}

void MarshallCodeController::initFactoryPresets()
{
    m_presets.clear();
#include "presets_gen.inc"
}

void MarshallCodeController::loadCommunityPatches()
{
    m_communityPatches.clear();
    QFile file(":/marshall-code-patches.json");
    if (!file.open(QIODevice::ReadOnly)) {
        file.setFileName("src/marshall-code-patches.json");
        if (!file.open(QIODevice::ReadOnly)) {
            blog(LOG_WARNING, "[marshall-code] Could not open patches database resource");
            return;
        }
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isArray()) return;
    QJsonArray arr = doc.array();
    m_communityPatches.reserve(arr.size());

    for (const auto &val : arr) {
        QJsonObject obj = val.toObject();
        MarshallCommunityPatch patch;
        patch.id = obj["id"].toString();
        patch.title = obj["title"].toString();
        patch.artist = obj["artist"].toString();
        patch.slug = obj["slug"].toString();
        patch.url = obj["url"].toString();
        m_communityPatches.push_back(patch);
    }
    blog(LOG_INFO, "[marshall-code] Loaded %zu community patches into database", m_communityPatches.size());
}
