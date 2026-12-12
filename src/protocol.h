#pragma once

#include <QColor>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <array>
#include <cstdint>
#include <vector>

namespace TwoE {

constexpr uint16_t VENDOR_ID = 0x258A;
constexpr int MAX_DPI_STAGES = 6;
constexpr int MATRIX_SLOTS = 20;
constexpr int PHYSICAL_BUTTONS = 7;
constexpr int MAX_MACROS = 14;
constexpr int RAW_PROFILE_SIZE = 140;
constexpr int RAW_MATRIX_SIZE = 80;

struct DpiStage {
    bool enabled = true;
    int dpiX = 800;
    int dpiY = 800;
    QColor color = QColor(255, 0, 0);
};

enum class LedEffect : uint8_t {
    Off = 0,            // Немає (Вимкнено)
    ColorStream = 1,    // Кольоровий потік
    Steady = 2,         // Постійний
    Breathing = 3,      // Дихання/Пульсація
    Tail = 4,           // Хвіст
    Neon = 5,           // Неон
    ColorfulSteady = 6, // Яскравий постійний (5 зон)
    Flicker = 7,        // Мерехтіння (2 кольори)
    StarsTwinkle = 8,   // Зоряне мерехтіння
    Wave = 9            // Хвиля
};

struct LedSettings {
    LedEffect effect = LedEffect::StarsTwinkle;
    int speed = 2;       // 0..3
    int brightness = 4;  // 0..4
    int direction = 0;   // 0 = Вперед, 1 = Назад (для Кольорового потоку)

    QColor steadyColor = QColor(255, 0, 0);
    int breathingColorCount = 7; // 1..7
    std::array<QColor, 7> breathingColors = {
        QColor(255, 0, 0),   QColor(0, 0, 255),   QColor(0, 255, 0),
        QColor(128, 0, 255), QColor(250, 198, 3), QColor(250, 3, 106),
        QColor(250, 0, 250)
    };
    std::array<QColor, 5> zoneColors = {
        QColor(255, 0, 0),   QColor(0, 0, 255),   QColor(0, 255, 0),
        QColor(128, 0, 255), QColor(250, 198, 3)
    };
    std::array<QColor, 2> flickerColors = {
        QColor(255, 0, 0), QColor(0, 0, 255)
    };
};

enum class ButtonCategory {
    MouseButton,
    FireKey,
    DpiControl,
    MediaKey,
    KeyboardCombo,
    Macro,
    DeviceControl,
    Disabled
};

struct ButtonBinding {
    uint32_t rawCode = 0x00000111;

    static ButtonBinding leftClick()   { return {0x00000111}; }
    static ButtonBinding rightClick()  { return {0x00000211}; }
    static ButtonBinding middleClick() { return {0x00000411}; }
    static ButtonBinding back()        { return {0x00000811}; }
    static ButtonBinding forward()     { return {0x00001011}; }
    static ButtonBinding doubleClick() { return {0x02320131}; }
    static ButtonBinding tripleClick() { return {0x03320131}; }
    static ButtonBinding scrollUp()    { return {0x00000112}; }
    static ButtonBinding scrollDown()  { return {0x0000FF12}; }
    static ButtonBinding scrollLeft()  { return {0x0000FF13}; }
    static ButtonBinding scrollRight() { return {0x00000113}; }

    static ButtonBinding dpiLoop()     { return {0x00000041}; }
    static ButtonBinding dpiPlus()     { return {0x00000141}; }
    static ButtonBinding dpiMinus()    { return {0x00000241}; }
    static ButtonBinding dpiSniper(int dpi);

    static ButtonBinding ledSwitch()   { return {0x00000450}; }
    static ButtonBinding ledToggle()   { return {0x00000650}; }
    static ButtonBinding rateSwitch()  { return {0x00000750}; }
    static ButtonBinding modeSwitch()  { return {0x00000850}; }
    static ButtonBinding disabled()    { return {0x00000150}; }

    static ButtonBinding fireKey(uint8_t intervalMs, uint8_t repeats);
    static ButtonBinding keyCombo(uint8_t hidModifiers, uint8_t hidKey);
    static ButtonBinding media(uint32_t consumerMask24);
    static ButtonBinding macro(uint8_t macroSlot1Based, uint8_t loopMode);

    bool isLeftClick() const { return rawCode == 0x00000111; }
    QString displayName(const QStringList& macroNames = {}) const;
};

struct MacroEvent {
    enum class Type {
        KeyDown,
        KeyUp,
        MouseDown,
        MouseUp
    };
    Type type = Type::KeyDown;
    uint8_t code = 0x04;   // USB HID Usage ID або маска кнопки миші (1,2,4,8,16)
    int delayMs = 20;      // 1..4095 мс

    QJsonObject toJson() const;
    static MacroEvent fromJson(const QJsonObject& obj);
};

struct MacroDefinition {
    QString name;
    int loopMode = 0;      // 0 = Задати к-сть циклів (1 раз), 1 = Поки утримується, 2 = До натискання будь-якої клавіші
    int repeatCount = 1;   // 1..255 (використовується для розгортання або прапора циклу)
    QList<MacroEvent> events;

    std::array<uint8_t, 506> encodeHardwarePayload() const;
    QJsonObject toJson() const;
    static MacroDefinition fromJson(const QJsonObject& obj);
};

struct ProfileConfig {
    QString name = "Профіль 1";
    int pollingRateHz = 500; // 125, 250, 500, 1000
    bool xyIndependent = false;
    int activeDpiStage = 1;  // 0..5
    int lodLevel = 1;        // 0..2
    std::array<DpiStage, MAX_DPI_STAGES> dpiStages;
    LedSettings led;
    // 7 фізичних кнопок: 1=ЛКМ, 2=ПКМ, 3=СКМ, 4=DPI, 5=Вперед, 6=Назад, 7=Ефект LED
    std::array<ButtonBinding, PHYSICAL_BUTTONS> buttons;

    std::array<uint8_t, RAW_PROFILE_SIZE> rawProfile{};
    std::array<uint8_t, RAW_MATRIX_SIZE> rawMatrix{};
    bool hasRawProfile = false;
    bool hasRawMatrix = false;
    bool m201LedLayout = false; // true для PID 0x1007 (M201 / MsFw=3), false для PID 0x0029 (V127 / MsFw=1)

    static ProfileConfig factoryDefault(int index = 0);
    void decodeFromRaw();
    void encodeToRaw();

    QJsonObject toJson() const;
    static ProfileConfig fromJson(const QJsonObject& obj);
};

// Мапінг фізичних кнопок 1..7 на індекси апаратної матриці (0-based, з Cfg.ini K1_1..K7_1)
// K1=1->0, K2=2->1, K3=3->2, K4=6->5, K5=5->4, K6=4->3, K7=7->6
constexpr std::array<int, PHYSICAL_BUTTONS> BUTTON_TO_MATRIX_SLOT = {0, 1, 2, 5, 4, 3, 6};

struct DeviceInfo {
    bool connected = false;
    bool permissionDenied = false;
    QString hidrawPath;
    uint16_t vid = 0;
    uint16_t pid = 0;
    QString productName;
    QString firmwarePsd;
    int sensorId = 0x3325;
    int hardwareProfileCount = 2;
    int activeHardwareProfile = 0; // 0-based
};

// Допоміжні функції для таблиці DPI сенсора PMW3325 та клавіш USB HID
const std::vector<int>& pmw3325DpiSteps();
int snapToPmw3325Dpi(int dpi);
uint8_t dpiToPmw3325Reg(int dpi);
int pmw3325RegToDpi(uint8_t reg);

struct HidKeyEntry {
    uint8_t hidUsage;
    int qtKey;
    const char* label;
};

const std::vector<HidKeyEntry>& hidKeyboardTable();
uint8_t qtKeyToHidUsage(int qtKey);
QString hidUsageToName(uint8_t hidUsage);

struct MediaKeyEntry {
    uint32_t mask24;
    const char* labelUk;
};
const std::vector<MediaKeyEntry>& mediaKeyTable();

class HidDeviceBackend {
public:
    HidDeviceBackend() = default;
    ~HidDeviceBackend();

    DeviceInfo probeDevice();
    bool readAllFromMouse(DeviceInfo& info, std::vector<ProfileConfig>& profiles, QString& errorOut);
    bool applyProfileToMouse(const DeviceInfo& info, int profileIndex, ProfileConfig& profile,
                             const QList<MacroDefinition>& macros, bool switchActiveMode, QString& errorOut);
    bool switchActiveModeOnly(const DeviceInfo& info, int profileIndex, QString& errorOut);

    // Читання вхідних сповіщень Report ID 0x07 (перемикання DPI/профілю кнопкою на миші)
    bool openNotificationMonitor(const QString& hidrawPath);
    void closeNotificationMonitor();
    int notificationFd() const { return m_notifyFd; }
    bool pollNotification(int& newDpiStageOrdinalOut, int& newModeOut);

private:
    int m_notifyFd = -1;

    static bool sendCmd(int fd, const std::array<uint8_t, 5>& cmd);
    static bool getCmd(int fd, std::array<uint8_t, 5>& out);
    static bool sendData(int fd, const std::array<uint8_t, 514>& payload);
    static bool getData(int fd, std::array<uint8_t, 500>& out);
};

} // namespace TwoE
