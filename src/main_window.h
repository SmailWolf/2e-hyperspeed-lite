#pragma once

#include "mouse_widget.h"
#include "protocol.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <QSocketNotifier>
#include <QSpinBox>
#include <QSystemTrayIcon>
#include <QTimer>

namespace TwoE {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void buildUi();
    void setupTrayIcon();
    void loadLocalState();
    void saveLocalState() const;
    QString stateFilePath() const;

    void connectAndReadMouse(bool showSuccessToast = false);
    void syncUiFromCurrentProfile();
    void updateStatusBanner();
    void updateMouseVisualPreview();
    void updateLedControlsVisibility();
    void markUnappliedChanges();

    void onButtonSlotClicked(int btnIndex);
    void onApplyToMouse();
    void onFactoryReset();
    void onExportProfile();
    void onImportProfile();
    void onOpenMacroEditor();

    QColor pickColor(const QColor& initial, const QString& title);
    static void styleColorButton(QPushButton* btn, const QColor& c);

    HidDeviceBackend m_backend;
    DeviceInfo m_devInfo;
    std::vector<ProfileConfig> m_profiles;
    QList<MacroDefinition> m_macros;
    int m_currentProfileIdx = 0;
    bool m_syncingUi = false;
    bool m_dirty = false;

    // Верхня панель статусу та профілів
    QLabel* m_statusBadge = nullptr;
    QLabel* m_deviceDetailsLbl = nullptr;
    QComboBox* m_profileCombo = nullptr;
    MouseWidget* m_mouseWidget = nullptr;

    // Кнопки миші 1..7
    std::array<QPushButton*, PHYSICAL_BUTTONS> m_btnAssignButtons{};

    // Секція DPI
    QCheckBox* m_xyIndepCheck = nullptr;
    struct DpiRowWidgets {
        QRadioButton* activeRadio = nullptr;
        QCheckBox* enableCheck = nullptr;
        QSlider* sliderX = nullptr;
        QSpinBox* spinX = nullptr;
        QLabel* lblY = nullptr;
        QSpinBox* spinY = nullptr;
        QPushButton* colorBtn = nullptr;
    };
    std::array<DpiRowWidgets, MAX_DPI_STAGES> m_dpiRows{};

    // Частота опитування та висота відриву (LOD)
    QButtonGroup* m_rateGroup = nullptr;
    std::array<QPushButton*, 4> m_rateButtons{};
    QComboBox* m_lodCombo = nullptr;

    // Підсвічування RGB
    QComboBox* m_ledEffectCombo = nullptr;
    QWidget* m_ledBrightnessRow = nullptr;
    QSlider* m_ledBrightnessSlider = nullptr;
    QLabel* m_ledBrightnessValLbl = nullptr;
    QWidget* m_ledSpeedRow = nullptr;
    QSlider* m_ledSpeedSlider = nullptr;
    QLabel* m_ledSpeedValLbl = nullptr;
    QWidget* m_ledDirectionRow = nullptr;
    QComboBox* m_ledDirectionCombo = nullptr;
    QWidget* m_ledColorsBox = nullptr;
    QLabel* m_ledColorsLabel = nullptr;
    QSpinBox* m_breathingCountSpin = nullptr;
    std::array<QPushButton*, 7> m_ledColorBtns{};

    // Нижня панель дій
    QLabel* m_footerHintLbl = nullptr;
    QPushButton* m_applyBtn = nullptr;

    // Системний трей та моніторинг подій миші
    QSystemTrayIcon* m_trayIcon = nullptr;
    QSocketNotifier* m_hidNotifier = nullptr;
    QTimer m_hotplugTimer;
};

} // namespace TwoE
