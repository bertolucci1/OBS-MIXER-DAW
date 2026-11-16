#include "daw-meter-widget.hpp"
#include <cmath>
#include <algorithm>

static constexpr float MIN_DB = -60.0f;
static constexpr float MAX_DB = 6.0f;
static constexpr float CLIP_THRESHOLD_DB = -0.1f;
static constexpr float DECAY_RATE_PER_SEC = 25.0f; // dB per second
static constexpr auto PEAK_HOLD_DURATION = std::chrono::milliseconds(1400);

DAWMeterWidget::DAWMeterWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    setCursor(Qt::PointingHandCursor);

    auto now = std::chrono::steady_clock::now();
    m_peakHoldTimeL = now;
    m_peakHoldTimeR = now;

    // 60 FPS update timer (16.6 ms)
    m_decayTimer = new QTimer(this);
    m_decayTimer->setInterval(16);
    connect(m_decayTimer, &QTimer::timeout, this, [this]() {
        // Read lock-free atomics
        float targetPeakL = m_peakL.load(std::memory_order_relaxed);
        float targetPeakR = m_peakR.load(std::memory_order_relaxed);

        // Convert magnitude multiplier/level to dB
        float targetDbL = (targetPeakL > 1e-5f) ? (20.0f * std::log10(targetPeakL)) : -100.0f;
        float targetDbR = (targetPeakR > 1e-5f) ? (20.0f * std::log10(targetPeakR)) : -100.0f;

        // Clip detection
        if (targetDbL >= CLIP_THRESHOLD_DB || targetDbR >= CLIP_THRESHOLD_DB ||
            m_clipL.load(std::memory_order_relaxed) || m_clipR.load(std::memory_order_relaxed)) {
            m_latchedClip = true;
        }

        // Smooth decay for display peaks (at 60Hz: decay dt is ~0.016s)
        constexpr float dt = 0.016f;
        constexpr float decayStep = DECAY_RATE_PER_SEC * dt;

        // Channel Left
        if (targetDbL >= m_displayPeakL) {
            m_displayPeakL = targetDbL;
        } else {
            m_displayPeakL = std::max(MIN_DB, m_displayPeakL - decayStep);
        }

        // Channel Right
        if (targetDbR >= m_displayPeakR) {
            m_displayPeakR = targetDbR;
        } else {
            m_displayPeakR = std::max(MIN_DB, m_displayPeakR - decayStep);
        }

        // Peak Hold logic
        auto nowTime = std::chrono::steady_clock::now();
        if (targetDbL >= m_peakHoldL) {
            m_peakHoldL = targetDbL;
            m_peakHoldTimeL = nowTime;
        } else if (nowTime - m_peakHoldTimeL > PEAK_HOLD_DURATION) {
            m_peakHoldL = std::max(MIN_DB, m_peakHoldL - (decayStep * 2.0f));
        }

        if (targetDbR >= m_peakHoldR) {
            m_peakHoldR = targetDbR;
            m_peakHoldTimeR = nowTime;
        } else if (nowTime - m_peakHoldTimeR > PEAK_HOLD_DURATION) {
            m_peakHoldR = std::max(MIN_DB, m_peakHoldR - (decayStep * 2.0f));
        }

        update();
    });
    m_decayTimer->start();
}

DAWMeterWidget::~DAWMeterWidget()
{
    detachSource();
}

void DAWMeterWidget::attachSource(obs_source_t *source)
{
    if (m_attachedSource == source) {
        return;
    }

    detachSource();

    if (!source) {
        return;
    }

    m_attachedSource = source;
    m_volmeter = obs_volmeter_create(OBS_FADER_LOG);
    if (m_volmeter) {
        obs_volmeter_set_peak_meter_type(m_volmeter, TRUE_PEAK_METER);
        obs_volmeter_attach_source(m_volmeter, source);
        obs_volmeter_add_callback(m_volmeter, volmeterCallback, this);
        m_channelCount = obs_volmeter_get_nr_channels(m_volmeter);
        if (m_channelCount < 1) m_channelCount = 2;
        m_stereo = (m_channelCount > 1);
    }
}

void DAWMeterWidget::detachSource()
{
    if (m_volmeter) {
        obs_volmeter_remove_callback(m_volmeter, volmeterCallback, this);
        obs_volmeter_detach_source(m_volmeter);
        obs_volmeter_destroy(m_volmeter);
        m_volmeter = nullptr;
    }
    m_attachedSource = nullptr;

    m_peakL.store(0.0f, std::memory_order_relaxed);
    m_peakR.store(0.0f, std::memory_order_relaxed);
    m_magL.store(0.0f, std::memory_order_relaxed);
    m_magR.store(0.0f, std::memory_order_relaxed);
    m_clipL.store(false, std::memory_order_relaxed);
    m_clipR.store(false, std::memory_order_relaxed);
}

void DAWMeterWidget::setStereo(bool stereo)
{
    m_stereo = stereo;
    update();
}

void DAWMeterWidget::resetPeakHold()
{
    m_peakHoldL = MIN_DB;
    m_peakHoldR = MIN_DB;
    m_displayPeakL = MIN_DB;
    m_displayPeakR = MIN_DB;
    update();
}

void DAWMeterWidget::resetClip()
{
    m_latchedClip = false;
    m_clipL.store(false, std::memory_order_relaxed);
    m_clipR.store(false, std::memory_order_relaxed);
    update();
}

void DAWMeterWidget::volmeterCallback(void *param,
                                     const float mag[MAX_AUDIO_CHANNELS],
                                     const float peak[MAX_AUDIO_CHANNELS],
                                     const float input_peak[MAX_AUDIO_CHANNELS])
{
    auto *self = static_cast<DAWMeterWidget *>(param);
    if (self) {
        self->updateLevels(mag, peak, input_peak);
    }
}

void DAWMeterWidget::updateLevels(const float mag[MAX_AUDIO_CHANNELS],
                                 const float peak[MAX_AUDIO_CHANNELS],
                                 const float input_peak[MAX_AUDIO_CHANNELS])
{
    float p0 = peak[0];
    float p1 = m_stereo ? peak[1] : peak[0];
    float m0 = mag[0];
    float m1 = m_stereo ? mag[1] : mag[0];

    m_peakL.store(p0, std::memory_order_relaxed);
    m_peakR.store(p1, std::memory_order_relaxed);
    m_magL.store(m0, std::memory_order_relaxed);
    m_magR.store(m1, std::memory_order_relaxed);

    if (input_peak[0] >= 1.0f || p0 >= 1.0f) {
        m_clipL.store(true, std::memory_order_relaxed);
    }
    if (input_peak[1] >= 1.0f || p1 >= 1.0f) {
        m_clipR.store(true, std::memory_order_relaxed);
    }
}

float DAWMeterWidget::levelToY(float db, float top, float height) const
{
    // Clamp to [MIN_DB, MAX_DB]
    float clamped = std::clamp(db, MIN_DB, MAX_DB);
    float normalized = (clamped - MIN_DB) / (MAX_DB - MIN_DB);
    // Invert: top is high levels (MAX_DB), bottom is low levels (MIN_DB)
    return top + height * (1.0f - normalized);
}

void DAWMeterWidget::drawChannelBar(QPainter &p, int x, int y, int width, int height,
                                    float magDb, float peakDb, float peakHoldDb, bool clip)
{
    // Background slot
    p.fillRect(x, y, width, height, QColor("#0D0F12"));
    p.setPen(QColor("#1A1E24"));
    p.drawRect(x, y, width - 1, height - 1);

    // Active meter height
    float currentY = levelToY(peakDb, static_cast<float>(y), static_cast<float>(height));
    int fillHeight = static_cast<int>(y + height - currentY);
    if (fillHeight > 0) {
        QRect fillRect(x + 1, static_cast<int>(currentY), width - 2, fillHeight);

        // Studio LED Multi-stop Gradient
        QLinearGradient grad(0, y + height, 0, y);
        // Map dB stops:
        // -60 dB (0.0): #008744 (Deep Green)
        // -18 dB (0.636): #00E676 (Bright Green)
        // -6 dB  (0.818): #FFD600 (Yellow)
        // -1 dB  (0.893): #FF6D00 (Orange)
        // 0 dB   (0.909): #D50000 (Red)
        // +6 dB  (1.0):   #FF1744 (Bright Red)
        grad.setColorAt(0.00f, QColor("#00693E"));
        grad.setColorAt(0.55f, QColor("#00C853"));
        grad.setColorAt(0.75f, QColor("#AEEA00"));
        grad.setColorAt(0.85f, QColor("#FFD600"));
        grad.setColorAt(0.92f, QColor("#FF6D00"));
        grad.setColorAt(1.00f, QColor("#FF1744"));

        p.fillRect(fillRect, grad);

        // Draw segmented LED horizontal grid lines
        p.setPen(QColor(10, 12, 16, 140));
        for (int gy = y; gy < y + height; gy += 3) {
            p.drawLine(x + 1, gy, x + width - 2, gy);
        }
    }

    // Peak Hold line
    if (peakHoldDb > MIN_DB + 1.0f) {
        int holdY = static_cast<int>(levelToY(peakHoldDb, static_cast<float>(y), static_cast<float>(height)));
        holdY = std::clamp(holdY, y, y + height - 2);

        QColor holdColor = (peakHoldDb >= 0.0f) ? QColor("#FF1744") :
                           (peakHoldDb >= -6.0f) ? QColor("#FFD600") : QColor("#FFFFFF");
        p.setPen(QPen(holdColor, 1.5));
        p.drawLine(x + 1, holdY, x + width - 2, holdY);
    }
}

void DAWMeterWidget::setOrientation(Qt::Orientation orient)
{
    if (m_orientation != orient) {
        m_orientation = orient;
        if (m_orientation == Qt::Horizontal) {
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        } else {
            setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        }
        updateGeometry();
        update();
    }
}

float DAWMeterWidget::levelToX(float db, float left, float width) const
{
    float clamped = std::clamp(db, MIN_DB, MAX_DB);
    float normalized = (clamped - MIN_DB) / (MAX_DB - MIN_DB);
    return left + width * normalized;
}

void DAWMeterWidget::drawChannelBarHorizontal(QPainter &p, int x, int y, int width, int height,
                                              float magDb, float peakDb, float peakHoldDb, bool clip)
{
    Q_UNUSED(magDb);
    Q_UNUSED(clip);
    p.fillRect(x, y, width, height, QColor("#0D0F12"));
    p.setPen(QColor("#1A1E24"));
    p.drawRect(x, y, width - 1, height - 1);

    float currentX = levelToX(peakDb, static_cast<float>(x), static_cast<float>(width));
    int fillW = static_cast<int>(currentX - x);
    if (fillW > 0) {
        QRect fillRect(x + 1, y + 1, std::min(fillW, width - 2), std::max(1, height - 2));
        QLinearGradient grad(x, 0, x + width, 0);
        grad.setColorAt(0.00f, QColor("#00693E"));
        grad.setColorAt(0.55f, QColor("#00C853"));
        grad.setColorAt(0.75f, QColor("#AEEA00"));
        grad.setColorAt(0.85f, QColor("#FFD600"));
        grad.setColorAt(0.92f, QColor("#FF6D00"));
        grad.setColorAt(1.00f, QColor("#FF1744"));
        p.fillRect(fillRect, grad);

        // Segmented LED vertical grid lines
        p.setPen(QColor(10, 12, 16, 140));
        for (int gx = x; gx < x + width; gx += 4) {
            p.drawLine(gx, y + 1, gx, y + height - 2);
        }
    }

    // Peak Hold line
    if (peakHoldDb > MIN_DB + 1.0f) {
        int holdX = static_cast<int>(levelToX(peakHoldDb, static_cast<float>(x), static_cast<float>(width)));
        holdX = std::clamp(holdX, x + 1, x + width - 2);
        QColor holdColor = (peakHoldDb >= 0.0f) ? QColor("#FF1744") :
                           (peakHoldDb >= -6.0f) ? QColor("#FFD600") : QColor("#FFFFFF");
        p.setPen(QPen(holdColor, 1.5));
        p.drawLine(holdX, y + 1, holdX, y + height - 2);
    }
}

void DAWMeterWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);

    int totalW = width();
    int totalH = height();

    if (m_orientation == Qt::Horizontal) {
        int clipW = 8;
        int meterW = std::max(10, totalW - clipW - 3);
        int clipX = totalW - clipW;

        // Clip box on the right
        p.fillRect(clipX, 1, clipW, totalH - 2, m_latchedClip ? QColor("#FF1744") : QColor("#220A0A"));
        p.setPen(QColor("#401010"));
        p.drawRect(clipX, 1, clipW - 1, totalH - 3);

        if (m_stereo) {
            int barH = std::max(2, (totalH - 3) / 2);
            drawChannelBarHorizontal(p, 0, 0, meterW, barH,
                m_magL.load(std::memory_order_relaxed), m_displayPeakL, m_peakHoldL, m_latchedClip);
            int y2 = totalH - barH;
            drawChannelBarHorizontal(p, 0, y2, meterW, barH,
                m_magR.load(std::memory_order_relaxed), m_displayPeakR, m_peakHoldR, m_latchedClip);
        } else {
            drawChannelBarHorizontal(p, 0, 0, meterW, totalH,
                m_magL.load(std::memory_order_relaxed), m_displayPeakL, m_peakHoldL, m_latchedClip);
        }
        return;
    }

    // Top: Clip Indicator LED Box
    int clipHeight = 10;
    QRect clipRect(2, 2, totalW - 4, clipHeight);
    if (m_latchedClip) {
        p.fillRect(clipRect, QColor("#FF1744"));
        p.setPen(QColor("#FFFFFF"));
        QFont f = p.font();
        f.setPixelSize(7);
        f.setBold(true);
        p.setFont(f);
        p.drawText(clipRect, Qt::AlignCenter, "CLIP");
    } else {
        p.fillRect(clipRect, QColor("#1A1D24"));
        p.setPen(QColor("#2E3440"));
        p.drawRect(clipRect.adjusted(0, 0, -1, -1));
    }

    // Meter area below clip box
    int meterY = clipHeight + 4;
    int meterH = totalH - meterY - 4;

    if (meterH <= 10) return;

    if (m_stereo) {
        int barW = (totalW - 6) / 2;
        if (barW < 4) barW = 4;
        int xL = 2;
        int xR = xL + barW + 2;

        drawChannelBar(p, xL, meterY, barW, meterH, m_magL.load(std::memory_order_relaxed),
                       m_displayPeakL, m_peakHoldL, m_latchedClip);
        drawChannelBar(p, xR, meterY, barW, meterH, m_magR.load(std::memory_order_relaxed),
                       m_displayPeakR, m_peakHoldR, m_latchedClip);
    } else {
        int barW = totalW - 4;
        drawChannelBar(p, 2, meterY, barW, meterH, m_magL.load(std::memory_order_relaxed),
                       m_displayPeakL, m_peakHoldL, m_latchedClip);
    }
}

void DAWMeterWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        resetClip();
        resetPeakHold();
    }
    QWidget::mousePressEvent(event);
}

QSize DAWMeterWidget::sizeHint() const
{
    if (m_orientation == Qt::Horizontal) {
        return QSize(100, 12);
    }
    return QSize(m_stereo ? 18 : 12, 220);
}

QSize DAWMeterWidget::minimumSizeHint() const
{
    if (m_orientation == Qt::Horizontal) {
        return QSize(40, 8);
    }
    return QSize(m_stereo ? 14 : 8, 80);
}
