#include "daw-insert-rack.hpp"
#include "daw-plugin-picker.hpp"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QGroupBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QFileInfo>
#include <cmath>

static const char *MIME_OBS_FILTER = "application/x-obs-filter";

// ---------------------------------------------------------------------------
// DAWFloatingFXWindow
// ---------------------------------------------------------------------------
DAWFloatingFXWindow::DAWFloatingFXWindow(obs_source_t *filterSource, QWidget *parent)
    : QDialog(parent, Qt::Tool | Qt::WindowStaysOnTopHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint)
    , m_filter(filterSource)
{
    setObjectName("DAWFloatingFXWindow");
    setAttribute(Qt::WA_DeleteOnClose);

    if (m_filter) {
        obs_source_get_ref(m_filter);
    }

    const char *name = obs_source_get_name(m_filter);
    const char *id = obs_source_get_id(m_filter);
    setWindowTitle(QString("FX: %1 (%2)").arg(QString::fromUtf8(name), QString::fromUtf8(id)));
    setMinimumWidth(320);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(8);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto *container = new QWidget(scroll);
    m_contentLayout = new QVBoxLayout(container);
    m_contentLayout->setContentsMargins(4, 4, 4, 4);
    m_contentLayout->setSpacing(10);

    buildPropertiesUI();

    scroll->setWidget(container);
    mainLayout->addWidget(scroll);

    resize(360, 420);
}

DAWFloatingFXWindow::~DAWFloatingFXWindow()
{
    if (m_filter) {
        obs_source_release(m_filter);
        m_filter = nullptr;
    }
}

// ---------------------------------------------------------------------------
// DAWFloatingRackDialog
// ---------------------------------------------------------------------------
DAWFloatingRackDialog::DAWFloatingRackDialog(obs_source_t *source, QWidget *parent)
    : QDialog(parent, Qt::Tool | Qt::WindowStaysOnTopHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint)
{
    setObjectName("DAWFloatingRackDialog");
    setAttribute(Qt::WA_DeleteOnClose);
    const char *name = obs_source_get_name(source);
    setWindowTitle(QString("FX RACK: %1").arg(name ? QString::fromUtf8(name) : "Track"));
    setFixedWidth(160);
    setStyleSheet("QDialog#DAWFloatingRackDialog { background-color: #121417; }");

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);

    auto *rack = new DAWInsertRack(this);
    rack->attachSource(source);
    layout->addWidget(rack);

    resize(160, 380);
}

void DAWFloatingRackDialog::closeEvent(QCloseEvent *event)
{
    emit rackClosed();
    QDialog::closeEvent(event);
}

void DAWFloatingFXWindow::buildPropertiesUI()
{
    if (!m_filter) return;

    obs_properties_t *props = obs_source_properties(m_filter);
    obs_data_t *settings = obs_source_get_settings(m_filter);

    if (!props || !settings) {
        if (props) obs_properties_destroy(props);
        if (settings) obs_data_release(settings);
        return;
    }

    obs_property_t *prop = obs_properties_first(props);
    while (prop) {
        if (!obs_property_visible(prop)) {
            obs_property_next(&prop);
            continue;
        }

        const char *propName = obs_property_name(prop);
        const char *propDesc = obs_property_description(prop);
        enum obs_property_type type = obs_property_get_type(prop);

        QString labelText = QString::fromUtf8(propDesc ? propDesc : propName);

        if (type == OBS_PROPERTY_FLOAT) {
            double minVal = obs_property_float_min(prop);
            double maxVal = obs_property_float_max(prop);
            double step = obs_property_float_step(prop);
            double currentVal = obs_data_get_double(settings, propName);

            auto *rowLayout = new QVBoxLayout();
            auto *topRow = new QHBoxLayout();

            auto *label = new QLabel(labelText, this);
            label->setStyleSheet("color: #CBD5E1; font-weight: 600; font-size: 10px;");
            topRow->addWidget(label);

            auto *spin = new QDoubleSpinBox(this);
            spin->setRange(minVal, maxVal);
            spin->setSingleStep(step > 0 ? step : 0.1);
            spin->setValue(currentVal);
            spin->setStyleSheet("background-color: #0E1013; color: #00D4FF; border: 1px solid #282E37; font-family: monospace; font-size: 10px;");
            topRow->addWidget(spin);

            rowLayout->addLayout(topRow);

            auto *slider = new QSlider(Qt::Horizontal, this);
            slider->setRange(0, 1000);
            double norm = (maxVal > minVal) ? ((currentVal - minVal) / (maxVal - minVal)) : 0.0;
            slider->setValue(static_cast<int>(norm * 1000.0));
            slider->setStyleSheet("QSlider::groove:horizontal { height: 4px; background: #252A33; border-radius: 2px; } "
                                  "QSlider::sub-page:horizontal { background: #00D4FF; border-radius: 2px; } "
                                  "QSlider::handle:horizontal { background: #E2E8F0; width: 12px; margin: -4px 0; border-radius: 6px; }");
            rowLayout->addWidget(slider);

            std::string pNameStr(propName);
            connect(slider, &QSlider::valueChanged, this, [this, pNameStr, spin, minVal, maxVal](int val) {
                double target = minVal + (val / 1000.0) * (maxVal - minVal);
                spin->blockSignals(true);
                spin->setValue(target);
                spin->blockSignals(false);

                obs_data_t *s = obs_source_get_settings(m_filter);
                obs_data_set_double(s, pNameStr.c_str(), target);
                obs_source_update(m_filter, s);
                obs_data_release(s);
            });

            connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, pNameStr, slider, minVal, maxVal](double target) {
                slider->blockSignals(true);
                double norm = (maxVal > minVal) ? ((target - minVal) / (maxVal - minVal)) : 0.0;
                slider->setValue(static_cast<int>(norm * 1000.0));
                slider->blockSignals(false);

                obs_data_t *s = obs_source_get_settings(m_filter);
                obs_data_set_double(s, pNameStr.c_str(), target);
                obs_source_update(m_filter, s);
                obs_data_release(s);
            });

            m_contentLayout->addLayout(rowLayout);

        } else if (type == OBS_PROPERTY_INT) {
            int minVal = obs_property_int_min(prop);
            int maxVal = obs_property_int_max(prop);
            int step = obs_property_int_step(prop);
            int currentVal = static_cast<int>(obs_data_get_int(settings, propName));

            auto *rowLayout = new QHBoxLayout();
            auto *label = new QLabel(labelText, this);
            label->setStyleSheet("color: #CBD5E1; font-weight: 600; font-size: 10px;");
            rowLayout->addWidget(label);

            auto *spin = new QSpinBox(this);
            spin->setRange(minVal, maxVal);
            spin->setSingleStep(step > 0 ? step : 1);
            spin->setValue(currentVal);
            spin->setStyleSheet("background-color: #0E1013; color: #00D4FF; border: 1px solid #282E37; font-family: monospace; font-size: 10px;");
            rowLayout->addWidget(spin);

            std::string pNameStr(propName);
            connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this, pNameStr](int target) {
                obs_data_t *s = obs_source_get_settings(m_filter);
                obs_data_set_int(s, pNameStr.c_str(), target);
                obs_source_update(m_filter, s);
                obs_data_release(s);
            });

            m_contentLayout->addLayout(rowLayout);

        } else if (type == OBS_PROPERTY_BOOL) {
            bool currentVal = obs_data_get_bool(settings, propName);
            auto *check = new QCheckBox(labelText, this);
            check->setChecked(currentVal);
            check->setStyleSheet("color: #CBD5E1; font-weight: 600; font-size: 10px;");

            std::string pNameStr(propName);
            connect(check, &QCheckBox::toggled, this, [this, pNameStr](bool checked) {
                obs_data_t *s = obs_source_get_settings(m_filter);
                obs_data_set_bool(s, pNameStr.c_str(), checked);
                obs_source_update(m_filter, s);
                obs_data_release(s);
            });

            m_contentLayout->addWidget(check);

        } else if (type == OBS_PROPERTY_LIST) {
            auto *rowLayout = new QHBoxLayout();
            auto *label = new QLabel(labelText, this);
            label->setStyleSheet("color: #CBD5E1; font-weight: 600; font-size: 10px;");
            rowLayout->addWidget(label);

            auto *combo = new QComboBox(this);
            combo->setStyleSheet("background-color: #0E1013; color: #CBD5E1; border: 1px solid #282E37; border-radius: 2px; font-size: 10px;");

            size_t count = obs_property_list_item_count(prop);
            enum obs_combo_format format = obs_property_list_format(prop);

            for (size_t i = 0; i < count; ++i) {
                const char *itemText = obs_property_list_item_name(prop, i);
                if (format == OBS_COMBO_FORMAT_STRING) {
                    const char *itemVal = obs_property_list_item_string(prop, i);
                    combo->addItem(QString::fromUtf8(itemText), QString::fromUtf8(itemVal));
                } else if (format == OBS_COMBO_FORMAT_INT) {
                    long long itemVal = obs_property_list_item_int(prop, i);
                    combo->addItem(QString::fromUtf8(itemText), QVariant(itemVal));
                }
            }

            if (format == OBS_COMBO_FORMAT_STRING) {
                const char *cur = obs_data_get_string(settings, propName);
                int idx = combo->findData(QString::fromUtf8(cur));
                if (idx >= 0) combo->setCurrentIndex(idx);
            } else if (format == OBS_COMBO_FORMAT_INT) {
                long long cur = obs_data_get_int(settings, propName);
                int idx = combo->findData(QVariant(cur));
                if (idx >= 0) combo->setCurrentIndex(idx);
            }

            std::string pNameStr(propName);
            connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, pNameStr, combo, format](int) {
                obs_data_t *s = obs_source_get_settings(m_filter);
                if (format == OBS_COMBO_FORMAT_STRING) {
                    QString val = combo->currentData().toString();
                    obs_data_set_string(s, pNameStr.c_str(), val.toUtf8().constData());
                } else if (format == OBS_COMBO_FORMAT_INT) {
                    long long val = combo->currentData().toLongLong();
                    obs_data_set_int(s, pNameStr.c_str(), val);
                }
                obs_source_update(m_filter, s);
                obs_data_release(s);
            });

            rowLayout->addWidget(combo);
            m_contentLayout->addLayout(rowLayout);
        }

        obs_property_next(&prop);
    }

    obs_properties_destroy(props);
    obs_data_release(settings);
}

// ---------------------------------------------------------------------------
// DAWInsertSlotWidget
// ---------------------------------------------------------------------------
DAWInsertSlotWidget::DAWInsertSlotWidget(DAWInsertRack *rack, int slotIndex, QWidget *parent)
    : QFrame(parent)
    , m_rack(rack)
    , m_slotIndex(slotIndex)
{
    setObjectName("DAWInsertSlot");
    setAcceptDrops(true);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(2, 0, 2, 0);
    layout->setSpacing(3);

    // Bypass LED button
    m_btnBypass = new QPushButton(this);
    m_btnBypass->setObjectName("DAWBtnSlotBypass");
    m_btnBypass->setCursor(Qt::PointingHandCursor);
    m_btnBypass->setToolTip("Bypass / Enable Filter (1-Click)");
    layout->addWidget(m_btnBypass);

    // Filter Name / 1-Click GUI button
    m_btnName = new QPushButton(this);
    m_btnName->setObjectName("DAWBtnSlotName");
    m_btnName->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_btnName->setCursor(Qt::PointingHandCursor);
    m_btnName->setToolTip("Click to open VST interface / Filter Parameters");
    layout->addWidget(m_btnName);

    // Remove button (×)
    m_btnRemove = new QPushButton("×", this);
    m_btnRemove->setObjectName("DAWBtnSlotRemove");
    m_btnRemove->setCursor(Qt::PointingHandCursor);
    m_btnRemove->setToolTip("Remove Effect from Slot");
    layout->addWidget(m_btnRemove);

    // Empty Slot "+ Add" button
    m_btnAdd = new QPushButton(QString("[ + Slot %1 ]").arg(m_slotIndex + 1), this);
    m_btnAdd->setObjectName("DAWBtnSlotAdd");
    m_btnAdd->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_btnAdd->setCursor(Qt::PointingHandCursor);
    layout->addWidget(m_btnAdd);

    connect(m_btnBypass, &QPushButton::clicked, this, &DAWInsertSlotWidget::onBypassClicked);
    connect(m_btnName, &QPushButton::clicked, this, &DAWInsertSlotWidget::onOpenGUIClicked);
    connect(m_btnRemove, &QPushButton::clicked, this, &DAWInsertSlotWidget::onRemoveClicked);
    connect(m_btnAdd, &QPushButton::clicked, this, &DAWInsertSlotWidget::onAddClicked);

    clearSlot();
}

DAWInsertSlotWidget::~DAWInsertSlotWidget()
{
    disconnectFilterSignals();
    if (m_filterSource) {
        obs_source_release(m_filterSource);
        m_filterSource = nullptr;
    }
}

void DAWInsertSlotWidget::clearSlot()
{
    disconnectFilterSignals();
    if (m_filterSource) {
        obs_source_release(m_filterSource);
        m_filterSource = nullptr;
    }
    m_channelSource = nullptr;

    setProperty("empty", true);
    m_btnBypass->setVisible(false);
    m_btnName->setVisible(false);
    m_btnRemove->setVisible(false);
    m_btnAdd->setVisible(true);

    style()->unpolish(this);
    style()->polish(this);
}

void DAWInsertSlotWidget::setFilter(obs_source_t *channelSource, obs_source_t *filterSource)
{
    if (m_channelSource == channelSource && m_filterSource == filterSource) {
        updateVisualState();
        return;
    }

    disconnectFilterSignals();
    if (filterSource) {
        obs_source_get_ref(filterSource);
    }
    if (m_filterSource) {
        obs_source_release(m_filterSource);
    }

    m_channelSource = channelSource;
    m_filterSource = filterSource;

    if (!m_filterSource) {
        clearSlot();
        return;
    }

    setProperty("empty", false);
    m_btnBypass->setVisible(true);
    m_btnName->setVisible(true);
    m_btnRemove->setVisible(true);
    m_btnAdd->setVisible(false);

    connectFilterSignals();
    updateVisualState();
}

void DAWInsertSlotWidget::updateVisualState()
{
    if (!m_filterSource) return;

    bool enabled = obs_source_enabled(m_filterSource);
    m_btnBypass->setProperty("enabledFilter", enabled);
    m_btnName->setProperty("bypassed", !enabled);

    const char *name = obs_source_get_name(m_filterSource);
    const char *id = obs_source_get_id(m_filterSource);

    QString displayName = QString::fromUtf8(name);
    // If it's vst_filter, try getting plugin_path filename
    if (strcmp(id, "vst_filter") == 0) {
        obs_data_t *s = obs_source_get_settings(m_filterSource);
        if (s) {
            const char *path = obs_data_get_string(s, "plugin_path");
            if (path && *path) {
                QString fn = QFileInfo(QString::fromUtf8(path)).completeBaseName();
                if (!fn.isEmpty()) {
                    displayName = fn;
                }
            }
            obs_data_release(s);
        }
    }

    m_btnName->setText(displayName);

    style()->unpolish(m_btnBypass);
    style()->polish(m_btnBypass);
    style()->unpolish(m_btnName);
    style()->polish(m_btnName);
    style()->unpolish(this);
    style()->polish(this);
}

void DAWInsertSlotWidget::connectFilterSignals()
{
    if (!m_filterSource) return;
    signal_handler_t *sh = obs_source_get_signal_handler(m_filterSource);
    if (sh) {
        signal_handler_connect(sh, "enable", onFilterEnabledChanged, this);
    }
}

void DAWInsertSlotWidget::disconnectFilterSignals()
{
    if (!m_filterSource) return;
    signal_handler_t *sh = obs_source_get_signal_handler(m_filterSource);
    if (sh) {
        signal_handler_disconnect(sh, "enable", onFilterEnabledChanged, this);
    }
}

void DAWInsertSlotWidget::onFilterEnabledChanged(void *param, calldata_t *)
{
    auto *self = static_cast<DAWInsertSlotWidget *>(param);
    if (self) {
        QMetaObject::invokeMethod(self, [self]() {
            self->updateVisualState();
        }, Qt::QueuedConnection);
    }
}

void DAWInsertSlotWidget::onBypassClicked()
{
    if (!m_filterSource) return;
    bool current = obs_source_enabled(m_filterSource);
    obs_source_set_enabled(m_filterSource, !current);
    updateVisualState();
}

void DAWInsertSlotWidget::onOpenGUIClicked()
{
    if (!m_filterSource) return;

    const char *id = obs_source_get_id(m_filterSource);

    // 1-Click VST Interface opening
    if (strcmp(id, "vst_filter") == 0) {
        obs_properties_t *props = obs_source_properties(m_filterSource);
        if (props) {
            obs_property_t *openBtn = obs_properties_get(props, "open_vst_settings");
            if (!openBtn) openBtn = obs_properties_get(props, "open_interface");
            if (!openBtn) openBtn = obs_properties_get(props, "open_editor");
            if (openBtn) {
                obs_property_button_clicked(openBtn, m_filterSource);
            } else {
                // Fallback to floating properties view
                auto *dlg = new DAWFloatingFXWindow(m_filterSource, this);
                dlg->show();
            }
            obs_properties_destroy(props);
        }
    } else {
        // Native OBS Filters (Compressor, EQ, Limiter, Expander, Gate, Gain):
        // Open compact studio popover with custom knobs & sliders!
        auto *dlg = new DAWFloatingFXWindow(m_filterSource, this);
        dlg->show();
    }
}

void DAWInsertSlotWidget::onRemoveClicked()
{
    if (m_channelSource && m_filterSource) {
        obs_source_filter_remove(m_channelSource, m_filterSource);
        if (m_rack) {
            m_rack->refreshRack();
        }
    }
}

void DAWInsertSlotWidget::onAddClicked()
{
    emit openPickerRequested(m_slotIndex, mapToGlobal(QPoint(0, height())));
}

// Drag & Drop Implementation
void DAWInsertSlotWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_filterSource) {
        m_dragStartPos = event->pos();
    }
    QFrame::mousePressEvent(event);
}

void DAWInsertSlotWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!(event->buttons() & Qt::LeftButton) || !m_filterSource) {
        QFrame::mouseMoveEvent(event);
        return;
    }

    if ((event->pos() - m_dragStartPos).manhattanLength() < QApplication::startDragDistance()) {
        return;
    }

    auto *drag = new QDrag(this);
    auto *mimeData = new QMimeData();

    QByteArray encoded;
    QDataStream stream(&encoded, QIODevice::WriteOnly);
    quintptr srcPtr = reinterpret_cast<quintptr>(m_channelSource);
    quintptr filterPtr = reinterpret_cast<quintptr>(m_filterSource);
    stream << srcPtr << filterPtr << m_slotIndex;

    mimeData->setData(MIME_OBS_FILTER, encoded);
    drag->setMimeData(mimeData);

    // Create drag pixmap badge
    QPixmap pixmap(width(), height());
    render(&pixmap);
    drag->setPixmap(pixmap);
    drag->setHotSpot(event->pos());

    drag->exec(Qt::CopyAction | Qt::MoveAction);
}

void DAWInsertSlotWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasFormat(MIME_OBS_FILTER)) {
        event->acceptProposedAction();
        setStyleSheet("border: 1px solid #00D4FF; background-color: #262D38;");
    }
}

void DAWInsertSlotWidget::dropEvent(QDropEvent *event)
{
    setStyleSheet("");

    if (!event->mimeData()->hasFormat(MIME_OBS_FILTER)) return;

    QByteArray encoded = event->mimeData()->data(MIME_OBS_FILTER);
    QDataStream stream(&encoded, QIODevice::ReadOnly);
    quintptr rawChannel = 0;
    quintptr rawFilter = 0;
    int srcSlot = -1;
    stream >> rawChannel >> rawFilter >> srcSlot;

    auto *draggedChannel = reinterpret_cast<obs_source_t *>(rawChannel);
    auto *draggedFilter = reinterpret_cast<obs_source_t *>(rawFilter);

    if (!draggedFilter || !m_channelSource) return;

    if (draggedChannel == m_channelSource) {
        // Reordering inside the same channel strip
        obs_source_filter_set_index(m_channelSource, draggedFilter, static_cast<size_t>(m_slotIndex));
    } else {
        // Inter-channel cloning with settings
        const char *id = obs_source_get_id(draggedFilter);
        const char *name = obs_source_get_name(draggedFilter);
        obs_data_t *settings = obs_source_get_settings(draggedFilter);

        obs_source_t *cloned = obs_source_create(id, name, settings, nullptr);
        if (cloned) {
            obs_source_filter_add(m_channelSource, cloned);
            obs_source_filter_set_index(m_channelSource, cloned, static_cast<size_t>(m_slotIndex));
            obs_source_release(cloned);
        }
        if (settings) {
            obs_data_release(settings);
        }
    }

    event->acceptProposedAction();
    if (m_rack) {
        m_rack->refreshRack();
    }
}

// ---------------------------------------------------------------------------
// DAWInsertRack
// ---------------------------------------------------------------------------
DAWInsertRack::DAWInsertRack(QWidget *parent)
    : QFrame(parent)
{
    setObjectName("DAWInsertRack");

    m_slotsLayout = new QVBoxLayout(this);
    m_slotsLayout->setContentsMargins(2, 2, 2, 2);
    m_slotsLayout->setSpacing(2);

    m_pickerPopup = new DAWPluginPickerPopup(this);
    connect(m_pickerPopup, &DAWPluginPickerPopup::filterInserted, this, &DAWInsertRack::onFilterInserted);

    // Initial 8 slots
    for (int i = 0; i < 8; ++i) {
        auto *slot = new DAWInsertSlotWidget(this, i, this);
        connect(slot, &DAWInsertSlotWidget::openPickerRequested, this, [this](int slotIdx, const QPoint &pos) {
            if (m_channelSource && m_pickerPopup) {
                m_pickerPopup->openForSource(m_channelSource, slotIdx, pos);
            }
        });
        m_slotsLayout->addWidget(slot);
        m_slotWidgets.push_back(slot);
    }
}

DAWInsertRack::~DAWInsertRack()
{
    detachSource();
}

void DAWInsertRack::attachSource(obs_source_t *source)
{
    if (m_channelSource == source) return;

    detachSource();

    m_channelSource = source;
    if (m_channelSource) {
        obs_source_get_ref(m_channelSource);
        hookChannelSignals();
        refreshRack();
    }
}

void DAWInsertRack::detachSource()
{
    if (m_channelSource) {
        unhookChannelSignals();
        obs_source_release(m_channelSource);
        m_channelSource = nullptr;
    }
    for (auto *w : m_slotWidgets) {
        w->clearSlot();
    }
}

void DAWInsertRack::hookChannelSignals()
{
    if (!m_channelSource) return;
    signal_handler_t *sh = obs_source_get_signal_handler(m_channelSource);
    if (sh) {
        signal_handler_connect(sh, "filter_add", onFilterAdded, this);
        signal_handler_connect(sh, "filter_remove", onFilterRemoved, this);
        signal_handler_connect(sh, "reorder_filters", onFiltersReordered, this);
    }
}

void DAWInsertRack::unhookChannelSignals()
{
    if (!m_channelSource) return;
    signal_handler_t *sh = obs_source_get_signal_handler(m_channelSource);
    if (sh) {
        signal_handler_disconnect(sh, "filter_add", onFilterAdded, this);
        signal_handler_disconnect(sh, "filter_remove", onFilterRemoved, this);
        signal_handler_disconnect(sh, "reorder_filters", onFiltersReordered, this);
    }
}

void DAWInsertRack::onFilterAdded(void *param, calldata_t *)
{
    auto *self = static_cast<DAWInsertRack *>(param);
    if (self) {
        QMetaObject::invokeMethod(self, [self]() { self->refreshRack(); }, Qt::QueuedConnection);
    }
}

void DAWInsertRack::onFilterRemoved(void *param, calldata_t *)
{
    auto *self = static_cast<DAWInsertRack *>(param);
    if (self) {
        QMetaObject::invokeMethod(self, [self]() { self->refreshRack(); }, Qt::QueuedConnection);
    }
}

void DAWInsertRack::onFiltersReordered(void *param, calldata_t *)
{
    auto *self = static_cast<DAWInsertRack *>(param);
    if (self) {
        QMetaObject::invokeMethod(self, [self]() { self->refreshRack(); }, Qt::QueuedConnection);
    }
}

void DAWInsertRack::onFilterInserted(obs_source_t *, int)
{
    refreshRack();
}

void DAWInsertRack::refreshRack()
{
    if (!m_channelSource) return;

    std::vector<obs_source_t *> filters;
    struct EnumData {
        std::vector<obs_source_t *> *list;
    } data{&filters};

    obs_source_enum_filters(m_channelSource, [](obs_source_t *, obs_source_t *filter, void *param) {
        auto *d = static_cast<EnumData *>(param);
        if (filter) {
            d->list->push_back(filter);
        }
    }, &data);

    size_t neededSlots = std::max(static_cast<size_t>(8), filters.size() + 1);

    // Expand widgets if more than current count
    while (m_slotWidgets.size() < neededSlots) {
        int idx = static_cast<int>(m_slotWidgets.size());
        auto *slot = new DAWInsertSlotWidget(this, idx, this);
        connect(slot, &DAWInsertSlotWidget::openPickerRequested, this, [this](int slotIdx, const QPoint &pos) {
            if (m_channelSource && m_pickerPopup) {
                m_pickerPopup->openForSource(m_channelSource, slotIdx, pos);
            }
        });
        m_slotsLayout->addWidget(slot);
        m_slotWidgets.push_back(slot);
    }

    // Populate slots with filters
    for (size_t i = 0; i < m_slotWidgets.size(); ++i) {
        if (i < filters.size()) {
            m_slotWidgets[i]->setFilter(m_channelSource, filters[i]);
        } else {
            m_slotWidgets[i]->clearSlot();
        }
    }
}
