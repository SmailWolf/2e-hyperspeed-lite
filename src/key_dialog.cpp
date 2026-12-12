#include "key_dialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>

namespace TwoE {

KeyCaptureButton::KeyCaptureButton(QWidget* parent)
    : QPushButton(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setMinimumHeight(36);
    updateLabel();
    connect(this, &QPushButton::clicked, this, [this]() {
        m_capturing = true;
        setText(QStringLiteral("Натисніть клавішу на клавіатурі..."));
        setFocus();
    });
}

void KeyCaptureButton::setHidUsage(uint8_t usage) {
    m_hidUsage = usage;
    m_capturing = false;
    updateLabel();
}

void KeyCaptureButton::keyPressEvent(QKeyEvent* event) {
    if (!m_capturing) {
        QPushButton::keyPressEvent(event);
        return;
    }
    uint8_t u = qtKeyToHidUsage(event->key());
    if (u != 0 && u < 0xE0) {
        m_hidUsage = u;
        m_capturing = false;
        updateLabel();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape) {
        m_capturing = false;
        updateLabel();
        event->accept();
        return;
    }
}

void KeyCaptureButton::focusOutEvent(QFocusEvent* event) {
    if (m_capturing) {
        m_capturing = false;
        updateLabel();
    }
    QPushButton::focusOutEvent(event);
}

void KeyCaptureButton::updateLabel() {
    setText(QStringLiteral("Обрана клавіша: %1 (клікніть для зміни)").arg(hidUsageToName(m_hidUsage)));
}

KeyAssignDialog::KeyAssignDialog(int buttonNumber1Based,
                                 const ButtonBinding& current,
                                 const QList<MacroDefinition>& macros,
                                 QWidget* parent)
    : QDialog(parent), m_result(current) {
    setWindowTitle(QStringLiteral("Призначення кнопки #%1").arg(buttonNumber1Based));
    setMinimumWidth(460);

    auto* root = new QVBoxLayout(this);
    root->setSpacing(14);
    root->setContentsMargins(18, 18, 18, 18);

    auto* titleLbl = new QLabel(QStringLiteral("Оберіть функцію для кнопки <b>#%1</b>:").arg(buttonNumber1Based));
    root->addWidget(titleLbl);

    m_categoryCombo = new QComboBox();
    m_categoryCombo->addItem(QStringLiteral("Кнопки миші та прокрутка"));
    m_categoryCombo->addItem(QStringLiteral("Швидкий вогонь (Кнопка запуску)"));
    m_categoryCombo->addItem(QStringLiteral("Керування DPI / Снайпер"));
    m_categoryCombo->addItem(QStringLiteral("Комбінація клавіш клавіатури"));
    m_categoryCombo->addItem(QStringLiteral("Мультимедіа та система"));
    m_categoryCombo->addItem(QStringLiteral("Макрос"));
    m_categoryCombo->addItem(QStringLiteral("Підсвічування / Частота / Режим"));
    m_categoryCombo->addItem(QStringLiteral("Вимкнути кнопку"));
    root->addWidget(m_categoryCombo);

    m_stack = new QStackedWidget();

    // Сторінка 0: Кнопки миші
    {
        auto* page = new QWidget();
        auto* form = new QFormLayout(page);
        m_mouseFuncCombo = new QComboBox();
        m_mouseFuncCombo->addItem(QStringLiteral("Ліва кнопка миші"), 0x00000111u);
        m_mouseFuncCombo->addItem(QStringLiteral("Права кнопка миші"), 0x00000211u);
        m_mouseFuncCombo->addItem(QStringLiteral("Середня кнопка (коліщатко)"), 0x00000411u);
        m_mouseFuncCombo->addItem(QStringLiteral("Вперед (бокова)"), 0x00001011u);
        m_mouseFuncCombo->addItem(QStringLiteral("Назад (бокова)"), 0x00000811u);
        m_mouseFuncCombo->addItem(QStringLiteral("Подвійне натискання"), 0x02320131u);
        m_mouseFuncCombo->addItem(QStringLiteral("Потрійне натискання"), 0x03320131u);
        m_mouseFuncCombo->addItem(QStringLiteral("Прокрутка вгору"), 0x00000112u);
        m_mouseFuncCombo->addItem(QStringLiteral("Прокрутка вниз"), 0x0000FF12u);
        m_mouseFuncCombo->addItem(QStringLiteral("Прокрутка вліво"), 0x0000FF13u);
        m_mouseFuncCombo->addItem(QStringLiteral("Прокрутка вправо"), 0x00000113u);
        form->addRow(QStringLiteral("Дія:"), m_mouseFuncCombo);
        m_stack->addWidget(page);
    }

    // Сторінка 1: Швидкий вогонь
    {
        auto* page = new QWidget();
        auto* form = new QFormLayout(page);
        m_fireIntervalSpin = new QSpinBox();
        m_fireIntervalSpin->setRange(5, 255);
        m_fireIntervalSpin->setValue(25);
        m_fireIntervalSpin->setSuffix(QStringLiteral(" мс"));

        m_fireRepeatsSpin = new QSpinBox();
        m_fireRepeatsSpin->setRange(1, 255);
        m_fireRepeatsSpin->setValue(3);

        auto* note = new QLabel(QStringLiteral("Примітка: що менше значення інтервалу, то вища швидкість серії кліків."));
        note->setWordWrap(true);
        note->setStyleSheet(QStringLiteral("color: #9aa0ac; font-size: 12px;"));

        form->addRow(QStringLiteral("Інтервал (5–255 мс):"), m_fireIntervalSpin);
        form->addRow(QStringLiteral("Кількість пострілів (1–255):"), m_fireRepeatsSpin);
        form->addRow(note);
        m_stack->addWidget(page);
    }

    // Сторінка 2: DPI
    {
        auto* page = new QWidget();
        auto* form = new QFormLayout(page);
        m_dpiFuncCombo = new QComboBox();
        m_dpiFuncCombo->addItem(QStringLiteral("Цикл DPI"), 0x00000041u);
        m_dpiFuncCombo->addItem(QStringLiteral("DPI +"), 0x00000141u);
        m_dpiFuncCombo->addItem(QStringLiteral("DPI −"), 0x00000241u);
        m_dpiFuncCombo->addItem(QStringLiteral("Блокування DPI (Снайпер при утриманні)"), 0x00000042u);

        m_sniperDpiCombo = new QComboBox();
        for (int d : pmw3325DpiSteps()) {
            m_sniperDpiCombo->addItem(QStringLiteral("%1 DPI").arg(d), d);
        }
        m_sniperDpiCombo->setCurrentIndex(2); // 400 DPI за замовчуванням

        connect(m_dpiFuncCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
            m_sniperDpiCombo->setEnabled(idx == 3);
        });
        m_sniperDpiCombo->setEnabled(false);

        form->addRow(QStringLiteral("Режим DPI:"), m_dpiFuncCombo);
        form->addRow(QStringLiteral("Значення Снайпер DPI:"), m_sniperDpiCombo);
        m_stack->addWidget(page);
    }

    // Сторінка 3: Комбінація клавіш
    {
        auto* page = new QWidget();
        auto* vbox = new QVBoxLayout(page);
        auto* modRow = new QHBoxLayout();
        m_modCtrl  = new QCheckBox(QStringLiteral("Ctrl"));
        m_modShift = new QCheckBox(QStringLiteral("Shift"));
        m_modAlt   = new QCheckBox(QStringLiteral("Alt"));
        m_modSuper = new QCheckBox(QStringLiteral("Super / Win"));
        modRow->addWidget(m_modCtrl);
        modRow->addWidget(m_modShift);
        modRow->addWidget(m_modAlt);
        modRow->addWidget(m_modSuper);
        vbox->addLayout(modRow);

        m_keyCaptureBtn = new KeyCaptureButton();
        vbox->addWidget(m_keyCaptureBtn);
        vbox->addStretch();
        m_stack->addWidget(page);
    }

    // Сторінка 4: Мультимедіа
    {
        auto* page = new QWidget();
        auto* form = new QFormLayout(page);
        m_mediaCombo = new QComboBox();
        for (const auto& m : mediaKeyTable()) {
            m_mediaCombo->addItem(QString::fromUtf8(m.labelUk), m.mask24);
        }
        form->addRow(QStringLiteral("Функція мультимедіа:"), m_mediaCombo);
        m_stack->addWidget(page);
    }

    // Сторінка 5: Макрос
    {
        auto* page = new QWidget();
        auto* form = new QFormLayout(page);
        m_macroCombo = new QComboBox();
        for (int i = 0; i < macros.size() && i < MAX_MACROS; ++i) {
            m_macroCombo->addItem(QStringLiteral("#%1 — %2 (%3 подій)")
                                      .arg(i + 1)
                                      .arg(macros[i].name)
                                      .arg(macros[i].events.size()),
                                  i + 1);
        }
        if (m_macroCombo->count() == 0) {
            m_macroCombo->addItem(QStringLiteral("Немає створених макросів (відкрийте Редактор макросів)"), 0);
        }

        m_macroLoopCombo = new QComboBox();
        m_macroLoopCombo->addItem(QStringLiteral("Виконати задану кількість циклів"), 0);
        m_macroLoopCombo->addItem(QStringLiteral("Цикл триває, поки утримується кнопка"), 1);
        m_macroLoopCombo->addItem(QStringLiteral("Цикл триває до натискання будь-якої кнопки"), 2);

        form->addRow(QStringLiteral("Макрос:"), m_macroCombo);
        form->addRow(QStringLiteral("Режим запуску:"), m_macroLoopCombo);
        m_stack->addWidget(page);
    }

    // Сторінка 6: Пристрій / Підсвічування
    {
        auto* page = new QWidget();
        auto* form = new QFormLayout(page);
        m_deviceFuncCombo = new QComboBox();
        m_deviceFuncCombo->addItem(QStringLiteral("Змінити ефект підсвічування"), 0x00000450u);
        m_deviceFuncCombo->addItem(QStringLiteral("Підсвічування УВІМК / ВИМК"), 0x00000650u);
        m_deviceFuncCombo->addItem(QStringLiteral("Змінити частоту опитування USB"), 0x00000750u);
        m_deviceFuncCombo->addItem(QStringLiteral("Змінити режим (профіль)"), 0x00000850u);
        form->addRow(QStringLiteral("Апаратна дія:"), m_deviceFuncCombo);
        m_stack->addWidget(page);
    }

    // Сторінка 7: Вимкнути
    {
        auto* page = new QWidget();
        auto* vbox = new QVBoxLayout(page);
        auto* lbl = new QLabel(QStringLiteral("Кнопка буде повністю вимкнена на апаратному рівні."));
        lbl->setWordWrap(true);
        lbl->setStyleSheet(QStringLiteral("color: #b4b9c4;"));
        vbox->addWidget(lbl);
        vbox->addStretch();
        m_stack->addWidget(page);
    }

    root->addWidget(m_stack);

    connect(m_categoryCombo, &QComboBox::currentIndexChanged, m_stack, &QStackedWidget::setCurrentIndex);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Застосувати"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Скасувати"));
    root->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        if (m_categoryCombo->currentIndex() == 5 && m_macroCombo->currentData().toInt() <= 0) {
            QMessageBox::warning(this, QStringLiteral("Макроси"),
                                 QStringLiteral("Спочатку створіть макрос у «Редакторі макросів»."));
            return;
        }
        m_result = buildBinding();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    populateFromCurrent(current);
}

void KeyAssignDialog::populateFromCurrent(const ButtonBinding& b) {
    uint32_t code = b.rawCode;
    uint8_t b0 = code & 0xFFu;
    uint8_t b1 = (code >> 8) & 0xFFu;
    uint8_t b2 = (code >> 16) & 0xFFu;
    uint8_t b3 = (code >> 24) & 0xFFu;

    // Перевірка кнопок миші
    for (int i = 0; i < m_mouseFuncCombo->count(); ++i) {
        if (m_mouseFuncCombo->itemData(i).toUInt() == code) {
            m_categoryCombo->setCurrentIndex(0);
            m_mouseFuncCombo->setCurrentIndex(i);
            return;
        }
    }

    if (code == 0x00000150u || code == 0u) {
        m_categoryCombo->setCurrentIndex(7);
        return;
    }

    if (b0 == 0x41) {
        m_categoryCombo->setCurrentIndex(2);
        for (int i = 0; i < 3; ++i) {
            if (m_dpiFuncCombo->itemData(i).toUInt() == code) {
                m_dpiFuncCombo->setCurrentIndex(i);
                return;
            }
        }
    } else if (b0 == 0x42) {
        m_categoryCombo->setCurrentIndex(2);
        m_dpiFuncCombo->setCurrentIndex(3);
        int dpi = pmw3325RegToDpi(b1);
        int idx = m_sniperDpiCombo->findData(dpi);
        if (idx >= 0) m_sniperDpiCombo->setCurrentIndex(idx);
        return;
    } else if (b0 == 0x21) {
        m_categoryCombo->setCurrentIndex(3);
        m_modCtrl->setChecked((b1 & 0x11) != 0);
        m_modShift->setChecked((b1 & 0x22) != 0);
        m_modAlt->setChecked((b1 & 0x44) != 0);
        m_modSuper->setChecked((b1 & 0x88) != 0);
        if (b2 != 0) m_keyCaptureBtn->setHidUsage(b2);
        return;
    } else if (b0 == 0x22) {
        m_categoryCombo->setCurrentIndex(4);
        uint32_t mask = (code >> 8) & 0xFFFFFFu;
        int idx = m_mediaCombo->findData(mask);
        if (idx >= 0) m_mediaCombo->setCurrentIndex(idx);
        return;
    } else if (b0 == 0x60) {
        if (b1 == 0x00) {
            m_categoryCombo->setCurrentIndex(5);
            int idx = m_macroCombo->findData(static_cast<int>(b3));
            if (idx >= 0) m_macroCombo->setCurrentIndex(idx);
            if (b2 == 0x02) m_macroLoopCombo->setCurrentIndex(1);
            else if (b2 == 0x04) m_macroLoopCombo->setCurrentIndex(2);
            else m_macroLoopCombo->setCurrentIndex(0);
        } else {
            m_categoryCombo->setCurrentIndex(1);
            m_fireIntervalSpin->setValue(std::clamp<int>(b2, 5, 255));
            m_fireRepeatsSpin->setValue(std::clamp<int>(b3, 1, 255));
        }
        return;
    } else if (b0 == 0x50) {
        m_categoryCombo->setCurrentIndex(6);
        int idx = m_deviceFuncCombo->findData(code);
        if (idx >= 0) m_deviceFuncCombo->setCurrentIndex(idx);
        return;
    }
}

ButtonBinding KeyAssignDialog::buildBinding() const {
    switch (m_categoryCombo->currentIndex()) {
        case 0:
            return {m_mouseFuncCombo->currentData().toUInt()};
        case 1:
            return ButtonBinding::fireKey(static_cast<uint8_t>(m_fireIntervalSpin->value()),
                                          static_cast<uint8_t>(m_fireRepeatsSpin->value()));
        case 2:
            if (m_dpiFuncCombo->currentIndex() == 3) {
                return ButtonBinding::dpiSniper(m_sniperDpiCombo->currentData().toInt());
            }
            return {m_dpiFuncCombo->currentData().toUInt()};
        case 3: {
            uint8_t mods = 0;
            if (m_modCtrl->isChecked())  mods |= 0x01;
            if (m_modShift->isChecked()) mods |= 0x02;
            if (m_modAlt->isChecked())   mods |= 0x04;
            if (m_modSuper->isChecked()) mods |= 0x08;
            return ButtonBinding::keyCombo(mods, m_keyCaptureBtn->hidUsage());
        }
        case 4:
            return ButtonBinding::media(m_mediaCombo->currentData().toUInt());
        case 5:
            return ButtonBinding::macro(static_cast<uint8_t>(m_macroCombo->currentData().toInt()),
                                        static_cast<uint8_t>(m_macroLoopCombo->currentData().toInt()));
        case 6:
            return {m_deviceFuncCombo->currentData().toUInt()};
        case 7:
        default:
            return ButtonBinding::disabled();
    }
}

} // namespace TwoE
