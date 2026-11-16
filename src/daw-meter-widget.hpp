#pragma once

#include <QWidget>
#include <QPainter>
#include <QPaintEvent>
#include <QMouseEvent>
#include <QTimer>
#include <atomic>
#include <vector>
#include <chrono>

#include <obs.h>
#include <obs-audio-controls.h>

class DAWMeterWidget : public QWidget {
    Q_OBJECT

public:
    explicit DAWMeterWidget(QWidget *parent = nullptr);
    ~DAWMeterWidget() override;

    void attachSource(obs_source_t *source);
    void detachSource();

    void setStereo(bool stereo);
    bool isStereo() const { return m_stereo; }

    void setOrientation(Qt::Orientation orient);
    Qt::Orientation orientation() const { return m_orientation; }

    void resetPeakHold();
    void resetClip();

    // Directly update levels from audio callback
    void updateLevels(const float mag[MAX_AUDIO_CHANNELS],
                      const float peak[MAX_AUDIO_CHANNELS],
                      const float input_peak[MAX_AUDIO_CHANNELS]);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

private:
    static void volmeterCallback(void *param,
                                 const float mag[MAX_AUDIO_CHANNELS],
                                 const float peak[MAX_AUDIO_CHANNELS],
                                 const float input_peak[MAX_AUDIO_CHANNELS]);

    float levelToY(float db, float top, float height) const;
    float levelToX(float db, float left, float width) const;
    void drawChannelBar(QPainter &p, int x, int y, int width, int height,
                        float magDb, float peakDb, float peakHoldDb, bool clip);
    void drawChannelBarHorizontal(QPainter &p, int x, int y, int width, int height,
                                  float magDb, float peakDb, float peakHoldDb, bool clip);

    obs_volmeter_t *m_volmeter = nullptr;
    obs_source_t *m_attachedSource = nullptr;

    Qt::Orientation m_orientation = Qt::Vertical;
    bool m_stereo = true;
    int m_channelCount = 2;

    // Lock-free values updated from libobs audio thread
    std::atomic<float> m_peakL{0.0f};
    std::atomic<float> m_peakR{0.0f};
    std::atomic<float> m_magL{0.0f};
    std::atomic<float> m_magR{0.0f};
    std::atomic<bool>  m_clipL{false};
    std::atomic<bool>  m_clipR{false};

    // UI thread state for smooth 60fps decay & peak hold
    float m_displayPeakL = -100.0f;
    float m_displayPeakR = -100.0f;
    float m_peakHoldL = -100.0f;
    float m_peakHoldR = -100.0f;
    std::chrono::steady_clock::time_point m_peakHoldTimeL;
    std::chrono::steady_clock::time_point m_peakHoldTimeR;

    bool m_latchedClip = false;

    // Internal 60fps timer for smooth repainting
    QTimer *m_decayTimer = nullptr;
};
