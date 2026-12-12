#include "main_window.h"
#include "key_dialog.h"
#include "macro_dialog.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QColorDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMenu>
#include <QMessageBox>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace TwoE {

static const std::array<const char*, PHYSICAL_BUTTONS> BUTTON_TITLES = {
    "① Ліва кнопка",
    "② Права кнопка",
    "③ Коліщатко (СКМ)",
    "④ Кнопка DPI",
    "⑤ Бокова Вперед",
    "⑥ Бокова Назад",
    "⑦ Нижня кнопка LED"
};

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("2E GAMING HYPER SPEED MOUSE LITE — Конфігуратор (Linux)"));
    setWindowIcon(QIcon(QStringLiteral(":/assets/app_icon.png")));
    resize(1220, 760);
    setMinimumSize(1100, 690);

    m_profiles.push_back(ProfileConfig::factoryDefault(0));
    m_profiles.push_back(ProfileConfig::factoryDefault(1));

    loadLocalState();
    buildUi();
    setupTrayIcon();
    connectAndReadMouse(false);

    connect(&m_hotplugTimer, &QTimer::timeout, this, [this]() {
        DeviceInfo now = m_backend.probeDevice();
        if (now.connected != m_devInfo.connected || now.hidrawPath != m_devInfo.hidrawPath ||
            now.permissionDenied != m_devInfo.permissionDenied) {
            if (now.connected) {
                connectAndReadMouse(false);
            } else {
                m_backend.closeNotificationMonitor();
                if (m_hidNotifier) {
                    m_hidNotifier->deleteLater();
                    m_hidNotifier = nullptr;
                }
                m_devInfo = now;
                updateStatusBanner();
            }
        }
    });
    m_hotplugTimer.start(2500);
}

QString MainWindow::stateFilePath() const {
    QString cfgDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (cfgDir.isEmpty()) {
        cfgDir = QDir::homePath() + QStringLiteral("/.config/2e-hyperspeed-lite");
    }
    QDir().mkpath(cfgDir);
    return cfgDir + QStringLiteral("/state.json");
}

void MainWindow::loadLocalState() {
    QFile f(stateFilePath());
    if (!f.open(QIODevice::ReadOnly)) return;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;

    QJsonObject root = doc.object();
    const QJsonArray macArr = root[QStringLiteral("macros")].toArray();
    m_macros.clear();
    for (const auto& v : macArr) {
        if (m_macros.size() >= MAX_MACROS) break;
        m_macros.append(MacroDefinition::fromJson(v.toObject()));
    }

    const QJsonArray profArr = root[QStringLiteral("profiles")].toArray();
    if (!profArr.isEmpty()) {
        m_profiles.clear();
        for (const auto& v : profArr) {
            m_profiles.push_back(ProfileConfig::fromJson(v.toObject()));
        }
    }
}

void MainWindow::saveLocalState() const {
    QJsonObject root;
    QJsonArray macArr;
    for (const auto& m : m_macros) {
        macArr.append(m.toJson());
    }
    root[QStringLiteral("macros")] = macArr;

    QJsonArray profArr;
    for (const auto& p : m_profiles) {
        profArr.append(p.toJson());
    }
    root[QStringLiteral("profiles")] = profArr;

    QFile f(stateFilePath());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    }
}

void MainWindow::buildUi() {
    auto* central = new QWidget(this);
    setCentralWidget(central);

    auto* rootVBox = new QVBoxLayout(central);
    rootVBox->setContentsMargins(16, 14, 16, 14);
    rootVBox->setSpacing(12);

    // === 1. Верхня шапка (Header) ===
    auto* headerFrame = new QFrame();
    headerFrame->setObjectName(QStringLiteral("headerCard"));
    auto* headerLayout = new QHBoxLayout(headerFrame);
    headerLayout->setContentsMargins(16, 10, 16, 10);
    headerLayout->setSpacing(14);

    auto* logoLbl = new QLabel();
    QPixmap logoPx(QStringLiteral(":/assets/logo_2e.png"));
    logoLbl->setPixmap(logoPx.scaledToHeight(42, Qt::SmoothTransformation));
    headerLayout->addWidget(logoLbl);

    auto* titleCol = new QVBoxLayout();
    titleCol->setSpacing(2);
    auto* mainTitle = new QLabel(QStringLiteral("HYPER SPEED MOUSE LITE"));
    mainTitle->setStyleSheet(QStringLiteral("font-size: 17px; font-weight: 800; letter-spacing: 1px; color: #ffffff;"));
    m_deviceDetailsLbl = new QLabel(QStringLiteral("Пошук пристрою USB HID..."));
    m_deviceDetailsLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #9aa2b2;"));
    titleCol->addWidget(mainTitle);
    titleCol->addWidget(m_deviceDetailsLbl);
    headerLayout->addLayout(titleCol);

    headerLayout->addStretch(1);

    auto* profLbl = new QLabel(QStringLiteral("Профіль:"));
    profLbl->setStyleSheet(QStringLiteral("font-weight: 600; color: #d5dae4;"));
    headerLayout->addWidget(profLbl);

    m_profileCombo = new QComboBox();
    m_profileCombo->setMinimumWidth(175);
    headerLayout->addWidget(m_profileCombo);

    auto* readFromMouseBtn = new QPushButton(QStringLiteral("↻ Зчитати з миші"));
    readFromMouseBtn->setToolTip(QStringLiteral("Зчитати поточні налаштування безпосередньо з пам'яті миші"));
    headerLayout->addWidget(readFromMouseBtn);

    m_statusBadge = new QLabel(QStringLiteral("● Перевірка"));
    m_statusBadge->setStyleSheet(QStringLiteral(
        "padding: 5px 12px; border-radius: 12px; font-weight: 700; font-size: 12px; "
        "background-color: #252a36; color: #d0d5e0;"));
    headerLayout->addWidget(m_statusBadge);

    rootVBox->addWidget(headerFrame);

    // === 2. Основна робоча область (3 колонки, все перед очима) ===
    auto* columns = new QHBoxLayout();
    columns->setSpacing(14);

    // --- Ліва колонка: інтерактивна схема миші + імпорт/експорт ---
    auto* leftCard = new QGroupBox(QStringLiteral("Огляд миші (інтерактивно)"));
    auto* leftVBox = new QVBoxLayout(leftCard);
    leftVBox->setSpacing(8);

    m_mouseWidget = new MouseWidget();
    leftVBox->addWidget(m_mouseWidget, 1);

    auto* hintMouse = new QLabel(QStringLiteral("Натисніть на номер кнопки на схемі або у списку для швидкої зміни її функції."));
    hintMouse->setWordWrap(true);
    hintMouse->setAlignment(Qt::AlignCenter);
    hintMouse->setStyleSheet(QStringLiteral("color: #8c94a6; font-size: 11px;"));
    leftVBox->addWidget(hintMouse);

    auto* ioRow = new QHBoxLayout();
    auto* importBtn = new QPushButton(QStringLiteral("Імпорт профілю"));
    auto* exportBtn = new QPushButton(QStringLiteral("Експорт профілю"));
    ioRow->addWidget(importBtn);
    ioRow->addWidget(exportBtn);
    leftVBox->addLayout(ioRow);

    columns->addWidget(leftCard, 28);

    // --- Середня колонка: Призначення клавіш + Макроси + Частота опитування ---
    auto* midCol = new QVBoxLayout();
    midCol->setSpacing(12);

    auto* keysGroup = new QGroupBox(QStringLiteral("Призначення клавіш"));
    auto* keysVBox = new QVBoxLayout(keysGroup);
    keysVBox->setSpacing(7);

    for (int i = 0; i < PHYSICAL_BUTTONS; ++i) {
        auto* row = new QHBoxLayout();
        row->setSpacing(8);
        auto* lbl = new QLabel(QString::fromUtf8(BUTTON_TITLES[i]));
        lbl->setMinimumWidth(138);
        lbl->setStyleSheet(QStringLiteral("color: #cfd5e2; font-weight: 600; font-size: 12px;"));

        auto* btn = new QPushButton();
        btn->setMinimumHeight(32);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(QStringLiteral("text-align: left; padding-left: 10px;"));
        m_btnAssignButtons[i] = btn;

        connect(btn, &QPushButton::clicked, this, [this, i]() {
            onButtonSlotClicked(i);
        });

        row->addWidget(lbl);
        row->addWidget(btn, 1);
        keysVBox->addLayout(row);
    }

    auto* macroBtn = new QPushButton(QStringLiteral("⚙ Відкрити редактор макросів"));
    macroBtn->setMinimumHeight(34);
    macroBtn->setObjectName(QStringLiteral("secondaryAccentBtn"));
    keysVBox->addSpacing(4);
    keysVBox->addWidget(macroBtn);
    midCol->addWidget(keysGroup, 1);

    // Параметри сенсора та частоти опитування USB
    auto* usbGroup = new QGroupBox(QStringLiteral("Частота опитування USB та Сенсор"));
    auto* usbVBox = new QVBoxLayout(usbGroup);
    usbVBox->setSpacing(10);

    auto* rateLbl = new QLabel(QStringLiteral("Частота опитування USB (Гц):"));
    rateLbl->setStyleSheet(QStringLiteral("color: #b8c0d0; font-size: 12px;"));
    usbVBox->addWidget(rateLbl);

    auto* rateRow = new QHBoxLayout();
    rateRow->setSpacing(6);
    m_rateGroup = new QButtonGroup(this);
    m_rateGroup->setExclusive(true);
    const std::array<int, 4> rates = {125, 250, 500, 1000};
    for (int i = 0; i < 4; ++i) {
        auto* rb = new QPushButton(QStringLiteral("%1 Гц").arg(rates[i]));
        rb->setCheckable(true);
        rb->setMinimumHeight(32);
        rb->setObjectName(QStringLiteral("ratePill"));
        m_rateButtons[i] = rb;
        m_rateGroup->addButton(rb, rates[i]);
        rateRow->addWidget(rb);
    }
    usbVBox->addLayout(rateRow);

    auto* lodRow = new QHBoxLayout();
    auto* lodLbl = new QLabel(QStringLiteral("Висота відриву сенсора (LOD):"));
    lodLbl->setStyleSheet(QStringLiteral("color: #b8c0d0; font-size: 12px;"));
    m_lodCombo = new QComboBox();
    m_lodCombo->addItem(QStringLiteral("Низька"), 0);
    m_lodCombo->addItem(QStringLiteral("Стандартна"), 1);
    m_lodCombo->addItem(QStringLiteral("Висока"), 2);
    lodRow->addWidget(lodLbl);
    lodRow->addWidget(m_lodCombo, 1);
    usbVBox->addLayout(lodRow);

    midCol->addWidget(usbGroup);
    columns->addLayout(midCol, 34);

    // --- Права колонка: 6 рівнів DPI + Підсвічування RGB ---
    auto* rightCol = new QVBoxLayout();
    rightCol->setSpacing(12);

    // DPI Group
    auto* dpiGroup = new QGroupBox(QStringLiteral("Налаштування DPI (PixArt PMW3325: 200 – 10 000 DPI)"));
    auto* dpiVBox = new QVBoxLayout(dpiGroup);
    dpiVBox->setSpacing(7);

    auto* dpiTopRow = new QHBoxLayout();
    auto* dpiHint = new QLabel(QStringLiteral("● Поточний рівень   ▪   ☑ Увімкнено у циклі DPI"));
    dpiHint->setStyleSheet(QStringLiteral("color: #9aa2b2; font-size: 11px;"));
    m_xyIndepCheck = new QCheckBox(QStringLiteral("Незалежні X / Y"));
    dpiTopRow->addWidget(dpiHint, 1);
    dpiTopRow->addWidget(m_xyIndepCheck);
    dpiVBox->addLayout(dpiTopRow);

    auto* activeDpiRadioGroup = new QButtonGroup(this);
    activeDpiRadioGroup->setExclusive(true);

    const auto& dpiSteps = pmw3325DpiSteps();
    int maxStepIdx = static_cast<int>(dpiSteps.size()) - 1;

    for (int i = 0; i < MAX_DPI_STAGES; ++i) {
        auto* row = new QHBoxLayout();
        row->setSpacing(6);

        auto* actRadio = new QRadioButton();
        actRadio->setToolTip(QStringLiteral("Зробити рівень #%1 поточним активним DPI").arg(i + 1));
        activeDpiRadioGroup->addButton(actRadio, i);

        auto* enCheck = new QCheckBox(QStringLiteral("#%1").arg(i + 1));
        enCheck->setToolTip(QStringLiteral("Увімкнути або вимкнути рівень #%1 у перемиканні кнопкою DPI").arg(i + 1));
        enCheck->setMinimumWidth(44);

        auto* colBtn = new QPushButton();
        colBtn->setFixedSize(26, 26);
        colBtn->setCursor(Qt::PointingHandCursor);
        colBtn->setToolTip(QStringLiteral("Колір індикатора рівня #%1").arg(i + 1));

        auto* slider = new QSlider(Qt::Horizontal);
        slider->setRange(0, maxStepIdx);

        auto* spinX = new QSpinBox();
        spinX->setRange(200, 10000);
        spinX->setSingleStep(100);
        spinX->setMinimumWidth(78);

        auto* lblY = new QLabel(QStringLiteral("Y:"));
        auto* spinY = new QSpinBox();
        spinY->setRange(200, 10000);
        spinY->setSingleStep(100);
        spinY->setMinimumWidth(74);

        m_dpiRows[i] = {actRadio, enCheck, slider, spinX, lblY, spinY, colBtn};

        row->addWidget(actRadio);
        row->addWidget(enCheck);
        row->addWidget(colBtn);
        row->addWidget(slider, 1);
        row->addWidget(spinX);
        row->addWidget(lblY);
        row->addWidget(spinY);
        dpiVBox->addLayout(row);

        connect(actRadio, &QRadioButton::toggled, this, [this, i](bool checked) {
            if (m_syncingUi || !checked) return;
            auto& prof = m_profiles[m_currentProfileIdx];
            if (!prof.dpiStages[i].enabled) {
                prof.dpiStages[i].enabled = true;
                m_syncingUi = true;
                m_dpiRows[i].enableCheck->setChecked(true);
                m_syncingUi = false;
            }
            prof.activeDpiStage = i;
            updateMouseVisualPreview();
            markUnappliedChanges();
        });

        connect(enCheck, &QCheckBox::toggled, this, [this, i](bool checked) {
            if (m_syncingUi) return;
            auto& prof = m_profiles[m_currentProfileIdx];
            if (!checked) {
                int enabledCount = 0;
                for (int k = 0; k < MAX_DPI_STAGES; ++k) {
                    if (k != i && prof.dpiStages[k].enabled) ++enabledCount;
                }
                if (enabledCount == 0) {
                    QMessageBox::warning(this, QStringLiteral("Налаштування DPI"),
                                         QStringLiteral("Ви не можете вимкнути всі рівні DPI."));
                    m_syncingUi = true;
                    m_dpiRows[i].enableCheck->setChecked(true);
                    m_syncingUi = false;
                    return;
                }
            }
            prof.dpiStages[i].enabled = checked;
            m_dpiRows[i].sliderX->setEnabled(checked);
            m_dpiRows[i].spinX->setEnabled(checked);
            m_dpiRows[i].spinY->setEnabled(checked);
            if (!checked && prof.activeDpiStage == i) {
                for (int k = 0; k < MAX_DPI_STAGES; ++k) {
                    if (prof.dpiStages[k].enabled) {
                        prof.activeDpiStage = k;
                        m_syncingUi = true;
                        m_dpiRows[k].activeRadio->setChecked(true);
                        m_syncingUi = false;
                        break;
                    }
                }
            }
            updateMouseVisualPreview();
            markUnappliedChanges();
        });

        connect(slider, &QSlider::valueChanged, this, [this, i](int stepIdx) {
            if (m_syncingUi) return;
            const auto& steps = pmw3325DpiSteps();
            if (stepIdx < 0 || stepIdx >= static_cast<int>(steps.size())) return;
            int dpi = steps[stepIdx];
            auto& stage = m_profiles[m_currentProfileIdx].dpiStages[i];
            stage.dpiX = dpi;
            if (!m_profiles[m_currentProfileIdx].xyIndependent) {
                stage.dpiY = dpi;
            }
            m_syncingUi = true;
            m_dpiRows[i].spinX->setValue(dpi);
            if (!m_profiles[m_currentProfileIdx].xyIndependent) {
                m_dpiRows[i].spinY->setValue(dpi);
            }
            m_syncingUi = false;
            markUnappliedChanges();
        });

        connect(spinX, &QSpinBox::editingFinished, this, [this, i]() {
            if (m_syncingUi) return;
            int snapped = snapToPmw3325Dpi(m_dpiRows[i].spinX->value());
            auto& prof = m_profiles[m_currentProfileIdx];
            prof.dpiStages[i].dpiX = snapped;
            if (!prof.xyIndependent) {
                prof.dpiStages[i].dpiY = snapped;
            }
            m_syncingUi = true;
            m_dpiRows[i].spinX->setValue(snapped);
            m_dpiRows[i].sliderX->setValue(dpiToPmw3325Reg(snapped) - 1);
            if (!prof.xyIndependent) {
                m_dpiRows[i].spinY->setValue(snapped);
            }
            m_syncingUi = false;
            markUnappliedChanges();
        });

        connect(spinY, &QSpinBox::editingFinished, this, [this, i]() {
            if (m_syncingUi) return;
            int snapped = snapToPmw3325Dpi(m_dpiRows[i].spinY->value());
            m_profiles[m_currentProfileIdx].dpiStages[i].dpiY = snapped;
            m_syncingUi = true;
            m_dpiRows[i].spinY->setValue(snapped);
            m_syncingUi = false;
            markUnappliedChanges();
        });

        connect(colBtn, &QPushButton::clicked, this, [this, i]() {
            auto& stage = m_profiles[m_currentProfileIdx].dpiStages[i];
            QColor c = pickColor(stage.color, QStringLiteral("Колір індикатора DPI #%1").arg(i + 1));
            if (c.isValid()) {
                stage.color = c;
                styleColorButton(m_dpiRows[i].colorBtn, c);
                updateMouseVisualPreview();
                markUnappliedChanges();
            }
        });
    }

    rightCol->addWidget(dpiGroup);

    // Підсвічування RGB Group
    auto* ledGroup = new QGroupBox(QStringLiteral("Підсвічування миші (RGB)"));
    auto* ledVBox = new QVBoxLayout(ledGroup);
    ledVBox->setSpacing(9);

    auto* effRow = new QHBoxLayout();
    auto* effLbl = new QLabel(QStringLiteral("Ефект:"));
    effLbl->setMinimumWidth(85);
    m_ledEffectCombo = new QComboBox();
    m_ledEffectCombo->addItem(QStringLiteral("Кольоровий потік"), static_cast<int>(LedEffect::ColorStream));
    m_ledEffectCombo->addItem(QStringLiteral("Постійний колір"), static_cast<int>(LedEffect::Steady));
    m_ledEffectCombo->addItem(QStringLiteral("Дихання / Пульсація"), static_cast<int>(LedEffect::Breathing));
    m_ledEffectCombo->addItem(QStringLiteral("Хвіст"), static_cast<int>(LedEffect::Tail));
    m_ledEffectCombo->addItem(QStringLiteral("Неон"), static_cast<int>(LedEffect::Neon));
    m_ledEffectCombo->addItem(QStringLiteral("Яскравий постійний (багатозонний)"), static_cast<int>(LedEffect::ColorfulSteady));
    m_ledEffectCombo->addItem(QStringLiteral("Мерехтіння"), static_cast<int>(LedEffect::Flicker));
    m_ledEffectCombo->addItem(QStringLiteral("Зоряне мерехтіння"), static_cast<int>(LedEffect::StarsTwinkle));
    m_ledEffectCombo->addItem(QStringLiteral("Хвиля"), static_cast<int>(LedEffect::Wave));
    m_ledEffectCombo->addItem(QStringLiteral("Вимкнено (Немає)"), static_cast<int>(LedEffect::Off));
    effRow->addWidget(effLbl);
    effRow->addWidget(m_ledEffectCombo, 1);
    ledVBox->addLayout(effRow);

    // Яскравість
    m_ledBrightnessRow = new QWidget();
    auto* briLayout = new QHBoxLayout(m_ledBrightnessRow);
    briLayout->setContentsMargins(0, 0, 0, 0);
    auto* briLbl = new QLabel(QStringLiteral("Яскравість:"));
    briLbl->setMinimumWidth(85);
    m_ledBrightnessSlider = new QSlider(Qt::Horizontal);
    m_ledBrightnessSlider->setRange(0, 4);
    m_ledBrightnessValLbl = new QLabel(QStringLiteral("100%"));
    m_ledBrightnessValLbl->setMinimumWidth(42);
    briLayout->addWidget(briLbl);
    briLayout->addWidget(m_ledBrightnessSlider, 1);
    briLayout->addWidget(m_ledBrightnessValLbl);
    ledVBox->addWidget(m_ledBrightnessRow);

    // Швидкість
    m_ledSpeedRow = new QWidget();
    auto* spdLayout = new QHBoxLayout(m_ledSpeedRow);
    spdLayout->setContentsMargins(0, 0, 0, 0);
    auto* spdLbl = new QLabel(QStringLiteral("Швидкість:"));
    spdLbl->setMinimumWidth(85);
    m_ledSpeedSlider = new QSlider(Qt::Horizontal);
    m_ledSpeedSlider->setRange(0, 3);
    m_ledSpeedValLbl = new QLabel(QStringLiteral("3 / 4"));
    m_ledSpeedValLbl->setMinimumWidth(42);
    spdLayout->addWidget(spdLbl);
    spdLayout->addWidget(m_ledSpeedSlider, 1);
    spdLayout->addWidget(m_ledSpeedValLbl);
    ledVBox->addWidget(m_ledSpeedRow);

    // Напрямок
    m_ledDirectionRow = new QWidget();
    auto* dirLayout = new QHBoxLayout(m_ledDirectionRow);
    dirLayout->setContentsMargins(0, 0, 0, 0);
    auto* dirLbl = new QLabel(QStringLiteral("Напрямок:"));
    dirLbl->setMinimumWidth(85);
    m_ledDirectionCombo = new QComboBox();
    m_ledDirectionCombo->addItem(QStringLiteral("Вперед"), 0);
    m_ledDirectionCombo->addItem(QStringLiteral("Назад"), 1);
    dirLayout->addWidget(dirLbl);
    dirLayout->addWidget(m_ledDirectionCombo, 1);
    ledVBox->addWidget(m_ledDirectionRow);

    // Палітра кольорів для режимів Steady / Breathing / ColorfulSteady / Flicker
    m_ledColorsBox = new QWidget();
    auto* colBoxLayout = new QHBoxLayout(m_ledColorsBox);
    colBoxLayout->setContentsMargins(0, 0, 0, 0);
    colBoxLayout->setSpacing(6);
    m_ledColorsLabel = new QLabel(QStringLiteral("Кольори:"));
    m_ledColorsLabel->setMinimumWidth(85);
    colBoxLayout->addWidget(m_ledColorsLabel);

    m_breathingCountSpin = new QSpinBox();
    m_breathingCountSpin->setRange(1, 7);
    m_breathingCountSpin->setPrefix(QStringLiteral("К-сть: "));
    colBoxLayout->addWidget(m_breathingCountSpin);

    for (int i = 0; i < 7; ++i) {
        auto* cb = new QPushButton();
        cb->setFixedSize(28, 28);
        cb->setCursor(Qt::PointingHandCursor);
        m_ledColorBtns[i] = cb;
        colBoxLayout->addWidget(cb);

        connect(cb, &QPushButton::clicked, this, [this, i]() {
            auto& led = m_profiles[m_currentProfileIdx].led;
            QColor cur = Qt::red;
            if (led.effect == LedEffect::Steady) cur = led.steadyColor;
            else if (led.effect == LedEffect::Breathing) cur = led.breathingColors[i];
            else if (led.effect == LedEffect::ColorfulSteady && i < 5) cur = led.zoneColors[i];
            else if (led.effect == LedEffect::Flicker && i < 2) cur = led.flickerColors[i];

            QColor picked = pickColor(cur, QStringLiteral("Вибір кольору підсвічування"));
            if (!picked.isValid()) return;

            if (led.effect == LedEffect::Steady) led.steadyColor = picked;
            else if (led.effect == LedEffect::Breathing) led.breathingColors[i] = picked;
            else if (led.effect == LedEffect::ColorfulSteady && i < 5) led.zoneColors[i] = picked;
            else if (led.effect == LedEffect::Flicker && i < 2) led.flickerColors[i] = picked;

            updateLedControlsVisibility();
            updateMouseVisualPreview();
            markUnappliedChanges();
        });
    }
    colBoxLayout->addStretch(1);
    ledVBox->addWidget(m_ledColorsBox);
    ledVBox->addStretch(1);

    rightCol->addWidget(ledGroup, 1);
    columns->addLayout(rightCol, 38);

    rootVBox->addLayout(columns, 1);

    // === 3. Нижня панель керування (Footer) ===
    auto* footerFrame = new QFrame();
    footerFrame->setObjectName(QStringLiteral("footerCard"));
    auto* footerLayout = new QHBoxLayout(footerFrame);
    footerLayout->setContentsMargins(16, 10, 16, 10);

    m_footerHintLbl = new QLabel(QStringLiteral("Готово до роботи."));
    m_footerHintLbl->setStyleSheet(QStringLiteral("color: #aab2c2; font-size: 12px;"));
    footerLayout->addWidget(m_footerHintLbl, 1);

    auto* resetBtn = new QPushButton(QStringLiteral("↺ Відновити за замовчуванням"));
    resetBtn->setMinimumHeight(38);
    footerLayout->addWidget(resetBtn);

    m_applyBtn = new QPushButton(QStringLiteral("✓ Застосувати до миші"));
    m_applyBtn->setObjectName(QStringLiteral("applyPrimaryBtn"));
    m_applyBtn->setMinimumHeight(38);
    m_applyBtn->setMinimumWidth(210);
    m_applyBtn->setCursor(Qt::PointingHandCursor);
    footerLayout->addWidget(m_applyBtn);

    rootVBox->addWidget(footerFrame);

    // === Підключення сигналів ===
    connect(m_mouseWidget, &MouseWidget::buttonClicked, this, &MainWindow::onButtonSlotClicked);

    connect(readFromMouseBtn, &QPushButton::clicked, this, [this]() {
        connectAndReadMouse(true);
    });

    connect(m_profileCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_syncingUi || idx < 0 || idx >= static_cast<int>(m_profiles.size())) return;
        m_currentProfileIdx = idx;
        syncUiFromCurrentProfile();
        if (m_devInfo.connected && idx < m_devInfo.hardwareProfileCount) {
            QString err;
            if (m_backend.switchActiveModeOnly(m_devInfo, idx, err)) {
                m_devInfo.activeHardwareProfile = idx;
                m_footerHintLbl->setText(QStringLiteral("Активний апаратний режим перемкнуто на «%1».").arg(m_profiles[idx].name));
            }
        }
    });

    connect(m_xyIndepCheck, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_syncingUi) return;
        auto& prof = m_profiles[m_currentProfileIdx];
        prof.xyIndependent = checked;
        if (!checked) {
            for (auto& s : prof.dpiStages) s.dpiY = s.dpiX;
        }
        syncUiFromCurrentProfile();
        markUnappliedChanges();
    });

    connect(m_rateGroup, &QButtonGroup::idClicked, this, [this](int hz) {
        if (m_syncingUi) return;
        m_profiles[m_currentProfileIdx].pollingRateHz = hz;
        markUnappliedChanges();
    });

    connect(m_lodCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_syncingUi) return;
        m_profiles[m_currentProfileIdx].lodLevel = idx;
        markUnappliedChanges();
    });

    connect(m_ledEffectCombo, &QComboBox::currentIndexChanged, this, [this]() {
        if (m_syncingUi) return;
        int eff = m_ledEffectCombo->currentData().toInt();
        m_profiles[m_currentProfileIdx].led.effect = static_cast<LedEffect>(eff);
        updateLedControlsVisibility();
        updateMouseVisualPreview();
        markUnappliedChanges();
    });

    connect(m_ledBrightnessSlider, &QSlider::valueChanged, this, [this](int val) {
        m_ledBrightnessValLbl->setText(QStringLiteral("%1%").arg(val * 25));
        if (m_syncingUi) return;
        m_profiles[m_currentProfileIdx].led.brightness = val;
        updateMouseVisualPreview();
        markUnappliedChanges();
    });

    connect(m_ledSpeedSlider, &QSlider::valueChanged, this, [this](int val) {
        m_ledSpeedValLbl->setText(QStringLiteral("%1 / 4").arg(val + 1));
        if (m_syncingUi) return;
        m_profiles[m_currentProfileIdx].led.speed = val;
        markUnappliedChanges();
    });

    connect(m_ledDirectionCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_syncingUi) return;
        m_profiles[m_currentProfileIdx].led.direction = idx;
        markUnappliedChanges();
    });

    connect(m_breathingCountSpin, &QSpinBox::valueChanged, this, [this](int cnt) {
        if (m_syncingUi) return;
        m_profiles[m_currentProfileIdx].led.breathingColorCount = cnt;
        updateLedControlsVisibility();
        updateMouseVisualPreview();
        markUnappliedChanges();
    });

    connect(macroBtn, &QPushButton::clicked, this, &MainWindow::onOpenMacroEditor);
    connect(importBtn, &QPushButton::clicked, this, &MainWindow::onImportProfile);
    connect(exportBtn, &QPushButton::clicked, this, &MainWindow::onExportProfile);
    connect(resetBtn, &QPushButton::clicked, this, &MainWindow::onFactoryReset);
    connect(m_applyBtn, &QPushButton::clicked, this, &MainWindow::onApplyToMouse);

    syncUiFromCurrentProfile();
}

void MainWindow::setupTrayIcon() {
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;

    m_trayIcon = new QSystemTrayIcon(QIcon(QStringLiteral(":/assets/app_icon.png")), this);
    m_trayIcon->setToolTip(QStringLiteral("2E GAMING HYPER SPEED MOUSE LITE"));

    auto* menu = new QMenu(this);
    auto* showAct = menu->addAction(QStringLiteral("Відкрити конфігуратор"));
    connect(showAct, &QAction::triggered, this, [this]() {
        showNormal();
        raise();
        activateWindow();
    });
    menu->addSeparator();
    auto* quitAct = menu->addAction(QStringLiteral("Вихід"));
    connect(quitAct, &QAction::triggered, qApp, &QApplication::quit);

    m_trayIcon->setContextMenu(menu);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) {
            if (isVisible()) {
                hide();
            } else {
                showNormal();
                raise();
                activateWindow();
            }
        }
    });
    m_trayIcon->show();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    saveLocalState();
    QMainWindow::closeEvent(event);
}

void MainWindow::connectAndReadMouse(bool showSuccessToast) {
    m_backend.closeNotificationMonitor();
    if (m_hidNotifier) {
        m_hidNotifier->deleteLater();
        m_hidNotifier = nullptr;
    }

    QString err;
    std::vector<ProfileConfig> hwProfiles;
    if (m_backend.readAllFromMouse(m_devInfo, hwProfiles, err)) {
        m_profiles = std::move(hwProfiles);
        for (size_t i = 0; i < m_profiles.size(); ++i) {
            if (i == 0) m_profiles[i].name = QStringLiteral("Профіль 1 (Основний)");
            else if (i == 1) m_profiles[i].name = QStringLiteral("Профіль 2 (Ігровий)");
            else m_profiles[i].name = QStringLiteral("Профіль %1").arg(i + 1);
        }
        m_currentProfileIdx = std::clamp(m_devInfo.activeHardwareProfile, 0, static_cast<int>(m_profiles.size()) - 1);
        m_dirty = false;

        // Підписуємось на вхідні події миші Report ID 0x07 (натискання кнопки DPI на корпусі)
        if (m_backend.openNotificationMonitor(m_devInfo.hidrawPath)) {
            m_hidNotifier = new QSocketNotifier(m_backend.notificationFd(), QSocketNotifier::Read, this);
            connect(m_hidNotifier, &QSocketNotifier::activated, this, [this]() {
                int ord = -1, mode = -1;
                if (m_backend.pollNotification(ord, mode)) {
                    // Перечитуємо актуальний стан активного профілю з миші після апаратного перемикання
                    if (!m_dirty) {
                        connectAndReadMouse(false);
                    }
                }
            });
        }

        m_footerHintLbl->setText(QStringLiteral("Налаштування успішно зчитано з пам'яті миші (%1).").arg(m_devInfo.hidrawPath));
        if (showSuccessToast) {
            QMessageBox::information(this, QStringLiteral("Зчитано з миші"),
                                     QStringLiteral("Поточну конфігурацію миші успішно завантажено."));
        }
    } else {
        m_footerHintLbl->setText(err);
        if (showSuccessToast) {
            QMessageBox::warning(this, QStringLiteral("Зв'язок із мишею"), err);
        }
    }

    m_syncingUi = true;
    m_profileCombo->clear();
    for (size_t i = 0; i < m_profiles.size(); ++i) {
        m_profileCombo->addItem(m_profiles[i].name, static_cast<int>(i));
    }
    m_profileCombo->setCurrentIndex(m_currentProfileIdx);
    m_syncingUi = false;

    updateStatusBanner();
    syncUiFromCurrentProfile();
}

void MainWindow::updateStatusBanner() {
    if (m_devInfo.connected) {
        m_statusBadge->setText(QStringLiteral("● Підключено"));
        m_statusBadge->setStyleSheet(QStringLiteral(
            "padding: 5px 12px; border-radius: 12px; font-weight: 700; font-size: 12px; "
            "background-color: #133822; color: #4ade80; border: 1px solid #22663d;"));
        QString vidHex = QStringLiteral("%1").arg(m_devInfo.vid, 4, 16, QChar('0')).toUpper();
        QString pidHex = QStringLiteral("%1").arg(m_devInfo.pid, 4, 16, QChar('0')).toUpper();
        m_deviceDetailsLbl->setText(QStringLiteral("PixArt PMW3325  •  USB %1:%2  •  Прошивка %3  •  %4")
                                        .arg(vidHex, pidHex,
                                             m_devInfo.firmwarePsd.isEmpty() ? QStringLiteral("STD") : m_devInfo.firmwarePsd,
                                             m_devInfo.hidrawPath));
    } else if (m_devInfo.permissionDenied) {
        m_statusBadge->setText(QStringLiteral("⚠ Немає прав hidraw"));
        m_statusBadge->setStyleSheet(QStringLiteral(
            "padding: 5px 12px; border-radius: 12px; font-weight: 700; font-size: 12px; "
            "background-color: #3d2c0d; color: #facc15; border: 1px solid #785616;"));
        m_deviceDetailsLbl->setText(QStringLiteral("Знайдено %1 (%2:%3), але доступ заборонено. Запустіть ./install.sh --udev")
                                        .arg(m_devInfo.hidrawPath)
                                        .arg(m_devInfo.vid, 4, 16, QChar('0'))
                                        .arg(m_devInfo.pid, 4, 16, QChar('0')));
    } else {
        m_statusBadge->setText(QStringLiteral("○ Не підключено"));
        m_statusBadge->setStyleSheet(QStringLiteral(
            "padding: 5px 12px; border-radius: 12px; font-weight: 700; font-size: 12px; "
            "background-color: #3b151a; color: #f87171; border: 1px solid #6e232c;"));
        m_deviceDetailsLbl->setText(QStringLiteral("Автономний режим редагування профілів (підключіть мишу по USB)"));
    }
}

void MainWindow::syncUiFromCurrentProfile() {
    if (m_currentProfileIdx < 0 || m_currentProfileIdx >= static_cast<int>(m_profiles.size())) return;
    m_syncingUi = true;

    const auto& prof = m_profiles[m_currentProfileIdx];
    QStringList macNames;
    for (const auto& m : m_macros) macNames << m.name;

    for (int i = 0; i < PHYSICAL_BUTTONS; ++i) {
        m_btnAssignButtons[i]->setText(prof.buttons[i].displayName(macNames));
    }

    m_xyIndepCheck->setChecked(prof.xyIndependent);

    for (int i = 0; i < MAX_DPI_STAGES; ++i) {
        const auto& s = prof.dpiStages[i];
        auto& row = m_dpiRows[i];
        row.activeRadio->setChecked(prof.activeDpiStage == i);
        row.enableCheck->setChecked(s.enabled);
        row.sliderX->setValue(dpiToPmw3325Reg(s.dpiX) - 1);
        row.spinX->setValue(s.dpiX);
        row.spinY->setValue(s.dpiY);
        row.lblY->setVisible(prof.xyIndependent);
        row.spinY->setVisible(prof.xyIndependent);
        row.sliderX->setEnabled(s.enabled);
        row.spinX->setEnabled(s.enabled);
        row.spinY->setEnabled(s.enabled);
        styleColorButton(row.colorBtn, s.color);
    }

    if (auto* btn = m_rateGroup->button(prof.pollingRateHz)) {
        btn->setChecked(true);
    } else {
        m_rateButtons[2]->setChecked(true);
    }

    m_lodCombo->setCurrentIndex(std::clamp(prof.lodLevel, 0, 2));

    int effIdx = m_ledEffectCombo->findData(static_cast<int>(prof.led.effect));
    if (effIdx >= 0) m_ledEffectCombo->setCurrentIndex(effIdx);

    m_ledBrightnessSlider->setValue(std::clamp(prof.led.brightness, 0, 4));
    m_ledBrightnessValLbl->setText(QStringLiteral("%1%").arg(prof.led.brightness * 25));

    m_ledSpeedSlider->setValue(std::clamp(prof.led.speed, 0, 3));
    m_ledSpeedValLbl->setText(QStringLiteral("%1 / 4").arg(prof.led.speed + 1));

    m_ledDirectionCombo->setCurrentIndex(std::clamp(prof.led.direction, 0, 1));
    m_breathingCountSpin->setValue(std::clamp(prof.led.breathingColorCount, 1, 7));

    m_syncingUi = false;

    updateLedControlsVisibility();
    updateMouseVisualPreview();
}

void MainWindow::updateLedControlsVisibility() {
    const auto& led = m_profiles[m_currentProfileIdx].led;
    const LedEffect e = led.effect;

    bool hasBri = (e != LedEffect::Off);
    bool hasSpd = (e != LedEffect::Off && e != LedEffect::Steady && e != LedEffect::ColorfulSteady);
    bool hasDir = (e == LedEffect::ColorStream);

    m_ledBrightnessRow->setVisible(hasBri);
    m_ledSpeedRow->setVisible(hasSpd);
    m_ledDirectionRow->setVisible(hasDir);

    int colorCount = 0;
    bool showCountSpin = false;
    if (e == LedEffect::Steady) {
        colorCount = 1;
        styleColorButton(m_ledColorBtns[0], led.steadyColor);
    } else if (e == LedEffect::Breathing) {
        colorCount = std::clamp(led.breathingColorCount, 1, 7);
        showCountSpin = true;
        for (int i = 0; i < colorCount; ++i) {
            styleColorButton(m_ledColorBtns[i], led.breathingColors[i]);
        }
    } else if (e == LedEffect::ColorfulSteady) {
        colorCount = 5;
        for (int i = 0; i < 5; ++i) {
            styleColorButton(m_ledColorBtns[i], led.zoneColors[i]);
        }
    } else if (e == LedEffect::Flicker) {
        colorCount = 2;
        for (int i = 0; i < 2; ++i) {
            styleColorButton(m_ledColorBtns[i], led.flickerColors[i]);
        }
    }

    m_breathingCountSpin->setVisible(showCountSpin);
    for (int i = 0; i < 7; ++i) {
        m_ledColorBtns[i]->setVisible(i < colorCount);
    }
    m_ledColorsBox->setVisible(colorCount > 0);
}

void MainWindow::updateMouseVisualPreview() {
    const auto& prof = m_profiles[m_currentProfileIdx];
    int st = std::clamp(prof.activeDpiStage, 0, MAX_DPI_STAGES - 1);
    m_mouseWidget->setPreviewColors(prof.dpiStages[st].color, prof.led);
}

void MainWindow::markUnappliedChanges() {
    m_dirty = true;
    m_footerHintLbl->setText(QStringLiteral("Є незбережені зміни — натисніть «Застосувати до миші» для запису у пристрій."));
}

void MainWindow::onButtonSlotClicked(int btnIndex) {
    if (btnIndex < 0 || btnIndex >= PHYSICAL_BUTTONS) return;
    m_mouseWidget->setSelectedButton(btnIndex);

    auto& prof = m_profiles[m_currentProfileIdx];
    KeyAssignDialog dlg(btnIndex + 1, prof.buttons[btnIndex], m_macros, this);
    if (dlg.exec() == QDialog::Accepted) {
        ButtonBinding chosen = dlg.selectedBinding();

        // Перевірка, чи залишається хоча б одна Ліва кнопка миші
        bool anyLeft = chosen.isLeftClick();
        for (int i = 0; i < PHYSICAL_BUTTONS; ++i) {
            if (i != btnIndex && prof.buttons[i].isLeftClick()) {
                anyLeft = true;
                break;
            }
        }
        if (!anyLeft) {
            QMessageBox::warning(this, QStringLiteral("Захист керування"),
                                 QStringLiteral("Принаймні одна кнопка повинна залишатися налаштованою як «Ліва кнопка миші»!"));
            m_mouseWidget->setSelectedButton(-1);
            return;
        }

        prof.buttons[btnIndex] = chosen;
        syncUiFromCurrentProfile();
        markUnappliedChanges();
    }
    m_mouseWidget->setSelectedButton(-1);
}

void MainWindow::onOpenMacroEditor() {
    MacroEditorDialog dlg(m_macros, this);
    if (dlg.exec() == QDialog::Accepted) {
        m_macros = dlg.macros();
        saveLocalState();
        syncUiFromCurrentProfile();
        markUnappliedChanges();
    }
}

void MainWindow::onApplyToMouse() {
    saveLocalState();
    if (!m_devInfo.connected) {
        m_devInfo = m_backend.probeDevice();
        updateStatusBanner();
    }
    if (!m_devInfo.connected) {
        QMessageBox::warning(this, QStringLiteral("Пристрій не підключено"),
                             QStringLiteral("Мишу не знайдено або немає доступу до /dev/hidraw. Налаштування збережено локально."));
        return;
    }

    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString err;
    bool ok = m_backend.applyProfileToMouse(m_devInfo, m_currentProfileIdx, m_profiles[m_currentProfileIdx],
                                            m_macros, true, err);
    QApplication::restoreOverrideCursor();

    if (ok) {
        m_dirty = false;
        const auto& prof = m_profiles[m_currentProfileIdx];
        int curDpi = prof.dpiStages[prof.activeDpiStage].dpiX;
        m_footerHintLbl->setText(QStringLiteral("✓ Записано у мишу: %1 • %2 DPI • %3 Гц")
                                     .arg(prof.name)
                                     .arg(curDpi)
                                     .arg(prof.pollingRateHz));
    } else {
        QMessageBox::critical(this, QStringLiteral("Помилка запису"), err);
    }
}

void MainWindow::onFactoryReset() {
    auto ans = QMessageBox::question(
        this,
        QStringLiteral("Відновлення стандартних налаштувань"),
        QStringLiteral("Скинути поточний профіль «%1» до заводських налаштувань 2E Gaming HyperSpeed Lite?\n"
                       "(DPI: 800/1200/1600/3200/4000/7500, 500 Гц, стандартні кнопки)")
            .arg(m_profiles[m_currentProfileIdx].name),
        QMessageBox::Yes | QMessageBox::No);

    if (ans != QMessageBox::Yes) return;

    QString keepName = m_profiles[m_currentProfileIdx].name;
    ProfileConfig def = ProfileConfig::factoryDefault(m_currentProfileIdx);
    def.name = keepName;
    m_profiles[m_currentProfileIdx] = def;

    syncUiFromCurrentProfile();
    markUnappliedChanges();
    if (m_devInfo.connected) {
        onApplyToMouse();
    }
}

void MainWindow::onExportProfile() {
    const auto& prof = m_profiles[m_currentProfileIdx];
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Експортувати профіль"),
                                                prof.name + QStringLiteral(".json"),
                                                QStringLiteral("Профіль 2E Gaming (*.json)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(prof.toJson()).toJson(QJsonDocument::Indented));
        m_footerHintLbl->setText(QStringLiteral("Профіль експортовано у %1").arg(path));
    }
}

void MainWindow::onImportProfile() {
    QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Імпортувати профіль"),
                                                QString(),
                                                QStringLiteral("Профіль 2E Gaming (*.json)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        QMessageBox::warning(this, QStringLiteral("Помилка"), QStringLiteral("Некоректний файл профілю JSON."));
        return;
    }

    QString keepName = m_profiles[m_currentProfileIdx].name;
    ProfileConfig loaded = ProfileConfig::fromJson(doc.object());
    loaded.name = keepName;
    m_profiles[m_currentProfileIdx] = loaded;

    syncUiFromCurrentProfile();
    markUnappliedChanges();
}

QColor MainWindow::pickColor(const QColor& initial, const QString& title) {
    QColorDialog dlg(initial, this);
    dlg.setWindowTitle(title);
    dlg.setOption(QColorDialog::DontUseNativeDialog, false);
    if (dlg.exec() == QDialog::Accepted) {
        return dlg.selectedColor();
    }
    return QColor();
}

void MainWindow::styleColorButton(QPushButton* btn, const QColor& c) {
    btn->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: %1; border: 2px solid #4a5162; border-radius: 6px; }"
        "QPushButton:hover { border-color: #ffd200; }")
                           .arg(c.name(QColor::HexRgb)));
}

} // namespace TwoE
