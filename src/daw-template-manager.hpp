#pragma once

#include <QString>
#include <QColor>
#include <QList>
#include <QDialog>
#include <vector>
#include <obs.h>
#include <obs-frontend-api.h>

class QComboBox;
class QLineEdit;
class QListWidget;
class QLabel;
class QPushButton;
class QTableWidget;
class DAWMainWorkspace;

struct DAWFilterTemplate {
    QString name;
    QString id;
    bool enabled = true;
    QString settingsJson;
};

struct DAWTrackTemplate {
    int channelIndex = 1;
    QString name;
    QString color = "#3B82F6";
    float volumeMul = 1.0f;
    float pan = 0.5f;
    bool muted = false;
    obs_monitoring_type monitoringType = OBS_MONITORING_TYPE_NONE;
    uint32_t mixers = 0x3F;
    QString sourceTypeId = "wasapi_input_capture";
    std::vector<DAWFilterTemplate> filters;
};

struct DAWTemplate {
    QString name;
    QString description;
    float masterVolume = 1.0f;
    bool masterMuted = false;
    bool isFactory = false;
    std::vector<DAWTrackTemplate> tracks;
};

class DAWTemplateManager {
public:
    static QString getTemplatesDir();
    static QList<DAWTemplate> getFactoryTemplates();
    static QList<DAWTemplate> getUserTemplates();
    static bool saveUserTemplate(const DAWTemplate &tmpl);
    static bool deleteUserTemplate(const QString &templateName);

    static bool exportTemplateToFile(const DAWTemplate &tmpl, const QString &filePath);
    static bool importTemplateFromFile(const QString &filePath, DAWTemplate &outTmpl);

    static DAWTemplate captureCurrentWorkspace(DAWMainWorkspace *workspace, const QString &name, const QString &description);
    static bool applyTemplateToWorkspace(DAWMainWorkspace *workspace, const DAWTemplate &tmpl, bool createMissingSources = true, bool replaceExistingSources = true);
    static void cleanupLegacyTemplateScenes();
};

// ----------------------------------------------------------------------------
// Dialog: Add Audio Source Dialog
// ----------------------------------------------------------------------------
class DAWAddSourceDialog : public QDialog {
    Q_OBJECT

public:
    explicit DAWAddSourceDialog(QWidget *parent = nullptr);
    ~DAWAddSourceDialog() override = default;

    QString chosenTypeId() const;
    QString chosenName() const;
    QString chosenDeviceId() const;

private slots:
    void onTypeChanged(int index);
    void onAccept();

private:
    void populateTypes();
    void populateDevices(const QString &typeId);

    QComboBox *m_typeCombo = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    QComboBox *m_deviceCombo = nullptr;
    QPushButton *m_btnOk = nullptr;
    QPushButton *m_btnCancel = nullptr;
};

// ----------------------------------------------------------------------------
// Dialog: Template Manager & Presets Dialog
// ----------------------------------------------------------------------------
class DAWTemplateDialog : public QDialog {
    Q_OBJECT

public:
    explicit DAWTemplateDialog(DAWMainWorkspace *workspace, QWidget *parent = nullptr);
    ~DAWTemplateDialog() override = default;

private slots:
    void onTemplateSelected(int row);
    void onApplyClicked();
    void onSaveCurrentClicked();
    void onExportClicked();
    void onImportClicked();
    void onDeleteClicked();

private:
    void refreshTemplateList();
    void showTemplateDetails(const DAWTemplate &tmpl);

    DAWMainWorkspace *m_workspace = nullptr;
    QList<DAWTemplate> m_allTemplates;
    int m_currentIndex = -1;

    QListWidget *m_listWidget = nullptr;
    QLabel *m_lblTitle = nullptr;
    QLabel *m_lblDesc = nullptr;
    QLabel *m_lblStats = nullptr;
    QTableWidget *m_tracksTable = nullptr;

    QPushButton *m_btnApply = nullptr;
    QPushButton *m_btnSaveCurrent = nullptr;
    QPushButton *m_btnExport = nullptr;
    QPushButton *m_btnImport = nullptr;
    QPushButton *m_btnDelete = nullptr;
};
