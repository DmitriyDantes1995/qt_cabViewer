#pragma once

#include <QMainWindow>
#include <QString>

class SimplifiedCabView;
class ModelDataBridge;
class PanelInspectorWidget;
class BindingManager;

class SceneWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit SceneWindow(const QString& title, QWidget* parent = nullptr,
                         BindingManager* bindings = nullptr);

    SimplifiedCabView* cabView() const;
    bool loadScene(const QString& filePath, bool reuseBindings = false);
    QString viewName() const;
    QString scenePath() const;
    BindingManager* bindingManager() const { return m_bindings; }

    void setBridge(ModelDataBridge *bridge);

signals:
    void returnRequested();
    void editRequested(const QString& id,const QString& property);
protected:
    void closeEvent(QCloseEvent* event) override;

private:
    SimplifiedCabView* m_cabView = nullptr;
    ModelDataBridge* m_bridge = nullptr;
    PanelInspectorWidget* m_inspector = nullptr;
    QString m_viewName;
    BindingManager* m_bindings = nullptr;

    void openInspector();
    void refreshInspector();
};
