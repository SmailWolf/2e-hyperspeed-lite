#include "protocol.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QtGlobal>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <linux/hidraw.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace TwoE {

const std::vector<int>& pmw3325DpiSteps() {
    static const std::vector<int> steps = [] {
        std::vector<int> v;
        v.reserve(59);
        for (int d = 200; d <= 5000; d += 100) {
            v.push_back(d);
        }
        for (int d = 5500; d <= 10000; d += 500) {
            v.push_back(d);
        }
        return v;
    }();
    return steps;
}

int snapToPmw3325Dpi(int dpi) {
    const auto& steps = pmw3325DpiSteps();
    int best = steps.front();
    int bestDiff = std::abs(dpi - best);
    for (int s : steps) {
        int diff = std::abs(dpi - s);
        if (diff < bestDiff) {
            bestDiff = diff;
            best = s;
        }
    }
    return best;
}

uint8_t dpiToPmw3325Reg(int dpi) {
    const auto& steps = pmw3325DpiSteps();
    int snapped = snapToPmw3325Dpi(dpi);
    for (size_t i = 0; i < steps.size(); ++i) {
        if (steps[i] == snapped) {
            return static_cast<uint8_t>(i + 1);
        }
    }
    return 7; // 800 DPI
}

int pmw3325RegToDpi(uint8_t reg) {
    const auto& steps = pmw3325DpiSteps();
    if (reg >= 1 && reg <= steps.size()) {
        return steps[reg - 1];
    }
    return 800;
}

const std::vector<HidKeyEntry>& hidKeyboardTable() {
    static const std::vector<HidKeyEntry> table = {
        {0x04, Qt::Key_A, "A"}, {0x05, Qt::Key_B, "B"}, {0x06, Qt::Key_C, "C"},
        {0x07, Qt::Key_D, "D"}, {0x08, Qt::Key_E, "E"}, {0x09, Qt::Key_F, "F"},
        {0x0A, Qt::Key_G, "G"}, {0x0B, Qt::Key_H, "H"}, {0x0C, Qt::Key_I, "I"},
        {0x0D, Qt::Key_J, "J"}, {0x0E, Qt::Key_K, "K"}, {0x0F, Qt::Key_L, "L"},
        {0x10, Qt::Key_M, "M"}, {0x11, Qt::Key_N, "N"}, {0x12, Qt::Key_O, "O"},
        {0x13, Qt::Key_P, "P"}, {0x14, Qt::Key_Q, "Q"}, {0x15, Qt::Key_R, "R"},
        {0x16, Qt::Key_S, "S"}, {0x17, Qt::Key_T, "T"}, {0x18, Qt::Key_U, "U"},
        {0x19, Qt::Key_V, "V"}, {0x1A, Qt::Key_W, "W"}, {0x1B, Qt::Key_X, "X"},
        {0x1C, Qt::Key_Y, "Y"}, {0x1D, Qt::Key_Z, "Z"},
        {0x1E, Qt::Key_1, "1"}, {0x1F, Qt::Key_2, "2"}, {0x20, Qt::Key_3, "3"},
        {0x21, Qt::Key_4, "4"}, {0x22, Qt::Key_5, "5"}, {0x23, Qt::Key_6, "6"},
        {0x24, Qt::Key_7, "7"}, {0x25, Qt::Key_8, "8"}, {0x26, Qt::Key_9, "9"},
        {0x27, Qt::Key_0, "0"},
        {0x28, Qt::Key_Return, "Enter"},
        {0x29, Qt::Key_Escape, "Esc"},
        {0x2A, Qt::Key_Backspace, "Backspace"},
        {0x2B, Qt::Key_Tab, "Tab"},
        {0x2C, Qt::Key_Space, "Space"},
        {0x2D, Qt::Key_Minus, "-"},
        {0x2E, Qt::Key_Equal, "="},
        {0x2F, Qt::Key_BracketLeft, "["},
        {0x30, Qt::Key_BracketRight, "]"},
        {0x31, Qt::Key_Backslash, "\\"},
        {0x33, Qt::Key_Semicolon, ";"},
        {0x34, Qt::Key_Apostrophe, "'"},
        {0x35, Qt::Key_QuoteLeft, "`"},
        {0x36, Qt::Key_Comma, ","},
        {0x37, Qt::Key_Period, "."},
        {0x38, Qt::Key_Slash, "/"},
        {0x39, Qt::Key_CapsLock, "CapsLock"},
        {0x3A, Qt::Key_F1, "F1"}, {0x3B, Qt::Key_F2, "F2"}, {0x3C, Qt::Key_F3, "F3"},
        {0x3D, Qt::Key_F4, "F4"}, {0x3E, Qt::Key_F5, "F5"}, {0x3F, Qt::Key_F6, "F6"},
        {0x40, Qt::Key_F7, "F7"}, {0x41, Qt::Key_F8, "F8"}, {0x42, Qt::Key_F9, "F9"},
        {0x43, Qt::Key_F10, "F10"}, {0x44, Qt::Key_F11, "F11"}, {0x45, Qt::Key_F12, "F12"},
        {0x46, Qt::Key_Print, "PrintScreen"},
        {0x47, Qt::Key_ScrollLock, "ScrollLock"},
        {0x48, Qt::Key_Pause, "Pause"},
        {0x49, Qt::Key_Insert, "Insert"},
        {0x4A, Qt::Key_Home, "Home"},
        {0x4B, Qt::Key_PageUp, "PageUp"},
        {0x4C, Qt::Key_Delete, "Delete"},
        {0x4D, Qt::Key_End, "End"},
        {0x4E, Qt::Key_PageDown, "PageDown"},
        {0x4F, Qt::Key_Right, "Right"},
        {0x50, Qt::Key_Left, "Left"},
        {0x51, Qt::Key_Down, "Down"},
        {0x52, Qt::Key_Up, "Up"},
        {0xE0, Qt::Key_Control, "LCtrl"},
        {0xE1, Qt::Key_Shift, "LShift"},
        {0xE2, Qt::Key_Alt, "LAlt"},
        {0xE3, Qt::Key_Meta, "Super"}
    };
    return table;
}

uint8_t qtKeyToHidUsage(int qtKey) {
    if (qtKey == Qt::Key_Enter) return 0x28;
    for (const auto& entry : hidKeyboardTable()) {
        if (entry.qtKey == qtKey) {
            return entry.hidUsage;
        }
    }
    return 0;
}

QString hidUsageToName(uint8_t hidUsage) {
    for (const auto& entry : hidKeyboardTable()) {
        if (entry.hidUsage == hidUsage) {
            return QString::fromUtf8(entry.label);
        }
    }
    if (hidUsage == 0) return QStringLiteral("Немає");
    return QStringLiteral("Key(0x%1)").arg(hidUsage, 2, 16, QChar('0'));
}

const std::vector<MediaKeyEntry>& mediaKeyTable() {
    static const std::vector<MediaKeyEntry> media = {
        {0x000008, "Пуск / Пауза"},
        {0x000004, "Стоп"},
        {0x000002, "Попередній трек"},
        {0x000001, "Наступний трек"},
        {0x000040, "Збільшити гучність"},
        {0x000080, "Зменшити гучність"},
        {0x000010, "Вимкнути звук (Mute)"},
        {0x000100, "Медіаплеєр"},
        {0x002000, "Калькулятор"},
        {0x001000, "Ел. пошта"},
        {0x000200, "Файловий менеджер"},
        {0x020000, "Браузер: Головна"},
        {0x010000, "Браузер: Пошук"},
        {0x040000, "Браузер: Назад"},
        {0x080000, "Браузер: Вперед"},
        {0x200000, "Браузер: Оновити"},
        {0x100000, "Браузер: Стоп"},
        {0x400000, "Браузер: Улюблене"}
    };
    return media;
}

ButtonBinding ButtonBinding::dpiSniper(int dpi) {
    uint8_t reg = dpiToPmw3325Reg(dpi);
    return {static_cast<uint32_t>(0x00000042u | (static_cast<uint32_t>(reg) << 8))};
}

ButtonBinding ButtonBinding::fireKey(uint8_t intervalMs, uint8_t repeats) {
    uint8_t iv = std::clamp<int>(intervalMs, 5, 255);
    uint8_t rp = std::clamp<int>(repeats, 1, 255);
    uint32_t code = 0x60u | (0x01u << 8) | (static_cast<uint32_t>(iv) << 16) | (static_cast<uint32_t>(rp) << 24);
    return {code};
}

ButtonBinding ButtonBinding::keyCombo(uint8_t hidModifiers, uint8_t hidKey) {
    uint32_t code = 0x21u | (static_cast<uint32_t>(hidModifiers) << 8) | (static_cast<uint32_t>(hidKey) << 16);
    return {code};
}

ButtonBinding ButtonBinding::media(uint32_t consumerMask24) {
    uint32_t code = 0x22u | ((consumerMask24 & 0xFFFFFFu) << 8);
    return {code};
}

ButtonBinding ButtonBinding::macro(uint8_t macroSlot1Based, uint8_t loopMode) {
    uint8_t lf = 0x01;
    if (loopMode == 1) lf = 0x02;
    else if (loopMode == 2) lf = 0x04;
    uint8_t id = std::clamp<int>(macroSlot1Based, 1, MAX_MACROS);
    uint32_t code = 0x60u | (static_cast<uint32_t>(lf) << 16) | (static_cast<uint32_t>(id) << 24);
    return {code};
}

QString ButtonBinding::displayName(const QStringList& macroNames) const {
    switch (rawCode) {
        case 0x00000111: return QStringLiteral("Ліва кнопка миші");
        case 0x00000211: return QStringLiteral("Права кнопка миші");
        case 0x00000411: return QStringLiteral("Середня кнопка (коліщатко)");
        case 0x00000811: return QStringLiteral("Назад");
        case 0x00001011: return QStringLiteral("Вперед");
        case 0x02320131: return QStringLiteral("Подвійне натискання");
        case 0x03320131: return QStringLiteral("Потрійне натискання");
        case 0x00000112: return QStringLiteral("Прокрутка вгору");
        case 0x0000FF12: return QStringLiteral("Прокрутка вниз");
        case 0x0000FF13: return QStringLiteral("Прокрутка вліво");
        case 0x00000113: return QStringLiteral("Прокрутка вправо");
        case 0x00000041: return QStringLiteral("Цикл DPI");
        case 0x00000141: return QStringLiteral("DPI +");
        case 0x00000241: return QStringLiteral("DPI −");
        case 0x00000450:
        case 0x00010450:
        case 0x00020450: return QStringLiteral("Змінити ефект підсвічування");
        case 0x00000650:
        case 0x00000250: return QStringLiteral("Підсвічування УВІМК/ВИМК");
        case 0x00000750: return QStringLiteral("Змінити частоту опитування");
        case 0x00000850:
        case 0x00000950: return QStringLiteral("Змінити режим (профіль)");
        case 0x00000150:
        case 0x00000000: return QStringLiteral("Вимкнути");
        default: break;
    }

    uint8_t b0 = rawCode & 0xFFu;
    uint8_t b1 = (rawCode >> 8) & 0xFFu;
    uint8_t b2 = (rawCode >> 16) & 0xFFu;
    uint8_t b3 = (rawCode >> 24) & 0xFFu;

    if (b0 == 0x42) {
        return QStringLiteral("Блокування DPI (%1)").arg(pmw3325RegToDpi(b1));
    }
    if (b0 == 0x21) {
        QStringList parts;
        if (b1 & 0x11) parts << QStringLiteral("Ctrl");
        if (b1 & 0x22) parts << QStringLiteral("Shift");
        if (b1 & 0x44) parts << QStringLiteral("Alt");
        if (b1 & 0x88) parts << QStringLiteral("Super");
        if (b2 != 0) parts << hidUsageToName(b2);
        return parts.isEmpty() ? QStringLiteral("Комбінація клавіш")
                               : QStringLiteral("Клавіша: %1").arg(parts.join(QStringLiteral(" + ")));
    }
    if (b0 == 0x22) {
        uint32_t mask = (rawCode >> 8) & 0xFFFFFFu;
        for (const auto& m : mediaKeyTable()) {
            if (m.mask24 == mask) {
                return QStringLiteral("Медіа: %1").arg(QString::fromUtf8(m.labelUk));
            }
        }
        return QStringLiteral("Мультимедіа");
    }
    if (b0 == 0x60) {
        if (b1 == 0x00) {
            int idx = static_cast<int>(b3) - 1;
            QString mname = (idx >= 0 && idx < macroNames.size() && !macroNames[idx].isEmpty())
                                ? macroNames[idx]
                                : QStringLiteral("#%1").arg(b3);
            return QStringLiteral("Макрос: %1").arg(mname);
        } else {
            return QStringLiteral("Швидкий вогонь (%1×, %2 мс)").arg(b3).arg(b2);
        }
    }
    return QStringLiteral("Код 0x%1").arg(rawCode, 8, 16, QChar('0'));
}

QJsonObject MacroEvent::toJson() const {
    QJsonObject o;
    QString t = QStringLiteral("key_down");
    if (type == Type::KeyUp) t = QStringLiteral("key_up");
    else if (type == Type::MouseDown) t = QStringLiteral("mouse_down");
    else if (type == Type::MouseUp) t = QStringLiteral("mouse_up");
    o[QStringLiteral("type")] = t;
    o[QStringLiteral("code")] = static_cast<int>(code);
    o[QStringLiteral("delay_ms")] = delayMs;
    return o;
}

MacroEvent MacroEvent::fromJson(const QJsonObject& o) {
    MacroEvent ev;
    QString t = o[QStringLiteral("type")].toString();
    if (t == QStringLiteral("key_up")) ev.type = Type::KeyUp;
    else if (t == QStringLiteral("mouse_down")) ev.type = Type::MouseDown;
    else if (t == QStringLiteral("mouse_up")) ev.type = Type::MouseUp;
    else ev.type = Type::KeyDown;
    ev.code = static_cast<uint8_t>(o[QStringLiteral("code")].toInt(4));
    ev.delayMs = std::clamp(o[QStringLiteral("delay_ms")].toInt(20), 1, 4095);
    return ev;
}

std::array<uint8_t, 506> MacroDefinition::encodeHardwarePayload() const {
    std::array<uint8_t, 506> buf{};
    QList<MacroEvent> expanded;
    int cycles = (loopMode == 0) ? std::clamp(repeatCount, 1, 20) : 1;
    for (int c = 0; c < cycles; ++c) {
        for (const auto& ev : events) {
            if (expanded.size() >= 168) break;
            expanded.append(ev);
        }
    }

    int count = std::min<int>(expanded.size(), 168);
    buf[0] = static_cast<uint8_t>((count >> 8) & 0xFF);
    buf[1] = static_cast<uint8_t>(count & 0xFF);

    int offset = 2;
    for (int i = 0; i < count; ++i) {
        const auto& ev = expanded[i];
        int d = std::clamp(ev.delayMs, 1, 4095);
        uint8_t delayHi = static_cast<uint8_t>((d >> 8) & 0x0F);
        uint8_t delayLo = static_cast<uint8_t>(d & 0xFF);
        if (delayLo == 0 && delayHi == 0) delayLo = 1;

        bool isDown = (ev.type == MacroEvent::Type::KeyDown || ev.type == MacroEvent::Type::MouseDown);
        bool isMouse = (ev.type == MacroEvent::Type::MouseDown || ev.type == MacroEvent::Type::MouseUp);
        uint8_t cat = isMouse ? 0x01 : 0x05;

        uint8_t b0 = static_cast<uint8_t>((cat << 4) | delayHi);
        if (isDown) b0 |= 0x80;

        buf[offset + 0] = b0;
        buf[offset + 1] = delayLo;
        buf[offset + 2] = ev.code;
        offset += 3;
    }
    return buf;
}

QJsonObject MacroDefinition::toJson() const {
    QJsonObject o;
    o[QStringLiteral("name")] = name;
    o[QStringLiteral("loop_mode")] = loopMode;
    o[QStringLiteral("repeat_count")] = repeatCount;
    QJsonArray arr;
    for (const auto& ev : events) {
        arr.append(ev.toJson());
    }
    o[QStringLiteral("events")] = arr;
    return o;
}

MacroDefinition MacroDefinition::fromJson(const QJsonObject& o) {
    MacroDefinition m;
    m.name = o[QStringLiteral("name")].toString(QStringLiteral("Макрос"));
    m.loopMode = std::clamp(o[QStringLiteral("loop_mode")].toInt(0), 0, 2);
    m.repeatCount = std::clamp(o[QStringLiteral("repeat_count")].toInt(1), 1, 255);
    const QJsonArray arr = o[QStringLiteral("events")].toArray();
    for (const auto& v : arr) {
        m.events.append(MacroEvent::fromJson(v.toObject()));
    }
    return m;
}

ProfileConfig ProfileConfig::factoryDefault(int index) {
    ProfileConfig p;
    p.name = QStringLiteral("Профіль %1").arg(index + 1);
    p.pollingRateHz = 500; // DR=0x500 у Cfg.ini
    p.xyIndependent = false;
    p.activeDpiStage = 1;  // DEFLEVEL=1 (1200 DPI)
    p.lodLevel = 1;

    const std::array<int, MAX_DPI_STAGES> defDpis = {800, 1200, 1600, 3200, 4000, 7500};
    const std::array<QColor, MAX_DPI_STAGES> defColors = {
        QColor(255, 0, 0),   QColor(255, 255, 0), QColor(0, 255, 0),
        QColor(255, 0, 255), QColor(0, 0, 255),   QColor(0, 255, 255)
    };
    for (int i = 0; i < MAX_DPI_STAGES; ++i) {
        p.dpiStages[i].enabled = true;
        p.dpiStages[i].dpiX = defDpis[i];
        p.dpiStages[i].dpiY = defDpis[i];
        p.dpiStages[i].color = defColors[i];
    }

    p.led = LedSettings{};
    p.led.effect = LedEffect::ColorStream; // LEDParam=0 -> Кольоровий потік
    p.led.speed = 2;
    p.led.brightness = 4;
    p.led.direction = 0;

    // K1..K7 із Cfg.ini
    p.buttons[0] = ButtonBinding::leftClick();
    p.buttons[1] = ButtonBinding::rightClick();
    p.buttons[2] = ButtonBinding::middleClick();
    p.buttons[3] = ButtonBinding::dpiLoop();
    p.buttons[4] = ButtonBinding::forward();
    p.buttons[5] = ButtonBinding::back();
    p.buttons[6] = ButtonBinding::ledSwitch();

    p.encodeToRaw();
    return p;
}

void ProfileConfig::decodeFromRaw() {
    if (hasRawProfile) {
        const auto& r = rawProfile;
        xyIndependent = (r[0x02] & 0x80) != 0;
        switch (r[0x02] & 0x0F) {
            case 1: pollingRateHz = 125; break;
            case 2: pollingRateHz = 250; break;
            case 3: pollingRateHz = 500; break;
            case 4: pollingRateHz = 1000; break;
            default: pollingRateHz = 500; break;
        }

        uint8_t disMask = r[0x04];
        int activeOrd1Based = (r[0x03] >> 4) & 0x0F;
        int ordCount = 0;
        int resolvedStage = 0;

        for (int i = 0; i < MAX_DPI_STAGES; ++i) {
            bool dis = (disMask & (1u << i)) != 0;
            dpiStages[i].enabled = !dis;
            if (!dis) {
                ++ordCount;
                if (ordCount == activeOrd1Based) {
                    resolvedStage = i;
                }
            }
            if (xyIndependent) {
                dpiStages[i].dpiX = pmw3325RegToDpi(r[0x05 + i * 2]);
                dpiStages[i].dpiY = pmw3325RegToDpi(r[0x05 + i * 2 + 1]);
            } else {
                int d = pmw3325RegToDpi(r[0x05 + i]);
                dpiStages[i].dpiX = d;
                dpiStages[i].dpiY = d;
            }
            dpiStages[i].color = QColor(r[0x15 + i * 3 + 0],
                                        r[0x15 + i * 3 + 1],
                                        r[0x15 + i * 3 + 2]);
        }
        // Захист на випадок, якщо у непрошитому слоті всі біти вимкнені
        bool anyEnabled = false;
        for (const auto& s : dpiStages) anyEnabled |= s.enabled;
        if (!anyEnabled) dpiStages[0].enabled = true;
        activeDpiStage = std::clamp(resolvedStage, 0, MAX_DPI_STAGES - 1);

        // LED розбір (MsFw = 0x003)
        uint8_t hwLed = r[0x2D];
        if (hwLed <= 9) {
            led.effect = static_cast<LedEffect>(hwLed);
        } else {
            led.effect = LedEffect::ColorStream;
        }

        auto unpackBriSpd = [&](uint8_t val, int& briOut, int& spdOut) {
            briOut = std::clamp<int>((val >> 4) & 0x0F, 0, 4);
            spdOut = std::clamp<int>(val & 0x0F, 0, 3);
        };

        const int offMode7     = m201LedLayout ? 0x66 : 0x6C;
        const int offMode7Cols = m201LedLayout ? 0x67 : 0x6D;
        const int offMode8     = m201LedLayout ? 0x6D : 0x73;
        const int offMode9     = m201LedLayout ? 0x6E : 0x74;

        // Читаємо параметри активного режиму для повзунків
        switch (led.effect) {
            case LedEffect::ColorStream:
                unpackBriSpd(r[0x2E], led.brightness, led.speed);
                led.direction = (r[0x2F] != 0) ? 1 : 0;
                break;
            case LedEffect::Steady:
                led.brightness = std::clamp<int>((r[0x30] >> 4) & 0x0F, 0, 4);
                break;
            case LedEffect::Breathing:
                unpackBriSpd(r[0x34], led.brightness, led.speed);
                break;
            case LedEffect::Tail:
                unpackBriSpd(r[0x4B], led.brightness, led.speed);
                break;
            case LedEffect::Neon:
                unpackBriSpd(r[0x4C], led.brightness, led.speed);
                break;
            case LedEffect::ColorfulSteady:
                led.brightness = std::clamp<int>((r[0x4D] >> 4) & 0x0F, 0, 4);
                break;
            case LedEffect::Flicker:
                unpackBriSpd(r[offMode7], led.brightness, led.speed);
                break;
            case LedEffect::StarsTwinkle:
                unpackBriSpd(r[offMode8], led.brightness, led.speed);
                break;
            case LedEffect::Wave:
                unpackBriSpd(r[offMode9], led.brightness, led.speed);
                break;
            case LedEffect::Off:
                break;
        }

        if (r[0x31] != 0 || r[0x32] != 0 || r[0x33] != 0) {
            led.steadyColor = QColor(r[0x31], r[0x32], r[0x33]);
        }
        int bCnt = std::clamp<int>(r[0x35], 1, 7);
        led.breathingColorCount = bCnt;
        for (int i = 0; i < 7; ++i) {
            QColor c(r[0x36 + i * 3], r[0x36 + i * 3 + 1], r[0x36 + i * 3 + 2]);
            if (c.isValid() && (c.red() | c.green() | c.blue()) != 0) {
                led.breathingColors[i] = c;
            }
        }
        for (int i = 0; i < 5; ++i) {
            QColor c(r[0x4E + i * 3], r[0x4E + i * 3 + 1], r[0x4E + i * 3 + 2]);
            if (c.isValid() && (c.red() | c.green() | c.blue()) != 0) {
                led.zoneColors[i] = c;
            }
        }
        for (int i = 0; i < 2; ++i) {
            QColor c(r[offMode7Cols + i * 3], r[offMode7Cols + i * 3 + 1], r[offMode7Cols + i * 3 + 2]);
            if (c.isValid() && (c.red() | c.green() | c.blue()) != 0) {
                led.flickerColors[i] = c;
            }
        }
        lodLevel = std::clamp<int>(r[0x79], 0, 2);
    }

    if (hasRawMatrix) {
        for (int btn = 0; btn < PHYSICAL_BUTTONS; ++btn) {
            int slot = BUTTON_TO_MATRIX_SLOT[btn];
            uint32_t v = static_cast<uint32_t>(rawMatrix[slot * 4 + 0]) |
                         (static_cast<uint32_t>(rawMatrix[slot * 4 + 1]) << 8) |
                         (static_cast<uint32_t>(rawMatrix[slot * 4 + 2]) << 16) |
                         (static_cast<uint32_t>(rawMatrix[slot * 4 + 3]) << 24);
            if (v != 0) {
                buttons[btn].rawCode = v;
            }
        }
    }
}

void ProfileConfig::encodeToRaw() {
    auto& r = rawProfile;
    if (!hasRawProfile) {
        r.fill(0);
        r[0x01] = 0x0B; // PMW3325 sensor code
        r[0x2E] = 0x43;
        r[0x30] = 0x40;
        r[0x31] = 0xFF;
        r[0x34] = 0x42;
        r[0x35] = 0x07;
        for (int i = 0; i < 7; ++i) {
            r[0x36 + i * 3 + 0] = static_cast<uint8_t>(led.breathingColors[i].red());
            r[0x36 + i * 3 + 1] = static_cast<uint8_t>(led.breathingColors[i].green());
            r[0x36 + i * 3 + 2] = static_cast<uint8_t>(led.breathingColors[i].blue());
        }
        r[0x4B] = 0x42;
        r[0x4C] = 0x42;
        r[0x4D] = 0x40;
        for (int i = 0; i < 5; ++i) {
            r[0x4E + i * 3 + 0] = static_cast<uint8_t>(led.zoneColors[i].red());
            r[0x4E + i * 3 + 1] = static_cast<uint8_t>(led.zoneColors[i].green());
            r[0x4E + i * 3 + 2] = static_cast<uint8_t>(led.zoneColors[i].blue());
        }
        r[0x67] = 0xFF;
        r[0x6A] = 0xFF;
        r[0x6D] = 0x42;
        r[0x73] = 0x42;
        r[0x74] = 0x43;
        r[0x75] = 0x02;
        r[0x79] = 0x01;
        hasRawProfile = true;
    }

    r[0x00] = 0x64;
    if ((r[0x01] & 0x3F) == 0) {
        r[0x01] = 0x0B; // PMW3325
    }
    if (m201LedLayout) {
        r[0x72] = 0x00;
    } else {
        r[0x7A] = 0x00;
    }

    uint8_t rateCode = 3;
    if (pollingRateHz <= 125) rateCode = 1;
    else if (pollingRateHz <= 250) rateCode = 2;
    else if (pollingRateHz <= 500) rateCode = 3;
    else rateCode = 4;

    r[0x02] = (r[0x02] & 0x70) | rateCode | (xyIndependent ? 0x80 : 0x00);

    // DPI stages (слоти 6, 7 вимкнені за замовчуванням у DM=6 -> 0xC0)
    uint8_t disMask = 0xC0;
    int enabledTotal = 0;
    for (int i = 0; i < MAX_DPI_STAGES; ++i) {
        if (!dpiStages[i].enabled) {
            disMask |= static_cast<uint8_t>(1u << i);
        } else {
            ++enabledTotal;
        }
    }
    if (enabledTotal == 0) {
        disMask &= ~0x01u;
        enabledTotal = 1;
    }

    // Якщо вибраний рівень вимкнений — ставимо перший увімкнений
    if (activeDpiStage < 0 || activeDpiStage >= MAX_DPI_STAGES || !dpiStages[activeDpiStage].enabled) {
        for (int i = 0; i < MAX_DPI_STAGES; ++i) {
            if (dpiStages[i].enabled) {
                activeDpiStage = i;
                break;
            }
        }
    }

    int activeOrd1Based = 1;
    int seenEnabled = 0;
    for (int i = 0; i < MAX_DPI_STAGES; ++i) {
        if ((disMask & (1u << i)) == 0) {
            ++seenEnabled;
            if (i == activeDpiStage) {
                activeOrd1Based = seenEnabled;
                break;
            }
        }
    }

    r[0x03] = static_cast<uint8_t>(((activeOrd1Based & 0x0F) << 4) | (enabledTotal & 0x0F));
    r[0x04] = disMask;

    std::memset(&r[0x05], 0, 16);
    for (int i = 0; i < MAX_DPI_STAGES; ++i) {
        if (xyIndependent) {
            r[0x05 + i * 2 + 0] = dpiToPmw3325Reg(dpiStages[i].dpiX);
            r[0x05 + i * 2 + 1] = dpiToPmw3325Reg(dpiStages[i].dpiY);
        } else {
            r[0x05 + i] = dpiToPmw3325Reg(dpiStages[i].dpiX);
        }

        auto writeRgb = [&](int off, const QColor& c) {
            if (c.red() == 1 && c.green() == 1 && c.blue() == 1) {
                r[off] = r[off + 1] = r[off + 2] = 0;
            } else {
                r[off + 0] = static_cast<uint8_t>(c.red());
                r[off + 1] = static_cast<uint8_t>(c.green());
                r[off + 2] = static_cast<uint8_t>(c.blue());
            }
        };
        writeRgb(0x15 + i * 3, dpiStages[i].color);
    }

    // LED запис (MsFw = 0x003, CDrv8948 0x417365..0x4178c4)
    r[0x2D] = static_cast<uint8_t>(led.effect);
    uint8_t bri = static_cast<uint8_t>(std::clamp(led.brightness, 0, 4));
    uint8_t spd = static_cast<uint8_t>(std::clamp(led.speed, 0, 3));
    uint8_t packed = static_cast<uint8_t>((bri << 4) | spd);

    switch (led.effect) {
        case LedEffect::Off:
            break;
        case LedEffect::ColorStream:
            r[0x2E] = packed;
            r[0x2F] = (led.direction != 0) ? 1 : 0;
            break;
        case LedEffect::Steady:
            r[0x30] = static_cast<uint8_t>((bri << 4) | (r[0x30] & 0x0F));
            r[0x31] = static_cast<uint8_t>(led.steadyColor.red());
            r[0x32] = static_cast<uint8_t>(led.steadyColor.green());
            r[0x33] = static_cast<uint8_t>(led.steadyColor.blue());
            break;
        case LedEffect::Breathing: {
            r[0x34] = packed;
            int cnt = std::clamp(led.breathingColorCount, 1, 7);
            r[0x35] = static_cast<uint8_t>(cnt);
            std::memset(&r[0x36], 0, 21);
            for (int i = 0; i < cnt; ++i) {
                r[0x36 + i * 3 + 0] = static_cast<uint8_t>(led.breathingColors[i].red());
                r[0x36 + i * 3 + 1] = static_cast<uint8_t>(led.breathingColors[i].green());
                r[0x36 + i * 3 + 2] = static_cast<uint8_t>(led.breathingColors[i].blue());
            }
            break;
        }
        case LedEffect::Tail:
            r[0x4B] = packed;
            break;
        case LedEffect::Neon:
            r[0x4C] = packed;
            break;
        case LedEffect::ColorfulSteady:
            r[0x4D] = static_cast<uint8_t>((bri << 4) | (r[0x4D] & 0x0F));
            std::memset(&r[0x4E], 0, 24);
            for (int i = 0; i < 5; ++i) {
                r[0x4E + i * 3 + 0] = static_cast<uint8_t>(led.zoneColors[i].red());
                r[0x4E + i * 3 + 1] = static_cast<uint8_t>(led.zoneColors[i].green());
                r[0x4E + i * 3 + 2] = static_cast<uint8_t>(led.zoneColors[i].blue());
            }
            break;
        case LedEffect::Flicker: {
            const int off7 = m201LedLayout ? 0x66 : 0x6C;
            const int off7Cols = m201LedLayout ? 0x67 : 0x6D;
            r[off7] = packed;
            for (int i = 0; i < 2; ++i) {
                r[off7Cols + i * 3 + 0] = static_cast<uint8_t>(led.flickerColors[i].red());
                r[off7Cols + i * 3 + 1] = static_cast<uint8_t>(led.flickerColors[i].green());
                r[off7Cols + i * 3 + 2] = static_cast<uint8_t>(led.flickerColors[i].blue());
            }
            break;
        }
        case LedEffect::StarsTwinkle:
            r[m201LedLayout ? 0x6D : 0x73] = packed;
            break;
        case LedEffect::Wave:
            r[m201LedLayout ? 0x6E : 0x74] = packed;
            break;
    }

    r[0x79] = static_cast<uint8_t>(std::clamp(lodLevel, 0, 2));

    // Матриця клавіш (20 × uint32 LE)
    if (!hasRawMatrix) {
        for (int s = 0; s < MATRIX_SLOTS; ++s) {
            rawMatrix[s * 4 + 0] = 0x50;
            rawMatrix[s * 4 + 1] = 0x01;
            rawMatrix[s * 4 + 2] = 0x00;
            rawMatrix[s * 4 + 3] = 0x00;
        }
        hasRawMatrix = true;
    }
    for (int btn = 0; btn < PHYSICAL_BUTTONS; ++btn) {
        int slot = BUTTON_TO_MATRIX_SLOT[btn];
        uint32_t v = buttons[btn].rawCode;
        rawMatrix[slot * 4 + 0] = static_cast<uint8_t>(v & 0xFFu);
        rawMatrix[slot * 4 + 1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
        rawMatrix[slot * 4 + 2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
        rawMatrix[slot * 4 + 3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
    }
}

QJsonObject ProfileConfig::toJson() const {
    QJsonObject o;
    o[QStringLiteral("name")] = name;
    o[QStringLiteral("polling_rate_hz")] = pollingRateHz;
    o[QStringLiteral("xy_independent")] = xyIndependent;
    o[QStringLiteral("active_dpi_stage")] = activeDpiStage;
    o[QStringLiteral("lod_level")] = lodLevel;

    QJsonArray stagesArr;
    for (const auto& s : dpiStages) {
        QJsonObject so;
        so[QStringLiteral("enabled")] = s.enabled;
        so[QStringLiteral("dpi_x")] = s.dpiX;
        so[QStringLiteral("dpi_y")] = s.dpiY;
        so[QStringLiteral("color")] = s.color.name(QColor::HexRgb);
        stagesArr.append(so);
    }
    o[QStringLiteral("dpi_stages")] = stagesArr;

    QJsonObject lo;
    lo[QStringLiteral("effect")] = static_cast<int>(led.effect);
    lo[QStringLiteral("speed")] = led.speed;
    lo[QStringLiteral("brightness")] = led.brightness;
    lo[QStringLiteral("direction")] = led.direction;
    lo[QStringLiteral("steady_color")] = led.steadyColor.name(QColor::HexRgb);
    lo[QStringLiteral("breathing_count")] = led.breathingColorCount;
    QJsonArray bCols, zCols, fCols;
    for (const auto& c : led.breathingColors) bCols.append(c.name(QColor::HexRgb));
    for (const auto& c : led.zoneColors) zCols.append(c.name(QColor::HexRgb));
    for (const auto& c : led.flickerColors) fCols.append(c.name(QColor::HexRgb));
    lo[QStringLiteral("breathing_colors")] = bCols;
    lo[QStringLiteral("zone_colors")] = zCols;
    lo[QStringLiteral("flicker_colors")] = fCols;
    o[QStringLiteral("led")] = lo;

    QJsonArray btnsArr;
    for (const auto& b : buttons) {
        btnsArr.append(QStringLiteral("0x%1").arg(b.rawCode, 8, 16, QChar('0')));
    }
    o[QStringLiteral("buttons")] = btnsArr;
    return o;
}

ProfileConfig ProfileConfig::fromJson(const QJsonObject& o) {
    ProfileConfig p = ProfileConfig::factoryDefault(0);
    p.name = o[QStringLiteral("name")].toString(p.name);
    p.pollingRateHz = o[QStringLiteral("polling_rate_hz")].toInt(500);
    p.xyIndependent = o[QStringLiteral("xy_independent")].toBool(false);
    p.activeDpiStage = std::clamp(o[QStringLiteral("active_dpi_stage")].toInt(1), 0, MAX_DPI_STAGES - 1);
    p.lodLevel = std::clamp(o[QStringLiteral("lod_level")].toInt(1), 0, 2);

    const QJsonArray stagesArr = o[QStringLiteral("dpi_stages")].toArray();
    for (int i = 0; i < std::min<int>(stagesArr.size(), MAX_DPI_STAGES); ++i) {
        QJsonObject so = stagesArr[i].toObject();
        p.dpiStages[i].enabled = so[QStringLiteral("enabled")].toBool(true);
        p.dpiStages[i].dpiX = snapToPmw3325Dpi(so[QStringLiteral("dpi_x")].toInt(800));
        p.dpiStages[i].dpiY = snapToPmw3325Dpi(so[QStringLiteral("dpi_y")].toInt(p.dpiStages[i].dpiX));
        QColor c(so[QStringLiteral("color")].toString());
        if (c.isValid()) p.dpiStages[i].color = c;
    }

    if (o.contains(QStringLiteral("led"))) {
        QJsonObject lo = o[QStringLiteral("led")].toObject();
        int eff = std::clamp(lo[QStringLiteral("effect")].toInt(1), 0, 9);
        p.led.effect = static_cast<LedEffect>(eff);
        p.led.speed = std::clamp(lo[QStringLiteral("speed")].toInt(2), 0, 3);
        p.led.brightness = std::clamp(lo[QStringLiteral("brightness")].toInt(4), 0, 4);
        p.led.direction = std::clamp(lo[QStringLiteral("direction")].toInt(0), 0, 1);
        QColor sc(lo[QStringLiteral("steady_color")].toString());
        if (sc.isValid()) p.led.steadyColor = sc;
        p.led.breathingColorCount = std::clamp(lo[QStringLiteral("breathing_count")].toInt(7), 1, 7);

        const QJsonArray bCols = lo[QStringLiteral("breathing_colors")].toArray();
        for (int i = 0; i < std::min<int>(bCols.size(), 7); ++i) {
            QColor c(bCols[i].toString());
            if (c.isValid()) p.led.breathingColors[i] = c;
        }
        const QJsonArray zCols = lo[QStringLiteral("zone_colors")].toArray();
        for (int i = 0; i < std::min<int>(zCols.size(), 5); ++i) {
            QColor c(zCols[i].toString());
            if (c.isValid()) p.led.zoneColors[i] = c;
        }
        const QJsonArray fCols = lo[QStringLiteral("flicker_colors")].toArray();
        for (int i = 0; i < std::min<int>(fCols.size(), 2); ++i) {
            QColor c(fCols[i].toString());
            if (c.isValid()) p.led.flickerColors[i] = c;
        }
    }

    const QJsonArray btnsArr = o[QStringLiteral("buttons")].toArray();
    for (int i = 0; i < std::min<int>(btnsArr.size(), PHYSICAL_BUTTONS); ++i) {
        bool ok = false;
        uint32_t v = btnsArr[i].toString().toUInt(&ok, 0);
        if (ok && v != 0) p.buttons[i].rawCode = v;
    }

    p.encodeToRaw();
    return p;
}

HidDeviceBackend::~HidDeviceBackend() {
    closeNotificationMonitor();
}

static bool hasVendorControlDescriptor(const QByteArray& desc) {
    // Шукаємо Usage Page 0xFF00 (06 00 ff) та Feature Report ID 0x04 (85 04) і 0x05 (85 05)
    const QByteArray vendorPage("\x06\x00\xff", 3);
    const QByteArray rep4("\x85\x04", 2);
    const QByteArray rep5("\x85\x05", 2);
    return desc.contains(vendorPage) && desc.contains(rep4) && desc.contains(rep5);
}

DeviceInfo HidDeviceBackend::probeDevice() {
    DeviceInfo info;
    QDir sysDir(QStringLiteral("/sys/class/hidraw"));
    const QStringList entries = sysDir.entryList(QStringList{QStringLiteral("hidraw*")}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);

    const std::array<uint16_t, 3> supportedPids = {0x0029, 0x1007, 0x0028};

    for (const QString& entry : entries) {
        QString basePath = QStringLiteral("/sys/class/hidraw/%1/device").arg(entry);
        QFile ueventFile(basePath + QStringLiteral("/uevent"));
        if (!ueventFile.open(QIODevice::ReadOnly)) continue;

        const QString uevent = QString::fromUtf8(ueventFile.readAll());
        uint16_t vid = 0, pid = 0;
        QString hidName;
        for (const QString& line : uevent.split('\n')) {
            if (line.startsWith(QStringLiteral("HID_ID="))) {
                const QStringList parts = line.mid(7).split(':');
                if (parts.size() == 3) {
                    vid = parts[1].toUShort(nullptr, 16);
                    pid = parts[2].toUShort(nullptr, 16);
                }
            } else if (line.startsWith(QStringLiteral("HID_NAME="))) {
                hidName = line.mid(9).trimmed();
            }
        }

        if (vid != VENDOR_ID) continue;
        if (std::find(supportedPids.begin(), supportedPids.end(), pid) == supportedPids.end()) continue;

        QFile descFile(basePath + QStringLiteral("/report_descriptor"));
        if (!descFile.open(QIODevice::ReadOnly)) continue;
        if (!hasVendorControlDescriptor(descFile.readAll())) continue;

        QString devNode = QStringLiteral("/dev/%1").arg(entry);
        info.hidrawPath = devNode;
        info.vid = vid;
        info.pid = pid;
        info.productName = hidName.isEmpty() ? QStringLiteral("2E GAMING HYPER SPEED MOUSE LITE") : hidName;

        int fd = ::open(devNode.toLocal8Bit().constData(), O_RDWR);
        if (fd < 0) {
            if (errno == EACCES || errno == EPERM) {
                info.permissionDenied = true;
            }
            return info;
        }
        ::close(fd);
        info.connected = true;
        return info;
    }

    return info;
}

bool HidDeviceBackend::sendCmd(int fd, const std::array<uint8_t, 5>& cmd) {
    std::array<uint8_t, 6> buf{};
    buf[0] = 0x05;
    std::memcpy(&buf[1], cmd.data(), 5);
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (::ioctl(fd, HIDIOCSFEATURE(6), buf.data()) >= 0) {
            ::usleep(35000);
            return true;
        }
        ::usleep(80000);
    }
    return false;
}

bool HidDeviceBackend::getCmd(int fd, std::array<uint8_t, 5>& out) {
    for (int attempt = 0; attempt < 3; ++attempt) {
        std::array<uint8_t, 6> buf{};
        buf[0] = 0x05;
        if (::ioctl(fd, HIDIOCGFEATURE(6), buf.data()) >= 0) {
            std::memcpy(out.data(), &buf[1], 5);
            return true;
        }
        ::usleep(80000);
    }
    return false;
}

bool HidDeviceBackend::sendData(int fd, const std::array<uint8_t, 514>& payload) {
    std::array<uint8_t, 520> buf{};
    buf[0] = 0x04;
    std::memcpy(&buf[1], payload.data(), 514);
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (::ioctl(fd, HIDIOCSFEATURE(520), buf.data()) >= 0) {
            ::usleep(45000);
            return true;
        }
        ::usleep(120000);
    }
    return false;
}

bool HidDeviceBackend::getData(int fd, std::array<uint8_t, 500>& out) {
    for (int attempt = 0; attempt < 3; ++attempt) {
        std::array<uint8_t, 520> buf{};
        buf[0] = 0x04;
        if (::ioctl(fd, HIDIOCGFEATURE(520), buf.data()) >= 0) {
            std::memcpy(out.data(), &buf[8], 500);
            return true;
        }
        if (errno == EPIPE) {
            // Пристрій повернув STALL (наприклад, профіль 3 не підтримується прошивкою V127)
            return false;
        }
        ::usleep(100000);
    }
    return false;
}

bool HidDeviceBackend::readAllFromMouse(DeviceInfo& info, std::vector<ProfileConfig>& profiles, QString& errorOut) {
    info = probeDevice();
    if (info.permissionDenied) {
        errorOut = QStringLiteral("Немає прав доступу до %1. Запустіть ./install.sh --udev або перевірте правила udev.").arg(info.hidrawPath);
        return false;
    }
    if (!info.connected) {
        errorOut = QStringLiteral("Мишу 2E Gaming HyperSpeed Lite не знайдено.");
        return false;
    }

    int fd = ::open(info.hidrawPath.toLocal8Bit().constData(), O_RDWR);
    if (fd < 0) {
        errorOut = QStringLiteral("Не вдалося відкрити %1: %2").arg(info.hidrawPath, QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }

    // 1. GetPsd
    std::array<uint8_t, 5> cmdOut{};
    if (sendCmd(fd, {0x01, 0, 0, 0, 0}) && getCmd(fd, cmdOut)) {
        QByteArray psdBytes(reinterpret_cast<const char*>(&cmdOut[1]), 4);
        info.firmwarePsd = QString::fromLatin1(psdBytes).trimmed();
    }

    // 2. GetMode
    int activeMode1Based = 1;
    if (sendCmd(fd, {0x02, 0, 0, 0, 0}) && getCmd(fd, cmdOut)) {
        if (cmdOut[1] >= 1 && cmdOut[1] <= 3) {
            activeMode1Based = cmdOut[1];
        }
    }

    // 3. Читаємо профілі 1..3 (автовизначення 2 або 3 апаратних профілів)
    std::vector<ProfileConfig> loaded;
    const std::array<uint8_t, 3> profCmds = {0x11, 0x21, 0x31};
    const std::array<uint8_t, 3> matCmds  = {0x12, 0x22, 0x32};

    for (int idx = 0; idx < 3; ++idx) {
        std::array<uint8_t, 500> block{};
        if (!sendCmd(fd, {profCmds[idx], 0, 0, 0, 0}) || !getData(fd, block)) {
            break;
        }
        ProfileConfig p = ProfileConfig::factoryDefault(idx);
        p.m201LedLayout = (info.pid == 0x1007 || info.firmwarePsd == QStringLiteral("M201"));
        std::memcpy(p.rawProfile.data(), block.data(), RAW_PROFILE_SIZE);
        p.hasRawProfile = true;

        ::usleep(30000);
        if (sendCmd(fd, {matCmds[idx], 0, 0, 0, 0}) && getData(fd, block)) {
            std::memcpy(p.rawMatrix.data(), block.data(), RAW_MATRIX_SIZE);
            p.hasRawMatrix = true;
        }

        // Якщо другий апаратний слот ще не був ініціалізований у пам'яті миші (raw[0] == 0x00),
        // використовуємо акуратні дефолти для неініціалізованих полів, зберігаючи DPI з прошивки
        p.decodeFromRaw();
        loaded.push_back(p);
        ::usleep(30000);
    }

    ::close(fd);

    if (loaded.empty()) {
        errorOut = QStringLiteral("Помилка читання профілів із пристрою.");
        return false;
    }

    info.hardwareProfileCount = static_cast<int>(loaded.size());
    info.activeHardwareProfile = std::clamp(activeMode1Based - 1, 0, info.hardwareProfileCount - 1);
    profiles = std::move(loaded);
    return true;
}

bool HidDeviceBackend::applyProfileToMouse(const DeviceInfo& info, int profileIndex, ProfileConfig& profile,
                                           const QList<MacroDefinition>& macros, bool switchActiveMode, QString& errorOut) {
    if (!info.connected || info.hidrawPath.isEmpty()) {
        errorOut = QStringLiteral("Пристрій не підключено.");
        return false;
    }
    if (profileIndex < 0 || profileIndex >= info.hardwareProfileCount) {
        errorOut = QStringLiteral("Некоректний номер апаратного профілю.");
        return false;
    }

    // Перевірка безпеки: принаймні одна кнопка має залишатися Лівою кнопкою миші
    bool hasLeft = false;
    for (const auto& b : profile.buttons) {
        if (b.isLeftClick()) {
            hasLeft = true;
            break;
        }
    }
    if (!hasLeft) {
        errorOut = QStringLiteral("Принаймні одна кнопка повинна бути налаштована як «Ліва кнопка миші»!");
        return false;
    }

    int fd = ::open(info.hidrawPath.toLocal8Bit().constData(), O_RDWR);
    if (fd < 0) {
        errorOut = QStringLiteral("Не вдалося відкрити %1: %2").arg(info.hidrawPath, QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }

    const std::array<uint8_t, 3> profCmds = {0x11, 0x21, 0x31};
    const std::array<uint8_t, 3> matCmds  = {0x12, 0x22, 0x32};

    // Спочатку оновлюємо сирий буфер із миші (як робить OemDrv.exe General(Load) -> General(Save)),
    // щоб не затерти службові байти прошивки
    std::array<uint8_t, 500> liveBlock{};
    if (sendCmd(fd, {profCmds[profileIndex], 0, 0, 0, 0}) && getData(fd, liveBlock)) {
        std::memcpy(profile.rawProfile.data(), liveBlock.data(), RAW_PROFILE_SIZE);
        profile.hasRawProfile = true;
    }

    profile.m201LedLayout = (info.pid == 0x1007 || info.firmwarePsd == QStringLiteral("M201"));
    profile.encodeToRaw();

    // 1. Якщо якісь кнопки призначені на макроси — записуємо відповідні слоти макросів (0x30)
    for (const auto& b : profile.buttons) {
        if ((b.rawCode & 0xFFu) == 0x60 && ((b.rawCode >> 8) & 0xFFu) == 0x00) {
            int macroId1Based = static_cast<int>((b.rawCode >> 24) & 0xFFu);
            if (macroId1Based >= 1 && macroId1Based <= macros.size() && macroId1Based <= MAX_MACROS) {
                std::array<uint8_t, 514> macBuf{};
                macBuf[0] = 0x30;
                macBuf[1] = 0x02;
                macBuf[2] = 0x00;
                macBuf[7] = static_cast<uint8_t>(macroId1Based);
                auto encoded = macros[macroId1Based - 1].encodeHardwarePayload();
                std::memcpy(&macBuf[8], encoded.data(), encoded.size());
                if (!sendData(fd, macBuf)) {
                    ::close(fd);
                    errorOut = QStringLiteral("Помилка запису макроса #%1 у пам'ять миші.").arg(macroId1Based);
                    return false;
                }
            }
        }
    }

    // 2. Запис матриці кнопок (SetMatrix: 0x12 / 0x22 / 0x32, len = 0x50)
    {
        std::array<uint8_t, 514> matPayload{};
        matPayload[0] = matCmds[profileIndex];
        matPayload[1] = 0x00;
        matPayload[2] = 0x50;
        std::memcpy(&matPayload[7], profile.rawMatrix.data(), RAW_MATRIX_SIZE);
        if (!sendData(fd, matPayload)) {
            ::close(fd);
            errorOut = QStringLiteral("Помилка запису матриці кнопок у мишу.");
            return false;
        }
    }

    // 3. Запис загальних параметрів профілю (SetProfile: 0x11 / 0x21 / 0x31, byte[2] = 0x7B)
    {
        std::array<uint8_t, 514> profPayload{};
        profPayload[0] = profCmds[profileIndex];
        profPayload[1] = 0x00;
        profPayload[2] = 0x7B;
        std::memcpy(&profPayload[7], profile.rawProfile.data(), RAW_PROFILE_SIZE);
        if (!sendData(fd, profPayload)) {
            ::close(fd);
            errorOut = QStringLiteral("Помилка запису параметрів профілю у мишу.");
            return false;
        }
    }

    // 4. Активація профілю (SetMode: 0x02, profileIndex + 1)
    if (switchActiveMode) {
        if (!sendCmd(fd, {0x02, static_cast<uint8_t>(profileIndex + 1), 0, 0, 0})) {
            ::close(fd);
            errorOut = QStringLiteral("Помилка перемикання активного режиму миші.");
            return false;
        }
    }

    ::close(fd);
    return true;
}

bool HidDeviceBackend::switchActiveModeOnly(const DeviceInfo& info, int profileIndex, QString& errorOut) {
    if (!info.connected || info.hidrawPath.isEmpty()) {
        errorOut = QStringLiteral("Пристрій не підключено.");
        return false;
    }
    int fd = ::open(info.hidrawPath.toLocal8Bit().constData(), O_RDWR);
    if (fd < 0) {
        errorOut = QStringLiteral("Не вдалося відкрити %1: %2").arg(info.hidrawPath, QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }
    bool ok = sendCmd(fd, {0x02, static_cast<uint8_t>(profileIndex + 1), 0, 0, 0});
    ::close(fd);
    if (!ok) {
        errorOut = QStringLiteral("Не вдалося перемкнути профіль миші.");
    }
    return ok;
}

bool HidDeviceBackend::openNotificationMonitor(const QString& hidrawPath) {
    closeNotificationMonitor();
    if (hidrawPath.isEmpty()) return false;
    m_notifyFd = ::open(hidrawPath.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK);
    return m_notifyFd >= 0;
}

void HidDeviceBackend::closeNotificationMonitor() {
    if (m_notifyFd >= 0) {
        ::close(m_notifyFd);
        m_notifyFd = -1;
    }
}

bool HidDeviceBackend::pollNotification(int& newDpiStageOrdinalOut, int& newModeOut) {
    if (m_notifyFd < 0) return false;
    bool gotReport7 = false;
    newDpiStageOrdinalOut = -1;
    newModeOut = -1;

    uint8_t buf[16]{};
    ssize_t n = 0;
    while ((n = ::read(m_notifyFd, buf, sizeof(buf))) > 0) {
        if (buf[0] == 0x07 && n >= 6) {
            gotReport7 = true;
            // У прошивках SinoWealth CDrv8948 Report 0x07 передає оновлення рівня DPI або режиму
            if (buf[1] == 0x01 || buf[2] > 0) {
                newDpiStageOrdinalOut = buf[2];
            }
        }
    }
    return gotReport7;
}

} // namespace TwoE
