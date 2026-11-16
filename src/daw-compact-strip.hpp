#pragma once

#include <QWidget>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QHBoxLayout>
#include <QColor>
#include <atomic>
#include <obs.h>
#include <obs-frontend-api.h>

class DAWMeterWidget;

class DAWCompactStrip : public QFrame {
    Q_OBJECT

public:
    explicit DAWCompactStrip(obs_source_t *source, int channelIndex, QWidget *parent = nullptr);
    ~DAWCompactStrip() override;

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
    void syncMasterGainUI(float masterMul, bool masterMuted);
    void applyMasterGain(float masterMul, bool masterMuted);
    void applyTrackColor(const QColor &color, bool saveToSettings = true);
    void updateVolumeDisplay(float volMul);

    void refreshFromSource();
    void updateFilterCount();

    bool isSelected() const { return m_isSelected; }
    void setSelected(bool selected);
    void prepareForRemoval();

signals:
    void soloChanged(DAWCompactStrip *strip, bool soloed);
    void nameChanged(DAWCompactStrip *strip, const QString &newName);
    void userVolumeChanged(obs_source_t *source, float userMul);
    void colorChanged(obs_source_t *source, const QColor &color);
    void deleteRequested(obs_source_t *source);
    void stripClicked(DAWCompactStrip *strip, Qt::KeyboardModifiers modifiers);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void onColorTagClicked();
    void onRenameClicked();
    void onDeleteClicked();
    void onMuteClicked();
    void onSoloClicked();
    void onMonitoringClicked();
    void onFaderChanged(int value);
    void onFXClicked();
    void onMarshallClicked();

private:
    void initUI();
    void hookSourceSignals();
    void unhookSourceSignals();

    static void onMuteSignal(void *param, calldata_t *data);
    static void onVolumeSignal(void *param, calldata_t *data);
    static void onRenameSignal(void *param, calldata_t *data);
    static void onMonitoringSignal(void *param, calldata_t *data);
    static void onFiltersChangedSignal(void *param, calldata_t *data);
    static void onRemoveSignal(void *param, calldata_t *data);

    void updateMonitoringButton(obs_monitoring_type type);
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
    QPushButton *m_colorTag = nullptr;
    QLabel *m_indexLabel = nullptr;
    QLabel *m_nameLabel = nullptr;
    QPushButton *m_btnRename = nullptr;
    QLabel *m_typeBadge = nullptr;
    QSlider *m_faderSlider = nullptr;
    DAWMeterWidget *m_meterWidget = nullptr;
    QLabel *m_dbLabel = nullptr;
    QPushButton *m_btnFX = nullptr;
    QPushButton *m_btnMute = nullptr;
    QPushButton *m_btnSolo = nullptr;
    QPushButton *m_btnMon = nullptr;
    QPushButton *m_btnMarshall = nullptr;
    QPushButton *m_btnDelete = nullptr;
};
