#pragma once

#include <QMainWindow>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QComboBox>
#include <QScrollArea>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QStackedWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <vector>
#include <map>
#include <memory>
#include <atomic>

#include <obs.h>
#include <obs-frontend-api.h>
#include <media-io/audio-io.h>

class DAWChannelStrip;
class DAWCompactStrip;
class DAWMeterWidget;
class MarshallCodeEditor;

enum class DAWLayoutMode {
    HybridVideoAndDAW,  // 50% Video / 50% DAW (F9)
    FullDAWConsole,     // 90% DAW Console + Mini PiP (F10)
    ClassicOBS          // Classic Docks (F11)
};

enum class DAWDisplayMode {
    Compact = 0, // Docked in bottom tray (< 320px)
    Full = 1     // Floating large window (>= 320px)
};

class DAWMainWorkspace : public QFrame {
    Q_OBJECT

public:
    explicit DAWMainWorkspace(QWidget *parent = nullptr);
    ~DAWMainWorkspace() override;

    void refreshAudioSources();
    void setLayoutMode(DAWLayoutMode mode);
    DAWLayoutMode currentLayoutMode() const { return m_currentLayoutMode; }

    DAWDisplayMode displayMode() const { return m_displayMode; }
    void setDisplayMode(DAWDisplayMode mode);

    QSize sizeHint() const override { return QSize(1024, 600); }
    QSize minimumSizeHint() const override { return QSize(300, 160); }

    const std::vector<DAWChannelStrip *> &channelStrips() const { return m_channelStrips; }
    const std::vector<DAWCompactStrip *> &compactStrips() const { return m_compactStrips; }

    static float masterGainMul() { return s_masterGainMul.load(); }
    static bool masterMuted() { return s_masterMuted.load(); }
    static bool isApplyingMasterGain() { return s_applyingMasterGain.load(); }
    void setMasterGainMul(float mul);
    void setMasterMuted(bool muted);

public slots:
    void ensureVisibleInMainWindow();
    void resetAllSolos();
    void toggleDockFloating();
    void onAddInputClicked();
    void onTemplatesMenuClicked();
    void onChannelDeleteRequested(obs_source_t *source);
    void deleteSelectedChannels();
    void clearAllCustomAudioSources(bool confirm = true);
    void deleteSourcesList(const std::vector<obs_source_t *> &sources, bool queueRefresh = true);
    void handleStripClicked(int clickedIndex, Qt::KeyboardModifiers modifiers);
    void selectAllStrips();
    void clearSelection();
    void setStripSelected(int index, bool selected);
    int selectedStripCount() const;
    std::vector<obs_source_t *> selectedSources() const;
    void updateSelectionUI();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private slots:
    void onRecordClicked();
    void onStreamClicked();
    void onVirtualCamClicked();
    void onReplayBufferClicked();
    void onMarshallCodeEditorClicked();
    void onMonitoringDeviceChanged(int index);
    void onLayoutBtnToggled();
    void onChannelSoloChanged(DAWChannelStrip *strip, bool soloed);
    void onCompactChannelSoloChanged(DAWCompactStrip *strip, bool soloed);
    void onDockFloatingChanged(bool floating);
    void onMasterSliderChanged(int value);
    void onMasterMuteClicked();
    void updateTransportUI();
    void updateTimecode();
    void updateSystemStats();

private:
    void initViews();
    void initCompactView();
    void initFullView();
    void populateMonitoringDevices();
    void hookFrontendEvents();
    void unhookFrontendEvents();
    void hookDockWidget();
    QDockWidget *findParentDock();
    void updateSoloResetButton();
    void updateDockButtons(bool floating);
    void updateMasterVolumeUI(float volMul);
    void updateMasterMuteUI(bool muted);
    void hookMasterAudio();
    void unhookMasterAudio();

    static void onFrontendEvent(enum obs_frontend_event event, void *private_data);
    static void onMasterAudioFrame(void *param, size_t mix_idx, struct audio_data *data);
    static bool enumAudioSourcesProc(void *data, obs_source_t *source);
    static bool enumMonitoringDevicesProc(void *data, const char *name, const char *id);

    DAWLayoutMode m_currentLayoutMode = DAWLayoutMode::FullDAWConsole;
    DAWDisplayMode m_displayMode = DAWDisplayMode::Full;
    bool m_dockHooked = false;

    // Root Stack (Page 0: Compact, Page 1: Full)
    QStackedWidget *m_viewStack = nullptr;

    // -----------------------------------------------------------------------
    // Page 0: Compact View (Bottom Tray Dock, height < 320px)
    // -----------------------------------------------------------------------
    QWidget *m_compactViewWidget = nullptr;
    QFrame *m_compactTopBar = nullptr;
    QLabel *m_compactBrandLabel = nullptr;
    QLabel *m_compactTimecodeLabel = nullptr;
    QPushButton *m_compactBtnMarshallCode = nullptr;
    QComboBox *m_compactDeviceSelector = nullptr;
    QPushButton *m_compactBtnSoloReset = nullptr;
    QPushButton *m_compactBtnAddInput = nullptr;
    QPushButton *m_compactBtnTemplates = nullptr;
    QPushButton *m_compactBtnDeleteSelected = nullptr;
    QPushButton *m_compactBtnDockToggle = nullptr;

    QFrame *m_compactMixerArea = nullptr;
    QScrollArea *m_compactScrollArea = nullptr;
    QWidget *m_compactStripsContainer = nullptr;
    QVBoxLayout *m_compactStripsLayout = nullptr;
    std::vector<DAWCompactStrip *> m_compactStrips;

    QFrame *m_compactMasterFrame = nullptr;
    QSlider *m_compactMasterSlider = nullptr;
    DAWMeterWidget *m_compactMasterMeter = nullptr;
    QLabel *m_compactMasterDb = nullptr;
    QPushButton *m_compactMasterMute = nullptr;

    // -----------------------------------------------------------------------
    // Page 1: Full View (Studio DAW Console, height >= 320px)
    // -----------------------------------------------------------------------
    QWidget *m_fullViewWidget = nullptr;
    QFrame *m_transportBar = nullptr;
    QPushButton *m_btnRecord = nullptr;
    QPushButton *m_btnStream = nullptr;
    QPushButton *m_btnVirtualCam = nullptr;
    QPushButton *m_btnReplayBuffer = nullptr;
    QPushButton *m_btnMarshallCode = nullptr;
    QLabel *m_timecodeLabel = nullptr;
    QComboBox *m_deviceSelector = nullptr;
    QPushButton *m_btnAddInput = nullptr;
    QPushButton *m_btnTemplates = nullptr;
    QPushButton *m_btnDeleteSelected = nullptr;
    QPushButton *m_btnFullDockToggle = nullptr;

    QToolButton *m_btnModeHybrid = nullptr;
    QToolButton *m_btnModeFullDAW = nullptr;
    QToolButton *m_btnModeClassic = nullptr;

    QLabel *m_cpuLabel = nullptr;
    QLabel *m_fpsLabel = nullptr;

    // Master Bus Widgets & State
    QFrame *m_masterStripFrame = nullptr;
    DAWMeterWidget *m_masterMeter = nullptr;
    QSlider *m_fullMasterSlider = nullptr;
    QLabel *m_fullMasterDb = nullptr;
    QPushButton *m_fullMasterMute = nullptr;

    float m_masterGainMul = 1.0f;
    bool m_masterMuted = false;
    bool m_audioCallbackConnected = false;
    static inline std::atomic<float> s_masterGainMul{1.0f};
    static inline std::atomic<bool> s_masterMuted{false};
    static inline std::atomic<bool> s_applyingMasterGain{false};

    // Channel Strip Container & Layout
    QScrollArea *m_scrollArea = nullptr;
    QWidget *m_stripsContainer = nullptr;
    QHBoxLayout *m_stripsLayout = nullptr;
    std::vector<DAWChannelStrip *> m_channelStrips;
    int m_lastSelectedStripIndex = -1;

    bool m_soloActive = false;

    // Timers
    QTimer *m_uiTimer = nullptr;
    QTimer *m_timecodeTimer = nullptr;
    QElapsedTimer m_recordElapsedTimer;
    QElapsedTimer m_streamElapsedTimer;
    int m_pollSourceTicks = 0;
};
