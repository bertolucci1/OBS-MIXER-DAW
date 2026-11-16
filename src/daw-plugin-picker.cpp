#include "daw-plugin-picker.hpp"
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QInputDialog>
#include <QMessageBox>
#include <QHeaderView>
#include <QApplication>
#include <QScreen>
#include <QKeyEvent>

// ---------------------------------------------------------------------------
// VSTScannerWorker
// ---------------------------------------------------------------------------
void VSTScannerWorker::doScan()
{
    std::vector<VSTPluginEntry> results;

    QStringList searchPaths;
    searchPaths << "C:/Program Files/Common Files/VST3"
                << "C:/Program Files/VSTPlugins"
                << "C:/Program Files/Steinberg/VSTPlugins"
                << "C:/Program Files/Common Files/VST2"
                << "C:/Program Files/Common Files/Steinberg/VST2";

    // Custom VST_PATH if set
    QString envVst = qEnvironmentVariable("VST_PATH");
    if (!envVst.isEmpty()) {
        searchPaths.append(envVst.split(';', Qt::SkipEmptyParts));
    }

    for (const QString &dirPath : searchPaths) {
        QDir dir(dirPath);
        if (!dir.exists()) continue;

        QDirIterator it(dirPath, QStringList() << "*.dll" << "*.vst3",
                        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);

        while (it.hasNext()) {
            QString fullPath = it.next();
            QFileInfo fi(fullPath);

            bool isVst3 = fullPath.endsWith(".vst3", Qt::CaseInsensitive);
            bool isDll = fullPath.endsWith(".dll", Qt::CaseInsensitive);

            if (!isVst3 && !isDll) continue;

            VSTPluginEntry entry;
            entry.path = fullPath;
            entry.name = fi.completeBaseName();
            entry.isVst3 = isVst3;

            // Vendor extraction from parent directory
            QDir parentDir = fi.dir();
            if (parentDir.dirName() != "VSTPlugins" && parentDir.dirName() != "VST3") {
                entry.vendor = parentDir.dirName();
            }

            // Deduplicate by path
            bool duplicate = false;
            for (const auto &existing : results) {
                if (existing.path.compare(entry.path, Qt::CaseInsensitive) == 0) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) {
                results.push_back(entry);
            }
        }
    }

    emit scanFinished(results);
}

// ---------------------------------------------------------------------------
// VSTScannerCache
// ---------------------------------------------------------------------------
VSTScannerCache &VSTScannerCache::instance()
{
    static VSTScannerCache s_instance;
    return s_instance;
}

VSTScannerCache::VSTScannerCache(QObject *parent)
    : QObject(parent)
{
    startScan();
}

VSTScannerCache::~VSTScannerCache()
{
    if (m_workerThread) {
        m_workerThread->quit();
        m_workerThread->wait(1000);
    }
}

void VSTScannerCache::startScan()
{
    if (m_workerThread && m_workerThread->isRunning()) return;

    m_workerThread = new QThread(this);
    auto *worker = new VSTScannerWorker();
    worker->moveToThread(m_workerThread);

    connect(m_workerThread, &QThread::started, worker, &VSTScannerWorker::doScan);
    connect(worker, &VSTScannerWorker::scanFinished, this, [this, worker](const std::vector<VSTPluginEntry> &plugins) {
        {
            QMutexLocker locker(&m_mutex);
            m_cachedPlugins = plugins;
            m_ready = true;
        }
        emit pluginsUpdated();
        worker->deleteLater();
        m_workerThread->quit();
    });

    m_workerThread->start();
}

std::vector<VSTPluginEntry> VSTScannerCache::getPlugins() const
{
    QMutexLocker locker(&m_mutex);
    return m_cachedPlugins;
}

// ---------------------------------------------------------------------------
// DAWPluginPickerPopup
// ---------------------------------------------------------------------------
DAWPluginPickerPopup::DAWPluginPickerPopup(QWidget *parent)
    : QDialog(parent, Qt::Popup | Qt::FramelessWindowHint)
{
    setObjectName("DAWPluginPickerPopup");
    setMinimumSize(320, 420);
    resize(340, 460);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    auto *headerLabel = new QLabel("INSERT PLUGIN / FX", this);
    headerLabel->setStyleSheet("font-size: 11px; font-weight: bold; color: #00D4FF; letter-spacing: 1px;");
    mainLayout->addWidget(headerLabel);

    // Instant search box
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName("DAWSearchBox");
    m_searchEdit->setPlaceholderText("Search VSTs, OBS filters, Presets...");
    mainLayout->addWidget(m_searchEdit);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &DAWPluginPickerPopup::onSearchTextChanged);

    // Tree widget
    m_pluginTree = new QTreeWidget(this);
    m_pluginTree->setObjectName("DAWPluginTree");
    m_pluginTree->setHeaderHidden(true);
    m_pluginTree->setRootIsDecorated(true);
    m_pluginTree->setAnimated(true);
    mainLayout->addWidget(m_pluginTree);

    connect(m_pluginTree, &QTreeWidget::itemActivated, this, &DAWPluginPickerPopup::onItemActivated);
    connect(m_pluginTree, &QTreeWidget::itemClicked, this, &DAWPluginPickerPopup::onItemActivated);

    // Bottom Presets Action Buttons
    auto *btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(6);

    m_btnSavePreset = new QPushButton("Save FX Chain...", this);
    m_btnSavePreset->setStyleSheet("background-color: #1E232B; color: #94A3B8; border: 1px solid #2D333E; border-radius: 3px; padding: 4px 8px; font-size: 10px; font-weight: bold;");
    btnLayout->addWidget(m_btnSavePreset);

    m_btnLoadPreset = new QPushButton("Manage Presets", this);
    m_btnLoadPreset->setStyleSheet("background-color: #1E232B; color: #94A3B8; border: 1px solid #2D333E; border-radius: 3px; padding: 4px 8px; font-size: 10px; font-weight: bold;");
    btnLayout->addWidget(m_btnLoadPreset);

    mainLayout->addLayout(btnLayout);

    connect(m_btnSavePreset, &QPushButton::clicked, this, &DAWPluginPickerPopup::onSavePresetClicked);
    connect(m_btnLoadPreset, &QPushButton::clicked, this, &DAWPluginPickerPopup::onLoadPresetClicked);

    // Refresh when background scan finishes
    connect(&VSTScannerCache::instance(), &VSTScannerCache::pluginsUpdated, this, [this]() {
        populateCategories(m_searchEdit->text());
    });
}

void DAWPluginPickerPopup::openForSource(obs_source_t *channelSource, int targetSlotIndex, const QPoint &globalPos)
{
    m_channelSource = channelSource;
    m_targetSlotIndex = targetSlotIndex;

    m_searchEdit->clear();
    populateCategories();

    // Ensure within screen bounds
    QScreen *screen = QApplication::screenAt(globalPos);
    QRect screenGeo = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);

    int posX = globalPos.x();
    int posY = globalPos.y();

    if (posX + width() > screenGeo.right()) {
        posX = screenGeo.right() - width() - 10;
    }
    if (posY + height() > screenGeo.bottom()) {
        posY = globalPos.y() - height() - 10;
    }

    move(posX, posY);
    show();
    m_searchEdit->setFocus();
}

void DAWPluginPickerPopup::populateCategories(const QString &searchFilter)
{
    m_pluginTree->clear();

    QString filter = searchFilter.trimmed().toLower();

    // 1. Native OBS Audio Filters
    struct NativeFilterDef {
        const char *id;
        const char *name;
        const char *category;
    };

    static const NativeFilterDef s_nativeFilters[] = {
        {"compressor_filter", "Compressor (Classic)", "Dynamics"},
        {"upward_compressor_filter", "Upward Compressor (OTT style)", "Dynamics"},
        {"limiter_filter", "Peak Limiter (Brickwall)", "Dynamics"},
        {"expander_filter", "Expander / Downward Gate", "Dynamics"},
        {"noise_gate_filter", "Noise Gate", "Dynamics"},
        {"eq_filter", "3-Band Parametric Equalizer", "EQ"},
        {"noise_suppress_filter_v2", "Noise Suppression (RNNoise / Speex)", "Restoration"},
        {"gain_filter", "Gain Stage (dB)", "Utility"},
        {"invert_polarity_filter", "Invert Polarity (Phase Flip Ø)", "Utility"},
    };

    m_nativeGroup = new QTreeWidgetItem(m_pluginTree);
    m_nativeGroup->setText(0, "NATIVE OBS FILTERS");
    m_nativeGroup->setFlags(Qt::ItemIsEnabled);

    int nativeMatchCount = 0;
    for (const auto &nf : s_nativeFilters) {
        QString name = QString::fromUtf8(nf.name);
        if (filter.isEmpty() || name.toLower().contains(filter) || QString(nf.category).toLower().contains(filter)) {
            auto *item = new QTreeWidgetItem(m_nativeGroup);
            item->setText(0, QString("%1 (%2)").arg(name, nf.category));
            item->setData(0, Qt::UserRole, "native");
            item->setData(0, Qt::UserRole + 1, QString(nf.id));
            item->setData(0, Qt::UserRole + 2, name);
            nativeMatchCount++;
        }
    }

    // 2. VST3 / VST2 Plugins from Cache
    auto vsts = VSTScannerCache::instance().getPlugins();

    m_vst3Group = new QTreeWidgetItem(m_pluginTree);
    m_vst3Group->setText(0, QString("VST3 PLUGINS (%1)").arg(vsts.size()));
    m_vst3Group->setFlags(Qt::ItemIsEnabled);

    m_vst2Group = new QTreeWidgetItem(m_pluginTree);
    m_vst2Group->setText(0, "VST2 PLUGINS");
    m_vst2Group->setFlags(Qt::ItemIsEnabled);

    int vst3MatchCount = 0;
    int vst2MatchCount = 0;

    for (const auto &v : vsts) {
        if (!filter.isEmpty() && !v.name.toLower().contains(filter) && !v.vendor.toLower().contains(filter)) {
            continue;
        }

        QTreeWidgetItem *targetGroup = v.isVst3 ? m_vst3Group : m_vst2Group;
        auto *item = new QTreeWidgetItem(targetGroup);
        QString label = v.vendor.isEmpty() ? v.name : QString("%1 — %2").arg(v.vendor, v.name);
        item->setText(0, label);
        item->setData(0, Qt::UserRole, "vst");
        item->setData(0, Qt::UserRole + 1, "vst_filter");
        item->setData(0, Qt::UserRole + 2, v.name);
        item->setData(0, Qt::UserRole + 3, v.path);

        if (v.isVst3) vst3MatchCount++;
        else vst2MatchCount++;
    }

    // 3. Channel Presets
    m_presetGroup = new QTreeWidgetItem(m_pluginTree);
    m_presetGroup->setText(0, "FX PRESETS / CHAINS");
    m_presetGroup->setFlags(Qt::ItemIsEnabled);

    QString presetsDir = getPresetsDirectory();
    QDir pDir(presetsDir);
    int presetMatchCount = 0;
    if (pDir.exists()) {
        QStringList pFiles = pDir.entryList(QStringList() << "*.json", QDir::Files);
        for (const QString &pf : pFiles) {
            QString pName = QFileInfo(pf).completeBaseName();
            if (filter.isEmpty() || pName.toLower().contains(filter)) {
                auto *item = new QTreeWidgetItem(m_presetGroup);
                item->setText(0, QString("Preset: %1").arg(pName));
                item->setData(0, Qt::UserRole, "preset");
                item->setData(0, Qt::UserRole + 1, pDir.absoluteFilePath(pf));
                presetMatchCount++;
            }
        }
    }

    // Expand groups if searching or has few items
    if (!filter.isEmpty()) {
        m_pluginTree->expandAll();
    } else {
        m_nativeGroup->setExpanded(true);
        m_vst3Group->setExpanded(true);
        m_vst2Group->setExpanded(false);
        m_presetGroup->setExpanded(presetMatchCount > 0);
    }
}

void DAWPluginPickerPopup::onSearchTextChanged(const QString &text)
{
    populateCategories(text);
}

void DAWPluginPickerPopup::onItemActivated(QTreeWidgetItem *item, int)
{
    if (!item || !m_channelSource) return;

    QString kind = item->data(0, Qt::UserRole).toString();
    if (kind.isEmpty()) return; // Category header clicked

    if (kind == "native") {
        QString filterId = item->data(0, Qt::UserRole + 1).toString();
        QString displayName = item->data(0, Qt::UserRole + 2).toString();
        insertSelectedFilter(filterId, displayName, QString());
        accept();
    } else if (kind == "vst") {
        QString filterId = item->data(0, Qt::UserRole + 1).toString();
        QString displayName = item->data(0, Qt::UserRole + 2).toString();
        QString vstPath = item->data(0, Qt::UserRole + 3).toString();
        insertSelectedFilter(filterId, displayName, vstPath);
        accept();
    } else if (kind == "preset") {
        QString presetPath = item->data(0, Qt::UserRole + 1).toString();
        applyPreset(presetPath);
        accept();
    }
}

void DAWPluginPickerPopup::insertSelectedFilter(const QString &filterId, const QString &displayName, const QString &vstPath)
{
    if (!m_channelSource) return;

    obs_data_t *settings = obs_data_create();

    if (!vstPath.isEmpty()) {
        obs_data_set_string(settings, "plugin_path", vstPath.toUtf8().constData());
        obs_data_set_string(settings, "vst_path", vstPath.toUtf8().constData());
    }

    obs_source_t *newFilter = obs_source_create(filterId.toUtf8().constData(),
                                                displayName.toUtf8().constData(),
                                                settings, nullptr);

    if (newFilter) {
        obs_source_filter_add(m_channelSource, newFilter);

        // 1-Click Workflow: Immediately open VST UI if it's a VST filter
        if (filterId == "vst_filter") {
            obs_properties_t *props = obs_source_properties(newFilter);
            if (props) {
                obs_property_t *openBtn = obs_properties_get(props, "open_vst_settings");
                if (!openBtn) openBtn = obs_properties_get(props, "open_interface");
                if (openBtn) {
                    obs_property_button_clicked(openBtn, newFilter);
                }
                obs_properties_destroy(props);
            }
        }

        obs_source_release(newFilter);
        emit filterInserted(m_channelSource, m_targetSlotIndex);
    }

    obs_data_release(settings);
}

QString DAWPluginPickerPopup::getPresetsDirectory() const
{
    char *cfgPath = obs_frontend_get_current_profile_path();
    QString baseDir;
    if (cfgPath) {
        baseDir = QString::fromUtf8(cfgPath) + "/obs-daw-workspace/presets";
        bfree(cfgPath);
    } else {
        baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/obs-studio/plugin_config/obs-daw-workspace/presets";
    }

    QDir().mkpath(baseDir);
    return baseDir;
}

void DAWPluginPickerPopup::onSavePresetClicked()
{
    if (!m_channelSource) return;

    bool ok = false;
    QString presetName = QInputDialog::getText(this, "Save Channel FX Chain",
                                              "Enter preset name:", QLineEdit::Normal,
                                              "Custom Chain", &ok);
    if (!ok || presetName.trimmed().isEmpty()) return;

    // Collect all filters currently on the source
    QJsonArray filterArray;

    struct FilterCollector {
        QJsonArray *arr;
    } context{&filterArray};

    obs_source_enum_filters(m_channelSource, [](obs_source_t *, obs_source_t *filter, void *param) {
        auto *ctx = static_cast<FilterCollector *>(param);
        if (!filter) return;

        QJsonObject obj;
        obj["id"] = QString::fromUtf8(obs_source_get_id(filter));
        obj["name"] = QString::fromUtf8(obs_source_get_name(filter));
        obj["enabled"] = obs_source_enabled(filter);

        obs_data_t *settings = obs_source_get_settings(filter);
        if (settings) {
            const char *jsonStr = obs_data_get_json(settings);
            if (jsonStr) {
                obj["settings"] = QString::fromUtf8(jsonStr);
            }
            obs_data_release(settings);
        }

        ctx->arr->append(obj);
    }, &context);

    if (filterArray.isEmpty()) {
        QMessageBox::information(this, "Save FX Chain", "This channel currently has no active filters to save.");
        return;
    }

    QJsonObject rootObj;
    rootObj["version"] = 1;
    rootObj["channel_name"] = QString::fromUtf8(obs_source_get_name(m_channelSource));
    rootObj["filters"] = filterArray;

    QJsonDocument doc(rootObj);
    QString outPath = getPresetsDirectory() + "/" + presetName.trimmed() + ".json";
    QFile file(outPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(doc.toJson());
        file.close();
        populateCategories();
    }
}

void DAWPluginPickerPopup::onLoadPresetClicked()
{
    populateCategories();
    if (m_presetGroup) {
        m_presetGroup->setExpanded(true);
    }
}

void DAWPluginPickerPopup::applyPreset(const QString &presetFilePath)
{
    if (!m_channelSource) return;

    QFile file(presetFilePath);
    if (!file.open(QIODevice::ReadOnly)) return;

    QByteArray data = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) return;

    QJsonObject root = doc.object();
    QJsonArray filterArray = root["filters"].toArray();

    for (int i = 0; i < filterArray.size(); ++i) {
        QJsonObject fObj = filterArray[i].toObject();
        QString id = fObj["id"].toString();
        QString name = fObj["name"].toString();
        bool enabled = fObj["enabled"].toBool(true);
        QString settingsJson = fObj["settings"].toString();

        obs_data_t *settings = nullptr;
        if (!settingsJson.isEmpty()) {
            settings = obs_data_create_from_json(settingsJson.toUtf8().constData());
        }

        obs_source_t *filter = obs_source_create(id.toUtf8().constData(),
                                                name.toUtf8().constData(),
                                                settings, nullptr);
        if (filter) {
            obs_source_set_enabled(filter, enabled);
            obs_source_filter_add(m_channelSource, filter);
            obs_source_release(filter);
        }

        if (settings) {
            obs_data_release(settings);
        }
    }

    emit filterInserted(m_channelSource, m_targetSlotIndex);
}

void DAWPluginPickerPopup::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        reject();
    } else {
        QDialog::keyPressEvent(event);
    }
}
