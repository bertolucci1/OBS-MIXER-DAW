#pragma once

#include <QWidget>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QColor>
#include <vector>
#include <atomic>

#include <obs.h>
#include <obs-frontend-api.h>

class DAWInsertRack;
class DAWMeterWidget;
class MarshallCodeEditor;

class DAWChannelStrip : public QFrame {
    Q_OBJECT

public:
    explicit DAWChannelStrip(obs_source_t *source, int channelIndex, QWidget *parent = nullptr);
    ~DAWChannelStrip() override;

    obs_source_t *source() const { return m_source; }
    int channelIndex() const { return m_channelIndex; }

    bool isSoloed() const { return m_soloed; }
    void setSoloed(bool soloed, bool notify = false);

    void setSavedMuteState(bool muted) { m_savedMuteState = muted; }
    bool savedMuteState() const { return m_savedMuteState; }

    QColor channelColor() const { return m_channelColor; }
    void setChannelIndex(int index);
    float userVolume() const { return m_userMul; }
    void setUserVolumeUI(float mul);
    void setUserVolume(float mul) { setUserVolumeUI(mul); }
    void applyMasterGain(float masterMul, bool masterMuted);
    void applyTrackColor(const QColor &color, bool saveToSettings = true);

    void refreshFromSource();
    void updateVolumeDisplay(float volMul);

    bool isSelected() const { return m_isSelected; }
    void setSelected(bool selected);
    void prepareForRemoval();

signals:
    void soloChanged(DAWChannelStrip *strip, bool soloed);
    void nameChanged(DAWChannelStrip *strip, const QString &newName);
    void userVolumeChanged(obs_source_t *source, float userMul);
    void colorChanged(obs_source_t *source, const QColor &color);
    void deleteRequested(obs_source_t *source);
    void stripClicked(DAWChannelStrip *strip, Qt::KeyboardModifiers modifiers);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void onColorTagClicked();
    void onRenameClicked();
    void onTrackNameEdited();
    void onDeleteSourceClicked();
    void onPolarityClicked();
    void onPanSliderChanged(int value);
    void onSyncOffsetChanged(int ms);
    void onMonitoringClicked();
    void onTrackMatrixClicked(int trackNumber);
    void onMuteClicked();
    void onSoloClicked();
    void onFaderSliderChanged(int value);
    void onMarshallCodeClicked();

private:
    void initUI();
    void hookSourceSignals();
    void unhookSourceSignals();

    // Signal handlers from libobs
    static void onMuteSignal(void *param, calldata_t *data);
    static void onVolumeSignal(void *param, calldata_t *data);
    static void onRenameSignal(void *param, calldata_t *data);
    static void onSyncSignal(void *param, calldata_t *data);
    static void onBalanceSignal(void *param, calldata_t *data);
    static void onMixersSignal(void *param, calldata_t *data);
    static void onMonitoringSignal(void *param, calldata_t *data);
    static void onRemoveSignal(void *param, calldata_t *data);

    void updateMonitoringButton(obs_monitoring_type type);
    void updateTrackMatrixUI(uint32_t mixers);
    void detectHardwareType(const QString &sourceName, const QString &sourceId);

    obs_source_t *m_source = nullptr;
    int m_channelIndex = 0;
    bool m_soloed = false;
    bool m_savedMuteState = false;
    bool m_isSelected = false;
    std::atomic<bool> m_updatingFromSignal{false};
    std::atomic<bool> m_inFaderChange{false};
    std::atomic<bool> m_inSignalChange{false};
    bool m_isMarshallDevice = false;
    QColor m_channelColor;
    float m_userMul = 1.0f;
    std::atomic<float> m_lastAppliedObsMul{-1.0f};

    // UI Widgets
    QFrame *m_headerFrame = nullptr;
    QPushButton *m_colorTag = nullptr;
    QLabel *m_trackIndexLabel = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QPushButton *m_btnRename = nullptr;
    QPushButton *m_btnDelete = nullptr;
    QLabel *m_typeBadge = nullptr;
    QPushButton *m_btnMarshallFX = nullptr;

    DAWInsertRack *m_insertRack = nullptr;

    QPushButton *m_btnPolarity = nullptr;
    QSlider *m_panSlider = nullptr;
    QLabel *m_panLabel = nullptr;
    QSpinBox *m_syncSpinBox = nullptr;

    QPushButton *m_btnMonitoring = nullptr;
    std::vector<QPushButton *> m_trackButtons;

    QPushButton *m_btnMute = nullptr;
    QPushButton *m_btnSolo = nullptr;

    QSlider *m_faderSlider = nullptr;
    QLabel *m_faderDbLabel = nullptr;
    DAWMeterWidget *m_meterWidget = nullptr;

    MarshallCodeEditor *m_codeEditor = nullptr;
};
