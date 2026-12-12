#include "macro_dialog.h"

#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>

namespace TwoE {

MacroEditorDialog::MacroEditorDialog(const QList<MacroDefinition>& macros, QWidget* parent)
    : QDialog(parent), m_macros(macros) {
    setWindowTitle(QStringLiteral("Редактор макросів — 2E Gaming"));
    resize(780, 520);

    auto* root = new QVBoxLayout(this);
    root->setSpacing(12);
    root->setContentsMargins(16, 16, 16, 16);

    auto* body = new QHBoxLayout();
    body->setSpacing(14);

    // Ліва колонка: список макросів
    auto* leftBox = new QGroupBox(QStringLiteral("Список макросів (до %1)").arg(MAX_MACROS));
    auto* leftVBox = new QVBoxLayout(leftBox);
    m_macroListWidget = new QListWidget();
    leftVBox->addWidget(m_macroListWidget, 1);

    auto* listBtnRow1 = new QHBoxLayout();
    auto* addMacroBtn = new QPushButton(QStringLiteral("+ Новий"));
    auto* renMacroBtn = new QPushButton(QStringLiteral("Перейменувати"));
    auto* delMacroBtn = new QPushButton(QStringLiteral("Видалити"));
    listBtnRow1->addWidget(addMacroBtn);
    listBtnRow1->addWidget(renMacroBtn);
    listBtnRow1->addWidget(delMacroBtn);
    leftVBox->addLayout(listBtnRow1);

    auto* listBtnRow2 = new QHBoxLayout();
    auto* importBtn = new QPushButton(QStringLiteral("Імпорт JSON"));
    auto* exportBtn = new QPushButton(QStringLiteral("Експорт JSON"));
    listBtnRow2->addWidget(importBtn);
    listBtnRow2->addWidget(exportBtn);
    leftVBox->addLayout(listBtnRow2);

    body->addWidget(leftBox, 2);

    // Права колонка: події макроса та запис
    auto* rightBox = new QGroupBox(QStringLiteral("Список подій клавіш"));
    auto* rightVBox = new QVBoxLayout(rightBox);

    auto* recRow = new QHBoxLayout();
    m_recordBtn = new QPushButton(QStringLiteral("⏺ Почати запис"));
    m_recordBtn->setMinimumHeight(34);
    m_autoDelayCheck = new QCheckBox(QStringLiteral("Автоматична затримка"));
    m_autoDelayCheck->setChecked(true);
    m_fixedDelaySpin = new QSpinBox();
    m_fixedDelaySpin->setRange(1, 4000);
    m_fixedDelaySpin->setValue(25);
    m_fixedDelaySpin->setSuffix(QStringLiteral(" мс"));
    m_fixedDelaySpin->setEnabled(false);

    connect(m_autoDelayCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_fixedDelaySpin->setEnabled(!checked);
    });

    recRow->addWidget(m_recordBtn);
    recRow->addWidget(m_autoDelayCheck);
    recRow->addWidget(m_fixedDelaySpin);
    rightVBox->addLayout(recRow);

    m_eventTable = new QTableWidget(0, 3);
    m_eventTable->setHorizontalHeaderLabels({
        QStringLiteral("Дія"),
        QStringLiteral("Клавіша / Кнопка"),
        QStringLiteral("Затримка (мс)")
    });
    m_eventTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_eventTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_eventTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_eventTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_eventTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_eventTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    rightVBox->addWidget(m_eventTable, 1);

    auto* evBtnRow = new QHBoxLayout();
    auto* addLmbBtn = new QPushButton(QStringLiteral("+ Клік ЛКМ"));
    auto* editDelayBtn = new QPushButton(QStringLiteral("Змінити затримку"));
    auto* delEvBtn = new QPushButton(QStringLiteral("Видалити подію"));
    auto* clearEvBtn = new QPushButton(QStringLiteral("Очистити"));
    evBtnRow->addWidget(addLmbBtn);
    evBtnRow->addWidget(editDelayBtn);
    evBtnRow->addWidget(delEvBtn);
    evBtnRow->addWidget(clearEvBtn);
    rightVBox->addLayout(evBtnRow);

    auto* loopForm = new QFormLayout();
    m_loopModeCombo = new QComboBox();
    m_loopModeCombo->addItem(QStringLiteral("Задати кількість циклів"), 0);
    m_loopModeCombo->addItem(QStringLiteral("Цикл триває, поки утримується клавіша"), 1);
    m_loopModeCombo->addItem(QStringLiteral("Цикл триває до натискання будь-якої клавіші"), 2);

    m_repeatSpin = new QSpinBox();
    m_repeatSpin->setRange(1, 20);
    m_repeatSpin->setValue(1);

    loopForm->addRow(QStringLiteral("Режим циклу:"), m_loopModeCombo);
    loopForm->addRow(QStringLiteral("Кількість повторів:"), m_repeatSpin);
    rightVBox->addLayout(loopForm);

    body->addWidget(rightBox, 3);
    root->addLayout(body, 1);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    btns->button(QDialogButtonBox::Save)->setText(QStringLiteral("Зберегти макроси"));
    btns->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Скасувати"));
    root->addWidget(btns);

    // Обробники
    connect(m_macroListWidget, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_recording) setRecording(false);
        m_currentIdx = (row >= 0 && row < m_macros.size()) ? row : -1;
        refreshEventTable();
    });

    connect(addMacroBtn, &QPushButton::clicked, this, [this]() {
        if (m_macros.size() >= MAX_MACROS) {
            QMessageBox::warning(this, QStringLiteral("Обмеження"),
                                 QStringLiteral("Досягнуто максимальної кількості макросів (%1).").arg(MAX_MACROS));
            return;
        }
        bool ok = false;
        QString name = QInputDialog::getText(this, QStringLiteral("Новий макрос"),
                                             QStringLiteral("Введіть назву макроса:"),
                                             QLineEdit::Normal,
                                             QStringLiteral("Макрос %1").arg(m_macros.size() + 1), &ok);
        if (!ok || name.trimmed().isEmpty()) return;
        MacroDefinition m;
        m.name = name.trimmed();
        m_macros.append(m);
        refreshMacroList();
        m_macroListWidget->setCurrentRow(m_macros.size() - 1);
    });

    connect(renMacroBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentIdx < 0) return;
        bool ok = false;
        QString name = QInputDialog::getText(this, QStringLiteral("Перейменувати"),
                                             QStringLiteral("Нова назва макроса:"),
                                             QLineEdit::Normal,
                                             m_macros[m_currentIdx].name, &ok);
        if (ok && !name.trimmed().isEmpty()) {
            m_macros[m_currentIdx].name = name.trimmed();
            refreshMacroList();
        }
    });

    connect(delMacroBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentIdx < 0) return;
        m_macros.removeAt(m_currentIdx);
        m_currentIdx = m_macros.isEmpty() ? -1 : std::min<int>(m_currentIdx, m_macros.size() - 1);
        refreshMacroList();
        refreshEventTable();
    });

    connect(m_recordBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentIdx < 0) {
            QMessageBox::information(this, QStringLiteral("Макрос"),
                                     QStringLiteral("Спочатку виберіть або створіть макрос."));
            return;
        }
        setRecording(!m_recording);
    });

    connect(addLmbBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentIdx < 0) return;
        auto& evs = m_macros[m_currentIdx].events;
        if (evs.size() + 2 > 168) return;
        int d = m_fixedDelaySpin->value();
        evs.append({MacroEvent::Type::MouseDown, 0x01, d});
        evs.append({MacroEvent::Type::MouseUp, 0x01, d});
        refreshEventTable();
    });

    connect(editDelayBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentIdx < 0) return;
        int row = m_eventTable->currentRow();
        if (row < 0 || row >= m_macros[m_currentIdx].events.size()) return;
        bool ok = false;
        int val = QInputDialog::getInt(this, QStringLiteral("Затримка"),
                                       QStringLiteral("Час затримки після події (1–4095 мс):"),
                                       m_macros[m_currentIdx].events[row].delayMs, 1, 4095, 1, &ok);
        if (ok) {
            m_macros[m_currentIdx].events[row].delayMs = val;
            refreshEventTable();
        }
    });

    connect(delEvBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentIdx < 0) return;
        int row = m_eventTable->currentRow();
        if (row < 0 || row >= m_macros[m_currentIdx].events.size()) return;
        m_macros[m_currentIdx].events.removeAt(row);
        refreshEventTable();
    });

    connect(clearEvBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentIdx < 0) return;
        m_macros[m_currentIdx].events.clear();
        refreshEventTable();
    });

    connect(m_loopModeCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        m_repeatSpin->setEnabled(idx == 0);
        if (m_currentIdx >= 0) {
            m_macros[m_currentIdx].loopMode = idx;
        }
    });

    connect(m_repeatSpin, &QSpinBox::valueChanged, this, [this](int val) {
        if (m_currentIdx >= 0) {
            m_macros[m_currentIdx].repeatCount = val;
        }
    });

    connect(importBtn, &QPushButton::clicked, this, [this]() {
        if (m_macros.size() >= MAX_MACROS) return;
        QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Імпортувати макрос"),
                                                    QString(), QStringLiteral("JSON Macro (*.json)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return;
        QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject()) return;
        m_macros.append(MacroDefinition::fromJson(doc.object()));
        refreshMacroList();
        m_macroListWidget->setCurrentRow(m_macros.size() - 1);
    });

    connect(exportBtn, &QPushButton::clicked, this, [this]() {
        if (m_currentIdx < 0) return;
        QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Експортувати макрос"),
                                                    m_macros[m_currentIdx].name + QStringLiteral(".json"),
                                                    QStringLiteral("JSON Macro (*.json)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(QJsonDocument(m_macros[m_currentIdx].toJson()).toJson(QJsonDocument::Indented));
        }
    });

    connect(btns, &QDialogButtonBox::accepted, this, [this]() {
        if (m_recording) setRecording(false);
        accept();
    });
    connect(btns, &QDialogButtonBox::rejected, this, [this]() {
        if (m_recording) setRecording(false);
        reject();
    });

    installEventFilter(this);
    refreshMacroList();
    if (!m_macros.isEmpty()) {
        m_macroListWidget->setCurrentRow(0);
    }
}

void MacroEditorDialog::setRecording(bool active) {
    m_recording = active;
    if (m_recording) {
        m_recordBtn->setText(QStringLiteral("⏹ Зупинити запис"));
        m_recordBtn->setStyleSheet(QStringLiteral("background-color: #b80c1c; color: #ffffff; font-weight: bold;"));
        m_recordTimer.start();
        setFocus();
    } else {
        m_recordBtn->setText(QStringLiteral("⏺ Почати запис"));
        m_recordBtn->setStyleSheet(QString());
    }
}

bool MacroEditorDialog::eventFilter(QObject* watched, QEvent* event) {
    if (m_recording && m_currentIdx >= 0) {
        if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
            auto* ke = static_cast<QKeyEvent*>(event);
            if (ke->isAutoRepeat()) return true;
            uint8_t usage = qtKeyToHidUsage(ke->key());
            if (usage != 0) {
                auto& evs = m_macros[m_currentIdx].events;
                if (evs.size() >= 168) {
                    setRecording(false);
                    return true;
                }
                int elapsed = m_autoDelayCheck->isChecked()
                                  ? std::clamp<int>(static_cast<int>(m_recordTimer.restart()), 5, 4095)
                                  : m_fixedDelaySpin->value();
                if (!evs.isEmpty() && m_autoDelayCheck->isChecked()) {
                    evs.back().delayMs = elapsed;
                }
                MacroEvent ev;
                ev.type = (event->type() == QEvent::KeyPress) ? MacroEvent::Type::KeyDown : MacroEvent::Type::KeyUp;
                ev.code = usage;
                ev.delayMs = m_fixedDelaySpin->value();
                evs.append(ev);
                refreshEventTable();
                m_eventTable->scrollToBottom();
                return true;
            }
        }
    }
    return QDialog::eventFilter(watched, event);
}

QString MacroEditorDialog::formatEventLabel(const MacroEvent& ev) const {
    if (ev.type == MacroEvent::Type::MouseDown || ev.type == MacroEvent::Type::MouseUp) {
        switch (ev.code) {
            case 0x01: return QStringLiteral("ЛКМ");
            case 0x02: return QStringLiteral("ПКМ");
            case 0x04: return QStringLiteral("СКМ");
            case 0x08: return QStringLiteral("Назад");
            case 0x10: return QStringLiteral("Вперед");
            default: return QStringLiteral("Миша (0x%1)").arg(ev.code, 2, 16, QChar('0'));
        }
    }
    return hidUsageToName(ev.code);
}

void MacroEditorDialog::refreshMacroList() {
    int keep = m_currentIdx;
    m_macroListWidget->blockSignals(true);
    m_macroListWidget->clear();
    for (int i = 0; i < m_macros.size(); ++i) {
        m_macroListWidget->addItem(QStringLiteral("#%1  %2").arg(i + 1).arg(m_macros[i].name));
    }
    if (keep >= 0 && keep < m_macros.size()) {
        m_macroListWidget->setCurrentRow(keep);
    }
    m_macroListWidget->blockSignals(false);
}

void MacroEditorDialog::refreshEventTable() {
    m_eventTable->setRowCount(0);
    if (m_currentIdx < 0 || m_currentIdx >= m_macros.size()) return;

    const auto& m = m_macros[m_currentIdx];
    m_loopModeCombo->blockSignals(true);
    m_repeatSpin->blockSignals(true);
    m_loopModeCombo->setCurrentIndex(std::clamp(m.loopMode, 0, 2));
    m_repeatSpin->setValue(std::clamp(m.repeatCount, 1, 20));
    m_repeatSpin->setEnabled(m.loopMode == 0);
    m_loopModeCombo->blockSignals(false);
    m_repeatSpin->blockSignals(false);

    m_eventTable->setRowCount(m.events.size());
    for (int i = 0; i < m.events.size(); ++i) {
        const auto& ev = m.events[i];
        bool isDown = (ev.type == MacroEvent::Type::KeyDown || ev.type == MacroEvent::Type::MouseDown);
        auto* actItem = new QTableWidgetItem(isDown ? QStringLiteral("⬇ Натискання") : QStringLiteral("⬆ Відпускання"));
        actItem->setForeground(isDown ? QColor(255, 210, 0) : QColor(150, 200, 255));
        auto* keyItem = new QTableWidgetItem(formatEventLabel(ev));
        auto* delItem = new QTableWidgetItem(QStringLiteral("%1 мс").arg(ev.delayMs));

        m_eventTable->setItem(i, 0, actItem);
        m_eventTable->setItem(i, 1, keyItem);
        m_eventTable->setItem(i, 2, delItem);
    }
}

} // namespace TwoE
