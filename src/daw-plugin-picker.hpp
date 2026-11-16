#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QTreeWidget>
#include <QTabWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QThread>
#include <QMutex>
#include <QStringList>
#include <vector>
#include <memory>

#include <obs.h>
#include <obs-frontend-api.h>

struct VSTPluginEntry {
    QString name;
    QString path;
    bool isVst3 = false;
    QString vendor;
};

class VSTScannerWorker : public QObject {
    Q_OBJECT
public:
    explicit VSTScannerWorker(QObject *parent = nullptr) : QObject(parent) {}

public slots:
    void doScan();

signals:
    void scanFinished(const std::vector<VSTPluginEntry> &plugins);
};

class VSTScannerCache : public QObject {
    Q_OBJECT
public:
    static VSTScannerCache &instance();

    void startScan();
    bool isReady() const { return m_ready; }
    std::vector<VSTPluginEntry> getPlugins() const;

signals:
    void pluginsUpdated();

private:
    explicit VSTScannerCache(QObject *parent = nullptr);
    ~VSTScannerCache() override;

    mutable QMutex m_mutex;
    std::vector<VSTPluginEntry> m_cachedPlugins;
    bool m_ready = false;
    QThread *m_workerThread = nullptr;
};

class DAWPluginPickerPopup : public QDialog {
    Q_OBJECT

public:
    explicit DAWPluginPickerPopup(QWidget *parent = nullptr);
    ~DAWPluginPickerPopup() override = default;

    void openForSource(obs_source_t *channelSource, int targetSlotIndex, const QPoint &globalPos);

signals:
    void filterInserted(obs_source_t *channelSource, int slotIndex);

protected:
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void onSearchTextChanged(const QString &text);
    void onItemActivated(QTreeWidgetItem *item, int column);
    void onSavePresetClicked();
    void onLoadPresetClicked();

private:
    void populateCategories(const QString &searchFilter = QString());
    void insertSelectedFilter(const QString &filterId, const QString &displayName, const QString &vstPath);
    void applyPreset(const QString &presetFilePath);
    QString getPresetsDirectory() const;

    obs_source_t *m_channelSource = nullptr;
    int m_targetSlotIndex = 0;

    QLineEdit *m_searchEdit = nullptr;
    QTreeWidget *m_pluginTree = nullptr;
    QPushButton *m_btnSavePreset = nullptr;
    QPushButton *m_btnLoadPreset = nullptr;

    QTreeWidgetItem *m_vst3Group = nullptr;
    QTreeWidgetItem *m_vst2Group = nullptr;
    QTreeWidgetItem *m_nativeGroup = nullptr;
    QTreeWidgetItem *m_presetGroup = nullptr;
};
