#pragma once
#include "uitexts.h"

#include <QMainWindow>
#include <QString>
#include <functional>

class SimplifiedCabView;
class ModelDataBridge;
class PanelInspectorWidget;
class BindingManager;
class QLabel;
class QPushButton;
class QAction;
class QMenu;

class SceneWindow : public QMainWindow
{
    Q_OBJECT

public:
    void retranslateUi();
    explicit SceneWindow(const QString& title, QWidget* parent = nullptr);
    static QMenu* createViewMenu(QWidget* scope, UiTexts& texts, const std::function<SimplifiedCabView*()>& view);

    SimplifiedCabView* cabView() const;
    bool loadScene(const QString& filePath, BindingManager* transfer = nullptr);
    QString viewName() const;
    QString scenePath() const;
    BindingManager* bindingManager() const { return m_bindings; }

    void setBridge(ModelDataBridge* bridge);
    void setAppearance(const QVariantMap& colors);
    void setSelection(const QString& id, const QString& key);
    void refreshSelection();
    void setCabinStatus(const QString& status, bool canReturn);

signals:
    void returnRequested();
    void editRequested(const QString& id,const QString& property);
protected:
    void closeEvent(QCloseEvent* event) override;

private:
    UiTexts m_texts{staticMetaObject};
    SimplifiedCabView* m_cabView = nullptr;
    ModelDataBridge* m_bridge = nullptr;
    PanelInspectorWidget* m_inspector = nullptr;
    QString m_viewName;
    BindingManager* m_bindings = nullptr;
    QLabel *m_mode, *m_name, *m_detail;
    QPushButton* m_edit;
    QAction* m_return;
    QString m_id, m_key;

    void openInspector();
};
