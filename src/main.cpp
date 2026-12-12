#include "main_window.h"
#include "protocol.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QTextStream>

using namespace TwoE;

static QString appStyleSheet() {
    return QStringLiteral(R"(
        QMainWindow, QDialog {
            background-color: #0d0f13;
            color: #e4e8f0;
        }
        QWidget {
            color: #e4e8f0;
            font-family: "Noto Sans", "Inter", "Cantarell", sans-serif;
            font-size: 13px;
        }
        QFrame#headerCard, QFrame#footerCard {
            background-color: #151922;
            border: 1px solid #252b39;
            border-radius: 10px;
        }
        QGroupBox {
            background-color: #14171f;
            border: 1px solid #242a38;
            border-radius: 10px;
            margin-top: 10px;
            padding: 14px 12px 12px 12px;
            font-weight: 700;
            color: #ffd200;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            subcontrol-position: top left;
            left: 12px;
            padding: 0 6px;
        }
        QPushButton {
            background-color: #1e2330;
            border: 1px solid #30384a;
            border-radius: 7px;
            padding: 5px 12px;
            color: #e4e8f0;
            font-weight: 600;
        }
        QPushButton:hover {
            background-color: #272e3f;
            border-color: #ffd200;
            color: #ffffff;
        }
        QPushButton:pressed {
            background-color: #323b50;
        }
        QPushButton#applyPrimaryBtn {
            background-color: #ffd200;
            border: 1px solid #ffd200;
            color: #0b0c0e;
            font-weight: 800;
            font-size: 13px;
        }
        QPushButton#applyPrimaryBtn:hover {
            background-color: #ffe042;
            border-color: #ffe042;
        }
        QPushButton#secondaryAccentBtn {
            background-color: #1c202c;
            border: 1px solid #48526a;
            color: #ffd200;
        }
        QPushButton#secondaryAccentBtn:hover {
            border-color: #ffd200;
            background-color: #262b3a;
        }
        QPushButton#ratePill:checked {
            background-color: #e60012;
            border-color: #ff2a3a;
            color: #ffffff;
            font-weight: 800;
        }
        QComboBox, QSpinBox, QLineEdit {
            background-color: #1b202c;
            border: 1px solid #2e3648;
            border-radius: 6px;
            padding: 4px 8px;
            color: #f0f3f8;
            min-height: 24px;
        }
        QComboBox:hover, QSpinBox:hover, QLineEdit:hover {
            border-color: #ffd200;
        }
        QComboBox QAbstractItemView {
            background-color: #181c26;
            border: 1px solid #3a4358;
            selection-background-color: #ffd200;
            selection-color: #0b0c0e;
        }
        QSlider::groove:horizontal {
            height: 6px;
            background: #252b3a;
            border-radius: 3px;
        }
        QSlider::sub-page:horizontal {
            background: #ffd200;
            border-radius: 3px;
        }
        QSlider::handle:horizontal {
            background: #ffffff;
            border: 2px solid #ffd200;
            width: 14px;
            height: 14px;
            margin: -5px 0;
            border-radius: 8px;
        }
        QSlider::handle:horizontal:disabled {
            background: #555c6e;
            border-color: #555c6e;
        }
        QTableWidget, QListWidget {
            background-color: #10131a;
            border: 1px solid #262c3b;
            border-radius: 6px;
            gridline-color: #202532;
        }
        QHeaderView::section {
            background-color: #1b202c;
            color: #cfd6e4;
            border: none;
            padding: 6px;
            font-weight: 700;
        }
        QCheckBox, QRadioButton {
            spacing: 6px;
            color: #d8dee9;
        }
        QRadioButton::indicator {
            width: 15px;
            height: 15px;
            border-radius: 8px;
            border: 2px solid #4a5368;
            background-color: #161a24;
        }
        QRadioButton::indicator:hover {
            border-color: #ffd200;
        }
        QRadioButton::indicator:checked {
            border: 4px solid #ffd200;
            background-color: #0d0f13;
        }
        QCheckBox::indicator {
            width: 15px;
            height: 15px;
            border-radius: 4px;
            border: 2px solid #4a5368;
            background-color: #161a24;
        }
        QCheckBox::indicator:hover {
            border-color: #ffd200;
        }
        QCheckBox::indicator:checked {
            border-color: #ffd200;
            background-color: #ffd200;
        }
    )");
}

static int runCli(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("2e-hyperspeed-lite"));
    app.setApplicationVersion(QStringLiteral("1.0.5-linux"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Утиліта налаштування миші 2E GAMING HYPER SPEED MOUSE LITE для Linux"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption statusOpt(QStringLiteral("status"), QStringLiteral("Показати стан підключеної миші та активні параметри"));
    QCommandLineOption profileOpt(QStringLiteral("profile"), QStringLiteral("Обрати номер апаратного профілю (1 або 2)"), QStringLiteral("N"));
    QCommandLineOption dpiOpt(QStringLiteral("dpi"), QStringLiteral("Встановити DPI для активного рівня (200..10000)"), QStringLiteral("DPI"));
    QCommandLineOption stageOpt(QStringLiteral("stage"), QStringLiteral("Зробити активним рівень DPI (1..6)"), QStringLiteral("STAGE"));
    QCommandLineOption rateOpt(QStringLiteral("rate"), QStringLiteral("Встановити частоту опитування USB (125, 250, 500, 1000)"), QStringLiteral("HZ"));
    QCommandLineOption ledOpt(QStringLiteral("led"), QStringLiteral("Встановити режим підсвічування (0=Вимк, 1=Потік, 2=Постійний, 3=Дихання, 4=Хвіст, 5=Неон, 6=Зони, 7=Мерехтіння, 8=Зірки, 9=Хвиля)"), QStringLiteral("MODE"));
    QCommandLineOption resetOpt(QStringLiteral("reset"), QStringLiteral("Скинути активний профіль до заводських налаштувань"));

    parser.addOption(statusOpt);
    parser.addOption(profileOpt);
    parser.addOption(dpiOpt);
    parser.addOption(stageOpt);
    parser.addOption(rateOpt);
    parser.addOption(ledOpt);
    parser.addOption(resetOpt);

    parser.process(app);

    QTextStream out(stdout);
    QTextStream errOut(stderr);

    HidDeviceBackend backend;
    DeviceInfo info;
    std::vector<ProfileConfig> profiles;
    QString err;

    if (!backend.readAllFromMouse(info, profiles, err)) {
        errOut << "Помилка: " << err << "\n";
        return 1;
    }

    int targetIdx = info.activeHardwareProfile;
    if (parser.isSet(profileOpt)) {
        int p = parser.value(profileOpt).toInt() - 1;
        if (p < 0 || p >= info.hardwareProfileCount) {
            errOut << "Некоректний номер профілю (доступно: 1.." << info.hardwareProfileCount << ")\n";
            return 1;
        }
        targetIdx = p;
    }

    bool needWrite = false;
    bool onlySwitchProfile = parser.isSet(profileOpt) &&
                             !parser.isSet(dpiOpt) && !parser.isSet(stageOpt) &&
                             !parser.isSet(rateOpt) && !parser.isSet(ledOpt) &&
                             !parser.isSet(resetOpt);

    if (onlySwitchProfile) {
        if (!backend.switchActiveModeOnly(info, targetIdx, err)) {
            errOut << "Помилка: " << err << "\n";
            return 1;
        }
        out << "Активний профіль перемкнуто на #" << (targetIdx + 1) << "\n";
        return 0;
    }

    ProfileConfig& prof = profiles[targetIdx];
    if (parser.isSet(resetOpt)) {
        prof = ProfileConfig::factoryDefault(targetIdx);
        needWrite = true;
    }
    if (parser.isSet(stageOpt)) {
        int st = parser.value(stageOpt).toInt() - 1;
        if (st < 0 || st >= MAX_DPI_STAGES) {
            errOut << "Рівень DPI має бути від 1 до 6.\n";
            return 1;
        }
        prof.dpiStages[st].enabled = true;
        prof.activeDpiStage = st;
        needWrite = true;
    }
    if (parser.isSet(dpiOpt)) {
        int d = snapToPmw3325Dpi(parser.value(dpiOpt).toInt());
        prof.dpiStages[prof.activeDpiStage].dpiX = d;
        prof.dpiStages[prof.activeDpiStage].dpiY = d;
        needWrite = true;
    }
    if (parser.isSet(rateOpt)) {
        int hz = parser.value(rateOpt).toInt();
        if (hz != 125 && hz != 250 && hz != 500 && hz != 1000) {
            errOut << "Частота має бути 125, 250, 500 або 1000 Гц.\n";
            return 1;
        }
        prof.pollingRateHz = hz;
        needWrite = true;
    }
    if (parser.isSet(ledOpt)) {
        int m = parser.value(ledOpt).toInt();
        if (m < 0 || m > 9) {
            errOut << "Режим LED має бути від 0 до 9.\n";
            return 1;
        }
        prof.led.effect = static_cast<LedEffect>(m);
        needWrite = true;
    }

    if (needWrite) {
        if (!backend.applyProfileToMouse(info, targetIdx, prof, {}, true, err)) {
            errOut << "Помилка запису: " << err << "\n";
            return 1;
        }
        out << "✓ Налаштування успішно застосовано до миші (Профіль #" << (targetIdx + 1) << ").\n";
    }

    if (parser.isSet(statusOpt) || needWrite) {
        out << "Пристрій:    " << info.productName << " (" << info.hidrawPath << ")\n";
        out << "USB ID:      " << QStringLiteral("%1:%2").arg(info.vid, 4, 16, QChar('0')).arg(info.pid, 4, 16, QChar('0')) << "\n";
        out << "Прошивка:    " << info.firmwarePsd << " (сенсор PixArt PMW3325)\n";
        out << "Профілів:    " << info.hardwareProfileCount << " (активний: #" << (targetIdx + 1) << ")\n";
        out << "Частота USB: " << prof.pollingRateHz << " Гц\n";
        out << "Поточний DPI: #" << (prof.activeDpiStage + 1) << " -> "
            << prof.dpiStages[prof.activeDpiStage].dpiX << " DPI\n";
        out << "Рівні DPI:   ";
        for (int i = 0; i < MAX_DPI_STAGES; ++i) {
            if (i > 0) out << " | ";
            out << "#" << (i + 1) << ":" << prof.dpiStages[i].dpiX
                << (prof.dpiStages[i].enabled ? "" : "(вимк)")
                << (i == prof.activeDpiStage ? "*" : "");
        }
        out << "\n";
        out << "LED ефект:   " << static_cast<int>(prof.led.effect)
            << " (яскравість " << (prof.led.brightness * 25) << "%, швидкість " << (prof.led.speed + 1) << "/4)\n";
    }

    return 0;
}

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QStringLiteral("--status") || arg == QStringLiteral("--profile") ||
            arg == QStringLiteral("--dpi") || arg == QStringLiteral("--stage") ||
            arg == QStringLiteral("--rate") || arg == QStringLiteral("--led") ||
            arg == QStringLiteral("--reset") || arg == QStringLiteral("--help") ||
            arg == QStringLiteral("-h") || arg == QStringLiteral("--version") ||
            arg == QStringLiteral("-v")) {
            return runCli(argc, argv);
        }
    }

    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("2e-gaming"));
    app.setApplicationName(QStringLiteral("2e-hyperspeed-lite"));
    app.setApplicationDisplayName(QStringLiteral("2E GAMING HYPER SPEED MOUSE LITE"));
    app.setApplicationVersion(QStringLiteral("1.0.5-linux"));
    app.setDesktopFileName(QStringLiteral("2e-hyperspeed-lite"));
    app.setStyleSheet(appStyleSheet());

    MainWindow win;
    for (int i = 1; i + 1 < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == QStringLiteral("--screenshot")) {
            QString outPath = QString::fromLocal8Bit(argv[i + 1]);
            win.show();
            QTimer::singleShot(250, &app, [&win, outPath, &app]() {
                win.grab().save(outPath);
                app.quit();
            });
            return app.exec();
        }
    }
    win.show();
    return app.exec();
}
