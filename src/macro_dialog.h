#pragma once

#include "protocol.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>

namespace TwoE {

class MacroEditorDialog : public QDialog {
    Q_OBJECT
public:
    explicit MacroEditorDialog(const QList<MacroDefinition>& macros, QWidget* parent = nullptr);

    QList<MacroDefinition> macros() const { return m_macros; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void refreshMacroList();
    void refreshEventTable();
    void setRecording(bool active);
    QString formatEventLabel(const MacroEvent& ev) const;

    QList<MacroDefinition> m_macros;
    int m_currentIdx = -1;
    bool m_recording = false;
    QElapsedTimer m_recordTimer;

    QListWidget* m_macroListWidget = nullptr;
    QTableWidget* m_eventTable = nullptr;
    QPushButton* m_recordBtn = nullptr;
    QCheckBox* m_autoDelayCheck = nullptr;
    QSpinBox* m_fixedDelaySpin = nullptr;
    QComboBox* m_loopModeCombo = nullptr;
    QSpinBox* m_repeatSpin = nullptr;
};

} // namespace TwoE
