#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QTimer>
#include <vector>
#include <functional>

#ifdef _WIN32
#include <windows.h>
#include <mmeapi.h>
#endif

class QNetworkAccessManager;

enum class MarshallConnectionState {
    Disconnected,   // No Marshall CODE USB device detected
    PortBusy,       // Marshall CODE detected, but USB MIDI port is held by another app (e.g. Chrome / Web MIDI)
    Connected       // Successfully connected and ready to transmit
};

struct MarshallCommunityPatch {
    QString id;
    QString title;
    QString artist;
    QString slug;
    QString url;
};

struct MarshallCodePreset {
    int index = 0;
    QString name;
    QString category;
    QString artist;

    // Pre-Amp & Tone Stack
    bool ampOn = true;
    QString ampModel = "CL DSL";
    int ampModelIndex = 6;
    int gain = 60;
    int bass = 50;
    int middle = 50;
    int treble = 55;
    int volume = 65;
    int gate = 20;
    bool gateOn = true;

    // Power Amp & Cabinet
    bool powerAmpOn = true;
    QString powerAmpModel = "Classic Marshall 100W";
    int powerAmpModelIndex = 0;
    int presence = 50;
    int resonance = 40;

    bool cabOn = true;
    QString cabModel = "1960 4x12";
    int cabModelIndex = 0;

    // Pre-FX (Pedals)
    bool preFxOn = false;
    QString preFxModel = "Compressor";
    int preFxModelIndex = 0;
    int preFxP1 = 50; // Tone / Drive / Freq / Semi
    int preFxP2 = 50; // Ratio / Tone / Sens / Fine
    int preFxP3 = 50; // Compression / Level / Res / Mix
    int preFxP4 = 50; // Level / Contour / Level / Regen

    // Modulation
    bool modOn = false;
    QString modModel = "Chorus";
    int modModelIndex = 0;
    int modSpeed = 50;
    int modDepth = 50;
    int modTone = 50;
    int modRegen = 50;

    // Delay
    bool delayOn = false;
    QString delayModel = "Studio Delay";
    int delayModelIndex = 0;
    int delayTime = 50;
    int delayFeedback = 50;
    int delayFrequency = 50;
    int delayLevel = 50;

    // Reverb
    bool revOn = true;
    QString revModel = "Room";
    int revModelIndex = 0;
    int revDecay = 50;
    int revPreDelay = 20;
    int revTone = 50;
    int revLevel = 35;
};

class MarshallCodeController : public QObject {
    Q_OBJECT

public:
    static MarshallCodeController &instance();

    MarshallConnectionState state() const { return m_state; }
    bool isConnected() const { return m_state == MarshallConnectionState::Connected; }
    bool isDetected() const { return m_deviceDetected; }
    QString deviceName() const { return m_deviceName; }
    QString statusDetails() const { return m_statusDetails; }
    int currentPresetIndex() const { return m_currentPreset; }

    void rescanDevices();
    void selectPreset(int presetIndex);
    void applyPreset(const MarshallCodePreset &p);

    // Live Parameter CC Control (Official Marshall CODE Specification)
    void setGain(int value);
    void setBass(int value);
    void setMiddle(int value);
    void setTreble(int value);
    void setVolume(int value);
    void setPresence(int value);
    void setResonance(int value);
    void setGate(int value);

    // Block enables
    void setPreFxEnabled(bool enabled);
    void setAmpEnabled(bool enabled);
    void setModEnabled(bool enabled);
    void setDelayEnabled(bool enabled);
    void setReverbEnabled(bool enabled);
    void setPowerAmpEnabled(bool enabled);
    void setCabEnabled(bool enabled);

    // Model Selectors
    void setAmpModel(int modelIndex);
    void setPowerAmpModel(int modelIndex);
    void setCabModel(int modelIndex);
    void setPreFxModel(int modelIndex);
    void setModModel(int modelIndex);
    void setDelayModel(int modelIndex);
    void setReverbModel(int modelIndex);

    // FX Specific Parameters
    void setPreFxP1(int value);
    void setPreFxP2(int value);
    void setPreFxP3(int value);
    void setPreFxP4(int value);

    void setModSpeed(int value);
    void setModDepth(int value);
    void setModTone(int value);
    void setModRegen(int value);

    void setDelayTime(int value);
    void setDelayFeedback(int value);
    void setDelayFrequency(int value);
    void setDelayLevel(int value);

    void setReverbDecay(int value);
    void setReverbPreDelay(int value);
    void setReverbTone(int value);
    void setReverbLevel(int value);

    // Global / Master Controls
    void setMasterVolume(int value);
    void triggerTapTempo();
    void setTunerEnabled(bool enabled);

    // Direct SysEx serialization and slot saving
    bool savePresetToSlotDirect(const MarshallCodePreset &p, int slotIndex);
    static std::vector<unsigned char> buildSysExFromPreset(const MarshallCodePreset &p, int slotIndex);
    static MarshallCodePreset parsePresetFromCommands(const std::vector<std::vector<int>> &commands,
                                                      const QString &name = "",
                                                      const QString &artist = "");

    // Batch CC and SysEx transmission
    bool sendRawCommands(const std::vector<std::vector<int>> &commands);
    bool sendSysEx(const std::vector<unsigned char> &data);

    // Online patch loader from marshallcode.tools
    void fetchAndApplyPatch(const QString &urlOrId, std::function<void(bool ok, const QString &msg)> callback = nullptr);
    void savePatchToAmp(const QString &urlOrId, int slotIndex, std::function<void(bool ok, const QString &msg)> callback = nullptr);

    // Presets & Community Database
    const std::vector<MarshallCodePreset> &factoryPresets() const { return m_presets; }
    const std::vector<MarshallCommunityPatch> &communityPatches() const { return m_communityPatches; }
    MarshallCodePreset getPreset(int index) const;
    MarshallCodePreset activePreset() const { return m_activePreset; }
    void updateCurrentPresetData(const MarshallCodePreset &p);

signals:
    void connectionChanged(bool connected, const QString &deviceName);
    void connectionStatusUpdated(MarshallConnectionState state, const QString &deviceName, const QString &details);
    void presetChanged(int index, const MarshallCodePreset &preset);
    void parameterChanged(const QString &paramName, int value);
    void patchFetchFinished(bool success, const QString &message);
    void patchSaveFinished(bool success, const QString &message);

private slots:
    void onAutoScanTimer();

private:
    explicit MarshallCodeController(QObject *parent = nullptr);
    ~MarshallCodeController() override;

    bool ensurePortOpen();
    void sendShortMsg(unsigned char status, unsigned char data1, unsigned char data2);
    void sendCC(int cc, int value);
    void initFactoryPresets();
    void loadCommunityPatches();

    MarshallConnectionState m_state = MarshallConnectionState::Disconnected;
    bool m_deviceDetected = false;
    QString m_deviceName;
    QString m_statusDetails;
    int m_currentPreset = 0;
    MarshallCodePreset m_activePreset;

    QTimer *m_autoScanTimer = nullptr;
    QNetworkAccessManager *m_netManager = nullptr;

#ifdef _WIN32
    HMIDIOUT m_hMidiOut = nullptr;
    UINT m_outDevId = 0;
    bool m_outDevIdValid = false;
#endif

    std::vector<MarshallCodePreset> m_presets;
    std::vector<MarshallCommunityPatch> m_communityPatches;
};
