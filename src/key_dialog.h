#pragma once

#include "protocol.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>

namespace TwoE {

class KeyCaptureButton : public QPushButton {
    Q_OBJECT
public:
    explicit KeyCaptureButton(QWidget* parent = nullptr);

    uint8_t hidUsage() const { return m_hidUsage; }
    void setHidUsage(uint8_t usage);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    void updateLabel();
    bool m_capturing = false;
    uint8_t m_hidUsage = 0x04; // 'A'
};

class KeyAssignDialog : public QDialog {
    Q_OBJECT
public:
    KeyAssignDialog(int buttonNumber1Based,
                    const ButtonBinding& current,
                    const QList<MacroDefinition>& macros,
                    QWidget* parent = nullptr);

    ButtonBinding selectedBinding() const { return m_result; }

private:
    void populateFromCurrent(const ButtonBinding& b);
    ButtonBinding buildBinding() const;

    QComboBox* m_categoryCombo = nullptr;
    QStackedWidget* m_stack = nullptr;

    // 0: Стандартні кнопки миші
    QComboBox* m_mouseFuncCombo = nullptr;

    // 1: Кнопка запуску (Швидкий вогонь / Fire key)
    QSpinBox* m_fireIntervalSpin = nullptr;
    QSpinBox* m_fireRepeatsSpin = nullptr;

    // 2: Керування DPI
    QComboBox* m_dpiFuncCombo = nullptr;
    QComboBox* m_sniperDpiCombo = nullptr;

    // 3: Комбінація клавіш клавіатури
    QCheckBox* m_modCtrl = nullptr;
    QCheckBox* m_modShift = nullptr;
    QCheckBox* m_modAlt = nullptr;
    QCheckBox* m_modSuper = nullptr;
    KeyCaptureButton* m_keyCaptureBtn = nullptr;

    // 4: Мультимедіа
    QComboBox* m_mediaCombo = nullptr;

    // 5: Макрос
    QComboBox* m_macroCombo = nullptr;
    QComboBox* m_macroLoopCombo = nullptr;

    // 6: Підсвічування / Профіль / Частота
    QComboBox* m_deviceFuncCombo = nullptr;

    ButtonBinding m_result;
};

} // namespace TwoE
