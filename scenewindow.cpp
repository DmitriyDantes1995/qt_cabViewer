#include "scenewindow.h"
#include "simplifielcabview.h"
#include "modeldatabridge.h"
#include "panelinspectorwidget.h"
#include <QMessageBox>

#include <QSettings>
#include <QCloseEvent>
#include <QToolBar>
#include <QAction>

SceneWindow::SceneWindow(const QString& title, QWidget* parent)
    : QMainWindow(parent, Qt::Window)
    , m_viewName(title)
{
    m_cabView = new SimplifiedCabView(this);
    m_bindings = new BindingManager(this);
    connect(m_cabView, &SimplifiedCabView::sceneRestorationFailed, this,
            [this](const QStringList& errors) {
        QMessageBox::warning(this, tr("Не удалось загрузить сцену"), errors.join('\n'));
    });
    setCentralWidget(m_cabView);
    setWindowTitle(title);
    resize(1200, 800);

    QToolBar* toolbar = addToolBar("Panel Tools");

    QAction* inspectorAction = toolbar->addAction(tr("Инспектор"));
    connect(toolbar->addAction(tr("Вписать")), &QAction::triggered, m_cabView, &SimplifiedCabView::fitPanel);
    connect(
        toolbar->addAction(tr("Вернуть в Viewer")), &QAction::triggered, this, &SceneWindow::returnRequested);

    connect(inspectorAction, &QAction::triggered,
            this, &SceneWindow::openInspector);
}

SimplifiedCabView* SceneWindow::cabView() const
{
    return m_cabView;
}

bool SceneWindow::loadScene(const QString& filePath, BindingManager* transfer)
{
    if (!transfer)
        return m_cabView->loadJsonScene(filePath, m_bindings);
    if (!m_cabView->loadJsonScene(filePath))
        return false;
    m_bindings->swapDocument(*transfer);
    return true;
}

QString SceneWindow::viewName() const
{
    return m_viewName;
}
void SceneWindow::closeEvent(QCloseEvent* event)
{
    QSettings settings("qt_cab", "CabinaViewer");

    QString key = scenePath().isEmpty() ? m_viewName : scenePath();
    QString safeKey = QString::fromUtf8(key.toUtf8().toBase64());

    settings.setValue(
        "panelWindows/" + safeKey + "/geometry",
        saveGeometry()
        );

    QMainWindow::closeEvent(event);
}
QString SceneWindow::scenePath() const
{
    return m_cabView->scenePath();
}

void SceneWindow::setBridge(ModelDataBridge* bridge)
{
    m_bridge = bridge;
}

void SceneWindow::openInspector()
{
    if (m_inspector) {
        m_inspector->raise();
        m_inspector->activateWindow();
        refreshInspector();
        return;
    }

    m_inspector = new PanelInspectorWidget(this);
    m_inspector->setWindowFlag(Qt::Window);
    connect(m_inspector, &PanelInspectorWidget::editRequested, this, &SceneWindow::editRequested);
    connect(m_inspector, &PanelInspectorWidget::panelRequested, this, [this](const QString& id, const QString&) {
        m_cabView->highlightObject(id);
        m_cabView->focusObject(id);
        raise();
        activateWindow();
    });
    m_inspector->setAttribute(Qt::WA_DeleteOnClose);
    m_inspector->setWindowTitle(tr("Инспектор · ") + windowTitle());
    m_inspector->resize(900, 500);

    connect(m_inspector, &QObject::destroyed,
            this, [this]() {
                m_inspector = nullptr;
            });

    connect(m_inspector, &PanelInspectorWidget::refreshRequested,
            this, &SceneWindow::refreshInspector);

    refreshInspector();
    m_inspector->show();
}

void SceneWindow::refreshInspector()
{
    if (!m_inspector || !m_bridge)
        return;

    m_inspector->setRows(
        m_bridge->inspectorRowsForView(m_cabView)
        );
}
