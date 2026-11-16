#include "daw-template-manager.hpp"
#include "daw-main-workspace.hpp"
#include "daw-channel-strip.hpp"
#include "daw-compact-strip.hpp"

#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFileDialog>
#include <QMessageBox>
#include <QInputDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QListWidget>
#include <QTableWidget>
#include <QHeaderView>

#include <QFileInfo>

// ----------------------------------------------------------------------------
// DAWTemplateManager Implementation
// ----------------------------------------------------------------------------

QString DAWTemplateManager::getTemplatesDir()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    // e.g. C:/Users/<User>/AppData/Roaming/obs-studio
    if (base.isEmpty()) {
        base = QDir::homePath() + "/AppData/Roaming/obs-studio";
    }
    QString path = base + "/plugin_config/obs-daw-workspace/templates";
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return dir.absolutePath();
}

QList<DAWTemplate> DAWTemplateManager::getFactoryTemplates()
{
    QList<DAWTemplate> list;

    // 1. MIDAS MR18 - 18 Ch Banda Completa
    {
        DAWTemplate t;
        t.name = "MIDAS MR18 - 18 Ch Banda Completa";
        t.description = "Configuración completa de 18 canales para banda en vivo: batería acústica (8 ch), bajo (2 ch), guitarras eléctricas CODE 50 (2 ch), teclados estéreo (2 ch), voces (2 ch), talkback y pista/click.";
        t.masterVolume = 1.0f;
        t.masterMuted = false;
        t.isFactory = true;

        struct TrackDef {
            const char *name;
            const char *color;
            float vol;
            float pan;
            obs_monitoring_type mon;
        };

        const TrackDef defs[18] = {
            {"CH 01 - Bombo (Kick)",          "#EF4444", 1.00f, 0.50f, OBS_MONITORING_TYPE_NONE},
            {"CH 02 - Redoblante (Snare)",     "#F97316", 0.90f, 0.50f, OBS_MONITORING_TYPE_NONE},
            {"CH 03 - Hi-Hat",                 "#F59E0B", 0.70f, 0.40f, OBS_MONITORING_TYPE_NONE},
            {"CH 04 - Tom 1 (Rack High)",      "#EAB308", 0.85f, 0.45f, OBS_MONITORING_TYPE_NONE},
            {"CH 05 - Tom 2 (Rack Mid)",       "#84CC16", 0.85f, 0.55f, OBS_MONITORING_TYPE_NONE},
            {"CH 06 - Tom 3 (Floor)",          "#22C55E", 0.85f, 0.65f, OBS_MONITORING_TYPE_NONE},
            {"CH 07 - Overhead L",             "#10B981", 0.75f, 0.20f, OBS_MONITORING_TYPE_NONE},
            {"CH 08 - Overhead R",             "#14B8A6", 0.75f, 0.80f, OBS_MONITORING_TYPE_NONE},
            {"CH 09 - Bajo Directo (DI)",      "#06B6D4", 0.95f, 0.50f, OBS_MONITORING_TYPE_NONE},
            {"CH 10 - Bajo Mic Cab",           "#0EA5E9", 0.70f, 0.50f, OBS_MONITORING_TYPE_NONE},
            {"CH 11 - Guitarra CODE 50 (L)",   "#3B82F6", 0.85f, 0.35f, OBS_MONITORING_TYPE_NONE},
            {"CH 12 - Guitarra Lead (R)",      "#6366F1", 0.85f, 0.65f, OBS_MONITORING_TYPE_NONE},
            {"CH 13 - Teclado / Piano (L)",    "#8B5CF6", 0.80f, 0.30f, OBS_MONITORING_TYPE_NONE},
            {"CH 14 - Teclado / Sintetizador (R)", "#A855F7", 0.80f, 0.70f, OBS_MONITORING_TYPE_NONE},
            {"CH 15 - Voz Principal (Lead Vox)", "#EC4899", 1.00f, 0.50f, OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT},
            {"CH 16 - Coros / Armonía",         "#F43F5E", 0.80f, 0.45f, OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT},
            {"CH 17 - Talkback / Presentador",  "#D946EF", 0.90f, 0.50f, OBS_MONITORING_TYPE_MONITOR_ONLY},
            {"CH 18 - Pistas / Click / Metrónomo", "#64748B", 0.85f, 0.50f, OBS_MONITORING_TYPE_MONITOR_ONLY}
        };

        for (int i = 0; i < 18; ++i) {
            DAWTrackTemplate tr;
            tr.channelIndex = i + 1;
            tr.name = defs[i].name;
            tr.color = defs[i].color;
            tr.volumeMul = defs[i].vol;
            tr.pan = defs[i].pan;
            tr.muted = false;
            tr.monitoringType = defs[i].mon;
            tr.mixers = 0x3F;
            tr.sourceTypeId = "wasapi_input_capture";
            t.tracks.push_back(tr);
        }
        list.push_back(t);
    }

    // 2. MIDAS MR18 - 8 Ch Acústico / Voces
    {
        DAWTemplate t;
        t.name = "MIDAS MR18 - 8 Ch Acústico / Voces";
        t.description = "Sesión acústica íntima: 2 voces con monitoreo, 2 guitarras acústicas estéreo, piano estéreo, percusión acústica/cajón y micrófono de sala/ambiente.";
        t.masterVolume = 1.0f;
        t.masterMuted = false;
        t.isFactory = true;

        struct TrackDef {
            const char *name;
            const char *color;
            float vol;
            float pan;
            obs_monitoring_type mon;
        };

        const TrackDef defs[8] = {
            {"CH 01 - Voz Principal",          "#EC4899", 1.00f, 0.50f, OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT},
            {"CH 02 - Coros / 2da Voz",        "#F43F5E", 0.85f, 0.55f, OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT},
            {"CH 03 - Guitarra Acústica 1",    "#F59E0B", 0.85f, 0.35f, OBS_MONITORING_TYPE_NONE},
            {"CH 04 - Guitarra Acústica 2",    "#EAB308", 0.85f, 0.65f, OBS_MONITORING_TYPE_NONE},
            {"CH 05 - Piano L",                "#8B5CF6", 0.80f, 0.30f, OBS_MONITORING_TYPE_NONE},
            {"CH 06 - Piano R",                "#3B82F6", 0.80f, 0.70f, OBS_MONITORING_TYPE_NONE},
            {"CH 07 - Bajo Acústico / Cajón",  "#06B6D4", 0.90f, 0.50f, OBS_MONITORING_TYPE_NONE},
            {"CH 08 - Mic Sala / Ambiente",    "#10B981", 0.60f, 0.50f, OBS_MONITORING_TYPE_NONE}
        };

        for (int i = 0; i < 8; ++i) {
            DAWTrackTemplate tr;
            tr.channelIndex = i + 1;
            tr.name = defs[i].name;
            tr.color = defs[i].color;
            tr.volumeMul = defs[i].vol;
            tr.pan = defs[i].pan;
            tr.muted = false;
            tr.monitoringType = defs[i].mon;
            tr.mixers = 0x3F;
            tr.sourceTypeId = "wasapi_input_capture";
            t.tracks.push_back(tr);
        }
        list.push_back(t);
    }

    // 3. MIDAS MR18 + CODE 50 Live Streaming
    {
        DAWTemplate t;
        t.name = "MIDAS MR18 + CODE 50 Live Streaming";
        t.description = "Configuración integral de streaming en vivo: Micrófono de streamer e invitado, guitarra Marshall CODE 50 en vivo vía USB, audio de juego/PC, música de fondo, Discord y alertas.";
        t.masterVolume = 1.0f;
        t.masterMuted = false;
        t.isFactory = true;

        struct TrackDef {
            const char *name;
            const char *color;
            float vol;
            float pan;
            obs_monitoring_type mon;
        };

        const TrackDef defs[8] = {
            {"CH 01 - Mic Streamer",           "#EC4899", 1.00f, 0.50f, OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT},
            {"CH 02 - Mic Invitado / Co-host", "#F43F5E", 0.90f, 0.50f, OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT},
            {"CH 03 - Marshall CODE 50 (Guitarra)", "#F59E0B", 0.85f, 0.50f, OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT},
            {"CH 04 - Audio PC / Sistema",     "#06B6D4", 0.75f, 0.50f, OBS_MONITORING_TYPE_NONE},
            {"CH 05 - Música Fondo (Spotify)", "#22C55E", 0.50f, 0.50f, OBS_MONITORING_TYPE_NONE},
            {"CH 06 - Discord / Llamada",      "#6366F1", 0.80f, 0.50f, OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT},
            {"CH 07 - Efectos Sonido / SFX",   "#A855F7", 0.70f, 0.50f, OBS_MONITORING_TYPE_NONE},
            {"CH 08 - Alertas Stream / TTS",   "#EAB308", 0.75f, 0.50f, OBS_MONITORING_TYPE_NONE}
        };

        for (int i = 0; i < 8; ++i) {
            DAWTrackTemplate tr;
            tr.channelIndex = i + 1;
            tr.name = defs[i].name;
            tr.color = defs[i].color;
            tr.volumeMul = defs[i].vol;
            tr.pan = defs[i].pan;
            tr.muted = false;
            tr.monitoringType = defs[i].mon;
            tr.mixers = 0x3F;
            tr.sourceTypeId = (i == 3) ? "wasapi_output_capture" : "wasapi_input_capture";
            t.tracks.push_back(tr);
        }
        list.push_back(t);
    }

    // 4. MIDAS MR18 - Monitoreo In-Ear (IEM) / En vivo
    {
        DAWTemplate t;
        t.name = "MIDAS MR18 - Monitoreo In-Ear (IEM) / En vivo";
        t.description = "Configuración optimizada para retorno por auriculares in-ear (IEM) en escenario con monitoreo activo en tiempo real para todos los músicos.";
        t.masterVolume = 1.0f;
        t.masterMuted = false;
        t.isFactory = true;

        for (int i = 1; i <= 12; ++i) {
            DAWTrackTemplate tr;
            tr.channelIndex = i;
            tr.name = QString("CH %1 - IEM Retorno").arg(i, 2, 10, QChar('0'));
            tr.color = "#00D4FF";
            tr.volumeMul = 0.85f;
            tr.pan = 0.5f;
            tr.muted = false;
            tr.monitoringType = OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT;
            tr.mixers = 0x3F;
            tr.sourceTypeId = "wasapi_input_capture";
            t.tracks.push_back(tr);
        }
        list.push_back(t);
    }

    return list;
}

QList<DAWTemplate> DAWTemplateManager::getUserTemplates()
{
    QList<DAWTemplate> list;
    QDir dir(getTemplatesDir());
    QStringList files = dir.entryList(QStringList() << "*.json", QDir::Files, QDir::Name);

    for (const QString &fileName : files) {
        QString fullPath = dir.filePath(fileName);
        DAWTemplate tmpl;
        if (importTemplateFromFile(fullPath, tmpl)) {
            tmpl.isFactory = false;
            list.push_back(tmpl);
        }
    }
    return list;
}

static QJsonObject serializeTemplate(const DAWTemplate &tmpl)
{
    QJsonObject root;
    root["name"] = tmpl.name;
    root["description"] = tmpl.description;
    root["masterVolume"] = static_cast<double>(tmpl.masterVolume);
    root["masterMuted"] = tmpl.masterMuted;

    QJsonArray tracksArray;
    for (const auto &tr : tmpl.tracks) {
        QJsonObject trackObj;
        trackObj["channelIndex"] = tr.channelIndex;
        trackObj["name"] = tr.name;
        trackObj["color"] = tr.color;
        trackObj["volumeMul"] = static_cast<double>(tr.volumeMul);
        trackObj["pan"] = static_cast<double>(tr.pan);
        trackObj["muted"] = tr.muted;
        trackObj["monitoringType"] = static_cast<int>(tr.monitoringType);
        trackObj["mixers"] = static_cast<int>(tr.mixers);
        trackObj["sourceTypeId"] = tr.sourceTypeId;

        QJsonArray filtersArray;
        for (const auto &f : tr.filters) {
            QJsonObject fObj;
            fObj["name"] = f.name;
            fObj["id"] = f.id;
            fObj["enabled"] = f.enabled;
            fObj["settings"] = f.settingsJson;
            filtersArray.append(fObj);
        }
        trackObj["filters"] = filtersArray;
        tracksArray.append(trackObj);
    }
    root["tracks"] = tracksArray;
    return root;
}

static bool deserializeTemplate(const QJsonObject &root, DAWTemplate &outTmpl)
{
    outTmpl.name = root["name"].toString();
    outTmpl.description = root["description"].toString();
    outTmpl.masterVolume = static_cast<float>(root["masterVolume"].toDouble(1.0));
    outTmpl.masterMuted = root["masterMuted"].toBool(false);
    outTmpl.tracks.clear();

    QJsonArray tracksArray = root["tracks"].toArray();
    for (const auto &tVal : tracksArray) {
        QJsonObject trackObj = tVal.toObject();
        DAWTrackTemplate tr;
        tr.channelIndex = trackObj["channelIndex"].toInt(1);
        tr.name = trackObj["name"].toString();
        tr.color = trackObj["color"].toString("#3B82F6");
        tr.volumeMul = static_cast<float>(trackObj["volumeMul"].toDouble(1.0));
        tr.pan = static_cast<float>(trackObj["pan"].toDouble(0.5));
        tr.muted = trackObj["muted"].toBool(false);
        tr.monitoringType = static_cast<obs_monitoring_type>(trackObj["monitoringType"].toInt(0));
        tr.mixers = static_cast<uint32_t>(trackObj["mixers"].toInt(0x3F));
        tr.sourceTypeId = trackObj["sourceTypeId"].toString("wasapi_input_capture");

        QJsonArray filtersArray = trackObj["filters"].toArray();
        for (const auto &fVal : filtersArray) {
            QJsonObject fObj = fVal.toObject();
            DAWFilterTemplate f;
            f.name = fObj["name"].toString();
            f.id = fObj["id"].toString();
            f.enabled = fObj["enabled"].toBool(true);
            f.settingsJson = fObj["settings"].toString();
            tr.filters.push_back(f);
        }
        outTmpl.tracks.push_back(tr);
    }
    return !outTmpl.name.isEmpty();
}

bool DAWTemplateManager::saveUserTemplate(const DAWTemplate &tmpl)
{
    QString safeName = tmpl.name;
    safeName.replace('/', '_').replace('\\', '_').replace(':', '_').replace('*', '_')
            .replace('?', '_').replace('"', '_').replace('<', '_').replace('>', '_').replace('|', '_');
    QString filePath = getTemplatesDir() + "/" + safeName + ".json";
    return exportTemplateToFile(tmpl, filePath);
}

bool DAWTemplateManager::deleteUserTemplate(const QString &templateName)
{
    QString safeName = templateName;
    safeName.replace('/', '_').replace('\\', '_').replace(':', '_').replace('*', '_')
            .replace('?', '_').replace('"', '_').replace('<', '_').replace('>', '_').replace('|', '_');
    QString filePath = getTemplatesDir() + "/" + safeName + ".json";
    return QFile::remove(filePath);
}

bool DAWTemplateManager::exportTemplateToFile(const DAWTemplate &tmpl, const QString &filePath)
{
    QFileInfo fi(filePath);
    QDir().mkpath(fi.absolutePath());

    QJsonObject root = serializeTemplate(tmpl);
    QJsonDocument doc(root);
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

bool DAWTemplateManager::importTemplateFromFile(const QString &filePath, DAWTemplate &outTmpl)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    QByteArray data = file.readAll();
    file.close();

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }
    return deserializeTemplate(doc.object(), outTmpl);
}

DAWTemplate DAWTemplateManager::captureCurrentWorkspace(DAWMainWorkspace *workspace, const QString &name, const QString &description)
{
    DAWTemplate tmpl;
    tmpl.name = name;
    tmpl.description = description;
    tmpl.masterVolume = workspace->masterGainMul();
    tmpl.masterMuted = workspace->masterMuted();
    tmpl.isFactory = false;

    const auto &strips = workspace->channelStrips();
    int idx = 1;
    for (auto *strip : strips) {
        obs_source_t *src = strip->source();
        if (!src) continue;

        DAWTrackTemplate tr;
        tr.channelIndex = idx++;
        tr.name = QString::fromUtf8(obs_source_get_name(src));
        tr.color = strip->channelColor().name();
        tr.volumeMul = strip->userVolume();
        tr.pan = obs_source_get_balance_value(src);
        tr.muted = obs_source_muted(src);
        tr.monitoringType = obs_source_get_monitoring_enabled(src) ? OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT : OBS_MONITORING_TYPE_NONE;
        tr.mixers = obs_source_get_audio_mixers(src);
        tr.sourceTypeId = QString::fromUtf8(obs_source_get_id(src));

        struct FilterEnumParam {
            DAWTrackTemplate *target;
        } fparam{&tr};

        obs_source_enum_filters(src, [](obs_source_t *, obs_source_t *filter, void *param) {
            auto *p = static_cast<FilterEnumParam *>(param);
            DAWFilterTemplate f;
            f.name = QString::fromUtf8(obs_source_get_name(filter));
            f.id = QString::fromUtf8(obs_source_get_id(filter));
            f.enabled = obs_source_enabled(filter);

            obs_data_t *settings = obs_source_get_settings(filter);
            if (settings) {
                f.settingsJson = QString::fromUtf8(obs_data_get_json(settings));
                obs_data_release(settings);
            }
            p->target->filters.push_back(f);
        }, &fparam);

        tmpl.tracks.push_back(tr);
    }
    return tmpl;
}

void DAWTemplateManager::cleanupLegacyTemplateScenes()
{
    obs_source_t *curSceneSrc = obs_frontend_get_current_scene();
    struct obs_frontend_source_list scenes = {};
    obs_frontend_get_scenes(&scenes);

    for (size_t i = 0; i < scenes.sources.num; ++i) {
        obs_source_t *scSrc = scenes.sources.array[i];
        if (!scSrc) continue;
        if (curSceneSrc && scSrc == curSceneSrc) continue;

        const char *name = obs_source_get_name(scSrc);
        if (!name) continue;

        QString nameStr = QString::fromUtf8(name);
        if (nameStr.startsWith("MIDAS MR18", Qt::CaseInsensitive)) {
            obs_scene_t *sc = obs_scene_from_source(scSrc);
            if (sc) {
                struct ItemCheck {
                    int count = 0;
                } check;
                obs_scene_enum_items(sc, [](obs_scene_t *, obs_sceneitem_t *, void *param) {
                    auto *c = static_cast<ItemCheck *>(param);
                    c->count++;
                    return true;
                }, &check);

                // If empty leftover template scene from previous runs, safely remove it
                if (check.count == 0) {
                    obs_source_remove(scSrc);
                }
            }
        }
    }

    obs_frontend_source_list_free(&scenes);
    if (curSceneSrc) {
        obs_source_release(curSceneSrc);
    }
}

bool DAWTemplateManager::applyTemplateToWorkspace(DAWMainWorkspace *workspace, const DAWTemplate &tmpl, bool createMissingSources, bool replaceExistingSources)
{
    if (!workspace) return false;

    // 0. Clean up any empty leftover template scenes from legacy runs
    cleanupLegacyTemplateScenes();

    // 1. Reemplazar entradas existentes si se solicita (por defecto true en producción DAW)
    if (replaceExistingSources) {
        workspace->clearAllCustomAudioSources(false);
    }

    // 2. Obtener la escena activa actual SIN crear ni alterar escenas en OBS
    obs_source_t *sceneSrc = obs_frontend_get_current_scene();
    obs_scene_t *scene = sceneSrc ? obs_scene_from_source(sceneSrc) : nullptr;

    // 3. Aplicar niveles del bus Master
    workspace->setMasterGainMul(tmpl.masterVolume);
    workspace->setMasterMuted(tmpl.masterMuted);

    // 4. Crear o configurar cada pista de la plantilla en la escena activa
    for (const auto &tt : tmpl.tracks) {
        obs_source_t *src = obs_get_source_by_name(tt.name.toUtf8().constData());
        if (src && obs_source_removed(src)) {
            obs_source_release(src);
            src = nullptr;
        }

        if (!src && createMissingSources) {
            QString typeId = tt.sourceTypeId.isEmpty() ? "wasapi_input_capture" : tt.sourceTypeId;
            src = obs_source_create(typeId.toUtf8().constData(), tt.name.toUtf8().constData(), nullptr, nullptr);
            if (src && scene) {
                obs_scene_add(scene, src);
            }
        } else if (src && scene) {
            obs_sceneitem_t *item = obs_scene_find_source(scene, tt.name.toUtf8().constData());
            if (!item) {
                obs_scene_add(scene, src);
            }
        }

        if (src) {
            // Apply color to private settings
            QColor col(tt.color);
            if (col.isValid()) {
                obs_data_t *priv = obs_source_get_private_settings(src);
                if (priv) {
                    obs_data_set_string(priv, "daw_track_color", tt.color.toUtf8().constData());
                    obs_data_release(priv);
                }
            }

            float eff = tmpl.masterMuted ? 0.0f : (tt.volumeMul * tmpl.masterVolume);
            obs_source_set_volume(src, eff);
            obs_source_set_balance_value(src, tt.pan);
            obs_source_set_muted(src, tt.muted);
            obs_source_set_monitoring_type(src, tt.monitoringType);
            obs_source_set_audio_mixers(src, tt.mixers);

            // Apply filters
            for (const auto &fi : tt.filters) {
                obs_source_t *existingFilter = obs_source_get_filter_by_name(src, fi.name.toUtf8().constData());
                if (!existingFilter) {
                    obs_data_t *settings = obs_data_create_from_json(fi.settingsJson.toUtf8().constData());
                    obs_source_t *newFilter = obs_source_create(fi.id.toUtf8().constData(), fi.name.toUtf8().constData(), settings, nullptr);
                    if (newFilter) {
                        obs_source_set_enabled(newFilter, fi.enabled);
                        obs_source_filter_add(src, newFilter);
                        obs_source_release(newFilter);
                    }
                    if (settings) obs_data_release(settings);
                } else {
                    obs_source_set_enabled(existingFilter, fi.enabled);
                    obs_source_release(existingFilter);
                }
            }

            obs_source_release(src);
        }
    }

    if (sceneSrc) {
        obs_source_release(sceneSrc);
    }

    workspace->refreshAudioSources();
    return true;
}

// ----------------------------------------------------------------------------
// DAWAddSourceDialog Implementation
// ----------------------------------------------------------------------------

DAWAddSourceDialog::DAWAddSourceDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("➕ Agregar Nueva Entrada de Audio");
    setMinimumWidth(440);
    setStyleSheet(
        "QDialog { background-color: #121417; color: #E2E8F0; font-family: system-ui, sans-serif; }"
        "QLabel { color: #CBD5E1; font-size: 11px; font-weight: bold; }"
        "QLineEdit, QComboBox { background-color: #1E222A; color: #FFFFFF; border: 1px solid #333946; border-radius: 4px; padding: 6px; font-size: 11px; }"
        "QLineEdit:focus, QComboBox:focus { border: 1px solid #00D4FF; }"
        "QPushButton { border-radius: 4px; padding: 6px 14px; font-size: 11px; font-weight: bold; }"
    );

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(12);
    mainLayout->setContentsMargins(16, 16, 16, 16);

    auto *grid = new QGridLayout();
    grid->setSpacing(10);

    // 1. Type
    auto *lblType = new QLabel("Tipo de Entrada:", this);
    m_typeCombo = new QComboBox(this);
    grid->addWidget(lblType, 0, 0);
    grid->addWidget(m_typeCombo, 0, 1);

    // 2. Name
    auto *lblName = new QLabel("Nombre de la Pista:", this);
    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setPlaceholderText("Ej: CH 01 - Micrófono / MIDAS MR18 Ch 1");
    m_nameEdit->setText("Nueva Entrada de Audio");
    grid->addWidget(lblName, 1, 0);
    grid->addWidget(m_nameEdit, 1, 1);

    // 3. Device
    auto *lblDev = new QLabel("Dispositivo Físico:", this);
    m_deviceCombo = new QComboBox(this);
    grid->addWidget(lblDev, 2, 0);
    grid->addWidget(m_deviceCombo, 2, 1);

    mainLayout->addLayout(grid);

    populateTypes();
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &DAWAddSourceDialog::onTypeChanged);
    onTypeChanged(0);

    // Buttons
    auto *btnRow = new QHBoxLayout();
    btnRow->addStretch(1);

    m_btnCancel = new QPushButton("Cancelar", this);
    m_btnCancel->setCursor(Qt::PointingHandCursor);
    m_btnCancel->setStyleSheet("background-color: #262B34; color: #94A3B8; border: 1px solid #333946;");
    connect(m_btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    btnRow->addWidget(m_btnCancel);

    m_btnOk = new QPushButton("➕ Crear Entrada", this);
    m_btnOk->setCursor(Qt::PointingHandCursor);
    m_btnOk->setStyleSheet("background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #059669, stop:1 #10B981); color: #FFFFFF; border: 1px solid #34D399; font-weight: 800;");
    connect(m_btnOk, &QPushButton::clicked, this, &DAWAddSourceDialog::onAccept);
    btnRow->addWidget(m_btnOk);

    mainLayout->addLayout(btnRow);
}

void DAWAddSourceDialog::populateTypes()
{
    m_typeCombo->clear();
    m_typeCombo->addItem("🎤 Captura de Entrada de Audio (Micrófono / Consola MIDAS / USB)", "wasapi_input_capture");
    m_typeCombo->addItem("🔊 Captura de Salida de Audio (Audio del Escritorio / Auriculares)", "wasapi_output_capture");
    m_typeCombo->addItem("🎮 Captura de Audio de Aplicación / Juego (WASAPI Process)", "wasapi_process_output_capture");

    // Check if ASIO source type is available in OBS
    obs_properties_t *asioProps = obs_get_source_properties("asio_input_capture");
    if (asioProps) {
        m_typeCombo->addItem("🎛️ Dispositivo ASIO (MIDAS MR18 Driver ASIO Multicanal)", "asio_input_capture");
        obs_properties_destroy(asioProps);
    }
}

void DAWAddSourceDialog::populateDevices(const QString &typeId)
{
    m_deviceCombo->clear();
    m_deviceCombo->addItem("Dispositivo Predeterminado del Sistema", "default");

    obs_properties_t *props = obs_get_source_properties(typeId.toUtf8().constData());
    if (props) {
        obs_property_t *prop = obs_properties_get(props, "device_id");
        if (prop) {
            size_t count = obs_property_list_item_count(prop);
            for (size_t i = 0; i < count; ++i) {
                const char *name = obs_property_list_item_name(prop, i);
                const char *val = obs_property_list_item_string(prop, i);
                if (name && val && strcmp(val, "default") != 0) {
                    m_deviceCombo->addItem(QString::fromUtf8(name), QString::fromUtf8(val));
                }
            }
        }
        obs_properties_destroy(props);
    }
}

void DAWAddSourceDialog::onTypeChanged(int index)
{
    QString typeId = m_typeCombo->itemData(index).toString();
    populateDevices(typeId);
}

void DAWAddSourceDialog::onAccept()
{
    if (m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, "Nombre Requerido", "Por favor ingresa un nombre para la entrada de audio.");
        m_nameEdit->setFocus();
        return;
    }
    accept();
}

QString DAWAddSourceDialog::chosenTypeId() const
{
    return m_typeCombo->currentData().toString();
}

QString DAWAddSourceDialog::chosenName() const
{
    return m_nameEdit->text().trimmed();
}

QString DAWAddSourceDialog::chosenDeviceId() const
{
    return m_deviceCombo->currentData().toString();
}

// ----------------------------------------------------------------------------
// DAWTemplateDialog Implementation
// ----------------------------------------------------------------------------

DAWTemplateDialog::DAWTemplateDialog(DAWMainWorkspace *workspace, QWidget *parent)
    : QDialog(parent), m_workspace(workspace)
{
    setWindowTitle("📋 Administrador de Plantillas y Presets para MIDAS MR18");
    resize(740, 480);
    setStyleSheet(
        "QDialog { background-color: #121417; color: #E2E8F0; font-family: system-ui, sans-serif; }"
        "QListWidget { background-color: #16191E; color: #E2E8F0; border: 1px solid #252A32; border-radius: 4px; font-size: 11px; }"
        "QListWidget::item { padding: 6px 10px; border-bottom: 1px solid #1E222A; }"
        "QListWidget::item:selected { background-color: #0284C7; color: #FFFFFF; font-weight: bold; border-radius: 3px; }"
        "QTableWidget { background-color: #16191E; color: #CBD5E1; border: 1px solid #252A32; gridline-color: #232832; font-size: 10px; }"
        "QHeaderView::section { background-color: #1E222A; color: #94A3B8; font-weight: bold; font-size: 10px; padding: 4px; border: 1px solid #252A32; }"
        "QPushButton { border-radius: 4px; padding: 6px 12px; font-size: 11px; font-weight: bold; }"
    );

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(14, 14, 14, 14);
    mainLayout->setSpacing(12);

    auto *contentRow = new QHBoxLayout();
    contentRow->setSpacing(12);

    // Left: Templates list
    auto *leftLayout = new QVBoxLayout();
    leftLayout->setSpacing(6);
    auto *lblListTitle = new QLabel("Plantillas Disponibles:", this);
    lblListTitle->setStyleSheet("font-weight: bold; color: #00D4FF; font-size: 12px;");
    leftLayout->addWidget(lblListTitle);

    m_listWidget = new QListWidget(this);
    m_listWidget->setFixedWidth(260);
    connect(m_listWidget, &QListWidget::currentRowChanged, this, &DAWTemplateDialog::onTemplateSelected);
    leftLayout->addWidget(m_listWidget, 1);

    auto *leftBtnRow = new QHBoxLayout();
    m_btnSaveCurrent = new QPushButton("💾 Guardar Actual", this);
    m_btnSaveCurrent->setStyleSheet("background-color: #1E293B; color: #38BDF8; border: 1px solid #0284C7; font-size: 10px;");
    m_btnSaveCurrent->setCursor(Qt::PointingHandCursor);
    connect(m_btnSaveCurrent, &QPushButton::clicked, this, &DAWTemplateDialog::onSaveCurrentClicked);
    leftBtnRow->addWidget(m_btnSaveCurrent);

    m_btnDelete = new QPushButton("✕ Eliminar", this);
    m_btnDelete->setStyleSheet("background-color: #2D1418; color: #FFA2B0; border: 1px solid #5C1D24; font-size: 10px;");
    m_btnDelete->setCursor(Qt::PointingHandCursor);
    m_btnDelete->setEnabled(false);
    connect(m_btnDelete, &QPushButton::clicked, this, &DAWTemplateDialog::onDeleteClicked);
    leftBtnRow->addWidget(m_btnDelete);

    leftLayout->addLayout(leftBtnRow);

    auto *importExportRow = new QHBoxLayout();
    m_btnImport = new QPushButton("⤒ Importar .json", this);
    m_btnImport->setStyleSheet("background-color: #1E222A; color: #CBD5E1; border: 1px solid #333946; font-size: 10px;");
    m_btnImport->setCursor(Qt::PointingHandCursor);
    connect(m_btnImport, &QPushButton::clicked, this, &DAWTemplateDialog::onImportClicked);
    importExportRow->addWidget(m_btnImport);

    m_btnExport = new QPushButton("⤓ Exportar .json", this);
    m_btnExport->setStyleSheet("background-color: #1E222A; color: #CBD5E1; border: 1px solid #333946; font-size: 10px;");
    m_btnExport->setCursor(Qt::PointingHandCursor);
    connect(m_btnExport, &QPushButton::clicked, this, &DAWTemplateDialog::onExportClicked);
    importExportRow->addWidget(m_btnExport);

    leftLayout->addLayout(importExportRow);
    contentRow->addLayout(leftLayout, 0);

    // Right: Template Details & Preview
    auto *rightLayout = new QVBoxLayout();
    rightLayout->setSpacing(8);

    m_lblTitle = new QLabel("Selecciona una plantilla", this);
    m_lblTitle->setStyleSheet("font-size: 14px; font-weight: 800; color: #FFFFFF;");
    rightLayout->addWidget(m_lblTitle);

    m_lblStats = new QLabel("", this);
    m_lblStats->setStyleSheet("color: #38BDF8; font-size: 10px; font-weight: bold;");
    rightLayout->addWidget(m_lblStats);

    m_lblDesc = new QLabel("", this);
    m_lblDesc->setStyleSheet("color: #94A3B8; font-size: 10px; line-height: 1.4;");
    m_lblDesc->setWordWrap(true);
    rightLayout->addWidget(m_lblDesc);

    m_tracksTable = new QTableWidget(this);
    m_tracksTable->setColumnCount(4);
    m_tracksTable->setHorizontalHeaderLabels(QStringList() << "CH" << "Nombre de Entrada" << "Color" << "Monitoreo");
    m_tracksTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tracksTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tracksTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tracksTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_tracksTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tracksTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    rightLayout->addWidget(m_tracksTable, 1);

    contentRow->addLayout(rightLayout, 1);
    mainLayout->addLayout(contentRow, 1);

    // Bottom action row
    auto *bottomRow = new QHBoxLayout();
    bottomRow->addStretch(1);

    auto *btnClose = new QPushButton("Cerrar", this);
    btnClose->setCursor(Qt::PointingHandCursor);
    btnClose->setStyleSheet("background-color: #262B34; color: #94A3B8; border: 1px solid #333946;");
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);
    bottomRow->addWidget(btnClose);

    m_btnApply = new QPushButton("🎛️ Cargar y Aplicar Plantilla", this);
    m_btnApply->setCursor(Qt::PointingHandCursor);
    m_btnApply->setStyleSheet("background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0284C7, stop:1 #0369A1); color: #FFFFFF; border: 1px solid #38BDF8; font-weight: 800;");
    connect(m_btnApply, &QPushButton::clicked, this, &DAWTemplateDialog::onApplyClicked);
    bottomRow->addWidget(m_btnApply);

    mainLayout->addLayout(bottomRow);

    refreshTemplateList();
}

void DAWTemplateDialog::refreshTemplateList()
{
    m_allTemplates.clear();
    m_listWidget->clear();

    // 1. Factory
    QList<DAWTemplate> factory = DAWTemplateManager::getFactoryTemplates();
    for (const auto &t : factory) {
        m_allTemplates.push_back(t);
        auto *item = new QListWidgetItem("⚡ " + t.name, m_listWidget);
        item->setToolTip(t.description);
    }

    // 2. User
    QList<DAWTemplate> user = DAWTemplateManager::getUserTemplates();
    for (const auto &t : user) {
        m_allTemplates.push_back(t);
        auto *item = new QListWidgetItem("👤 " + t.name, m_listWidget);
        item->setToolTip(t.description);
    }

    if (!m_allTemplates.isEmpty()) {
        m_listWidget->setCurrentRow(0);
    }
}

void DAWTemplateDialog::onTemplateSelected(int row)
{
    m_currentIndex = row;
    if (row < 0 || row >= m_allTemplates.size()) {
        m_btnApply->setEnabled(false);
        m_btnDelete->setEnabled(false);
        return;
    }

    const auto &tmpl = m_allTemplates[row];
    showTemplateDetails(tmpl);
    m_btnApply->setEnabled(true);
    m_btnDelete->setEnabled(!tmpl.isFactory);
}

void DAWTemplateDialog::showTemplateDetails(const DAWTemplate &tmpl)
{
    m_lblTitle->setText(tmpl.name);
    m_lblStats->setText(QString("Canales: %1 | Master Gain: %2 dB | Tipo: %3")
        .arg(tmpl.tracks.size())
        .arg(tmpl.masterVolume >= 0.001f ? QString::number(20.0f * std::log10(tmpl.masterVolume), 'f', 1) : "-inf")
        .arg(tmpl.isFactory ? "Plantilla de Fábrica MIDAS MR18" : "Plantilla de Usuario Personalizada"));
    m_lblDesc->setText(tmpl.description);

    m_tracksTable->setRowCount(static_cast<int>(tmpl.tracks.size()));
    for (int i = 0; i < static_cast<int>(tmpl.tracks.size()); ++i) {
        const auto &tr = tmpl.tracks[i];

        auto *itemCh = new QTableWidgetItem(QString("CH %1").arg(tr.channelIndex, 2, 10, QChar('0')));
        itemCh->setTextAlignment(Qt::AlignCenter);
        m_tracksTable->setItem(i, 0, itemCh);

        auto *itemName = new QTableWidgetItem(tr.name);
        m_tracksTable->setItem(i, 1, itemName);

        auto *itemColor = new QTableWidgetItem(tr.color);
        itemColor->setForeground(QBrush(QColor(tr.color)));
        itemColor->setTextAlignment(Qt::AlignCenter);
        m_tracksTable->setItem(i, 2, itemColor);

        QString monStr = "OFF";
        if (tr.monitoringType == OBS_MONITORING_TYPE_MONITOR_ONLY) monStr = "MON ONLY";
        else if (tr.monitoringType == OBS_MONITORING_TYPE_MONITOR_AND_OUTPUT) monStr = "MON + OUT";
        auto *itemMon = new QTableWidgetItem(monStr);
        itemMon->setTextAlignment(Qt::AlignCenter);
        m_tracksTable->setItem(i, 3, itemMon);
    }
}

void DAWTemplateDialog::onApplyClicked()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_allTemplates.size()) return;
    const auto &tmpl = m_allTemplates[m_currentIndex];

    auto reply = QMessageBox::question(
        this,
        "Cargar Plantilla",
        QString("¿Deseas aplicar la plantilla \"%1\" al mezclador?\n\nSe reemplazarán las entradas de audio actuales del mezclador y se configurarán los canales de la plantilla.").arg(tmpl.name),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes
    );

    if (reply == QMessageBox::Yes) {
        DAWTemplateManager::applyTemplateToWorkspace(m_workspace, tmpl, true, true);
        QMessageBox::information(this, "Plantilla Aplicada", QString("La plantilla \"%1\" ha sido cargada con éxito en el mezclador.").arg(tmpl.name));
        accept();
    }
}

void DAWTemplateDialog::onSaveCurrentClicked()
{
    bool ok = false;
    QString name = QInputDialog::getText(this, "Guardar Plantilla Actual", "Nombre para la nueva plantilla:", QLineEdit::Normal, "Mi Setup MIDAS MR18", &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    QString desc = QInputDialog::getText(this, "Descripción", "Descripción breve de la plantilla (opcional):", QLineEdit::Normal, "Configuración personalizada de canales", &ok);

    DAWTemplate tmpl = DAWTemplateManager::captureCurrentWorkspace(m_workspace, name.trimmed(), desc.trimmed());
    if (DAWTemplateManager::saveUserTemplate(tmpl)) {
        QMessageBox::information(this, "Plantilla Guardada", QString("La plantilla \"%1\" ha sido guardada en la biblioteca.").arg(name));
        refreshTemplateList();
    } else {
        QMessageBox::critical(this, "Error", "No se pudo guardar la plantilla.");
    }
}

void DAWTemplateDialog::onExportClicked()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_allTemplates.size()) return;
    const auto &tmpl = m_allTemplates[m_currentIndex];

    QString defaultName = tmpl.name + ".json";
    QString path = QFileDialog::getSaveFileName(this, "Exportar Plantilla a Archivo JSON", defaultName, "Archivos JSON (*.json)");
    if (path.isEmpty()) return;

    if (DAWTemplateManager::exportTemplateToFile(tmpl, path)) {
        QMessageBox::information(this, "Exportación Exitosa", QString("Plantilla exportada a:\n%1").arg(path));
    } else {
        QMessageBox::critical(this, "Error de Exportación", "No se pudo escribir el archivo.");
    }
}

void DAWTemplateDialog::onImportClicked()
{
    QString path = QFileDialog::getOpenFileName(this, "Importar Plantilla desde Archivo JSON", "", "Archivos JSON (*.json)");
    if (path.isEmpty()) return;

    DAWTemplate tmpl;
    if (DAWTemplateManager::importTemplateFromFile(path, tmpl)) {
        DAWTemplateManager::saveUserTemplate(tmpl);
        refreshTemplateList();

        auto reply = QMessageBox::question(
            this,
            "Plantilla Importada",
            QString("Plantilla \"%1\" importada correctamente.\n¿Deseas aplicarla ahora mismo en el mezclador? (Se reemplazarán las entradas de audio actuales)").arg(tmpl.name),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::Yes
        );
        if (reply == QMessageBox::Yes) {
            DAWTemplateManager::applyTemplateToWorkspace(m_workspace, tmpl, true, true);
            accept();
        }
    } else {
        QMessageBox::critical(this, "Error", "El archivo seleccionado no contiene una plantilla válida.");
    }
}

void DAWTemplateDialog::onDeleteClicked()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_allTemplates.size()) return;
    const auto &tmpl = m_allTemplates[m_currentIndex];
    if (tmpl.isFactory) return;

    auto reply = QMessageBox::question(
        this,
        "Eliminar Plantilla",
        QString("¿Estás seguro de que deseas eliminar la plantilla \"%1\"?").arg(tmpl.name),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );

    if (reply == QMessageBox::Yes) {
        DAWTemplateManager::deleteUserTemplate(tmpl.name);
        refreshTemplateList();
    }
}
