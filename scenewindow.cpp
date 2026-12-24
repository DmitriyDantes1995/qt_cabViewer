#include "scenewindow.h"
#include "simplifielcabview.h"
#include "modeldatabridge.h"
#include "panelinspectorwidget.h"
#include <QMessageBox>

#include "viewersettings.h"
#include <QCloseEvent>
#include <QToolBar>
#include <QAction>
#include <QMenu>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QHBoxLayout>
#include <QStatusBar>

QMenu* SceneWindow::createViewMenu(QWidget* scope, UiTexts& texts, const std::function<SimplifiedCabView*()>& view)
{
    auto* menu = new QMenu(scope);
    texts.bind([menu] { menu->setTitle(tr("Вид")); });
    menu->setObjectName("viewMenu");
    const auto command = [menu, scope, &texts](const char* id, const char* text, const QKeySequence& key, auto run) {
        auto* action = menu->addAction(QString(), key, scope, run);
        texts.bind([=] { action->setText(tr(text)); });
        action->setObjectName(id);
        // The same action supplies the label in the popup and the shortcut on the panel.
        scope->addAction(action);
        return action;
    };
    command("fitPanel", QT_TR_NOOP("Вписать в окно"), Qt::CTRL | Qt::Key_0, [view] { view()->fitPanel(); });
    auto* full = command("fullScreen", QT_TR_NOOP("На весь экран"), Qt::Key_F11, [scope] {
        auto* window = scope->window();
        window->setWindowState(window->windowState() ^ Qt::WindowFullScreen);
    });
    connect(menu, &QMenu::aboutToShow, menu, [scope, full] {
        full->setText(scope->window()->isFullScreen() ? tr("Выйти из полноэкранного режима") : tr("На весь экран"));
    });
    menu->addSeparator();
    auto* zoomIn = command("zoomIn", QT_TR_NOOP("Увеличить сцену"), Qt::CTRL | Qt::Key_Plus,
        [view] { view()->changeZoom(1.25); });
    zoomIn->setShortcuts({zoomIn->shortcut(), Qt::CTRL | Qt::Key_Equal});
    command("zoomOut", QT_TR_NOOP("Уменьшить сцену"), Qt::CTRL | Qt::Key_Minus, [view] { view()->changeZoom(.8); });
    return menu;
}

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
    toolbar->setMovable(false);
    toolbar->setObjectName("panelTools");

    auto* viewButton = m_texts.caption(new QPushButton(), QT_TR_NOOP("Вид"));
    viewButton->setObjectName("viewButton");
    viewButton->setMenu(createViewMenu(this, m_texts, [this] { return m_cabView; }));
    toolbar->addWidget(viewButton);
    QAction* inspectorAction = m_texts.caption(toolbar->addAction(QString()), QT_TR_NOOP("Инспектор"));
    m_return = m_texts.caption(toolbar->addAction(QString()), QT_TR_NOOP("Вернуть в Viewer"));
    connect(m_return, &QAction::triggered, this, &SceneWindow::returnRequested);
    auto* stretch = new QWidget;
    stretch->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(stretch);
    m_mode = new QLabel;
    m_mode->setObjectName("panelMode");
    m_texts.bind([=] { m_mode->setToolTip(tr("Режим всех окон переключается в главном окне Viewer")); });
    toolbar->addWidget(m_mode);

    auto* info = new QWidget;
    info->setObjectName("side");
    auto* row = new QHBoxLayout(info);
    auto* text = new QVBoxLayout;
    row->addLayout(text, 1);
    m_name = m_texts.caption(new QLabel(), QT_TR_NOOP("Выберите прибор на панели"));
    m_name->setObjectName("fileTitle");
    m_detail = m_texts.caption(new QLabel(), QT_TR_NOOP("Инспектор показывает все свойства, сигналы и адреса этой панели."));
    m_detail->setObjectName("panelDetail");
    for (auto* line : {m_name, m_detail}) {
        line->setTextFormat(Qt::PlainText);
        line->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        text->addWidget(line);
    }
    m_edit = m_texts.caption(new QPushButton(), QT_TR_NOOP("Открыть привязку"));
    m_edit->setObjectName("panelEdit");
    m_edit->setEnabled(false);
    row->addWidget(m_edit);
    connect(m_edit, &QPushButton::clicked, this, [this] { emit editRequested(m_id, m_key); });
    statusBar()->setSizeGripEnabled(false);
    statusBar()->addWidget(info, 1);

    connect(inspectorAction, &QAction::triggered,
            this, &SceneWindow::openInspector);
}

void SceneWindow::retranslateUi()
{
    m_texts.refresh();
    if (!m_id.isEmpty()) {
        m_name->setText(m_cabView->componentTitle(m_id) + "   ·   " + m_id);
        refreshSelection();
    }
    if (m_inspector)
        m_inspector->retranslateUi();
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
    auto settings = viewerSettings();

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

void SceneWindow::setCabinStatus(const QString& status, bool canReturn)
{
    setWindowTitle(QFileInfo(scenePath()).fileName() + " · " + status);
    if (m_inspector)
        m_inspector->setWindowTitle(tr("Инспектор · ") + windowTitle());
    m_mode->setText(tr("Общий режим  ·  %1    ").arg(status));
    m_return->setVisible(canReturn);
    refreshSelection();
}

void SceneWindow::setSelection(const QString& id, const QString& key)
{
    m_id = id;
    m_key = key;
    m_edit->setEnabled(!key.isEmpty());
    m_name->setText(m_cabView->componentTitle(id) + "   ·   " + id);
    refreshSelection();
    if (m_inspector && !key.isEmpty())
        m_inspector->selectProperty(id, key);
}

void SceneWindow::refreshSelection()
{
    if (!m_bridge || m_id.isEmpty()) return;
    const auto* ch = m_cabView->channels().find(m_id, m_key);
    if (!ch) {
        m_detail->setText(tr("Нет динамического свойства"));
        return;
    }
    const auto& frame = m_bridge->latestSnapshot();
    const auto b = m_bindings->frameBinding(*m_cabView, frame, m_id, m_key);
    const auto value = m_cabView->objectById(m_id)->property(m_key.toUtf8());
    const auto address = frame.sourceInfo(b.sourceName).value("address").toString();
    const auto source = b.sourceName.isEmpty() ? tr("Без привязки")
        : address.isEmpty() ? b.sourceName : tr("%1   ·   %2").arg(b.sourceName, address);
    const auto hint = m_cabView->commandHint(m_id, m_key);
    const auto action = m_bridge->operatingMode() == ModelDataBridge::OperatingMode::Simulation
        ? tr("Имитация") : !frame.hasData() ? tr("Нет свежих данных")
        : b.sourceName.isEmpty() ? tr("Нет сигнала") : hint.isEmpty() ? tr("Чтение") : hint;
    m_detail->setText(tr("%1  ·  %2     |     %3     |     %4").arg(ch->title, ch->label(value), source, action));
    m_detail->setToolTip(m_detail->text());
}

void SceneWindow::setAppearance(const QVariantMap& colors)
{
    m_cabView->setAppearance(colors);
    if (m_inspector)
        m_inspector->setAppearance(colors);
}

void SceneWindow::openInspector()
{
    if (m_inspector) {
        m_inspector->raise();
        m_inspector->activateWindow();
        m_inspector->setView(m_cabView);
        m_inspector->selectProperty(m_id, m_key);
        return;
    }

    if (!m_bridge)
        return;
    m_inspector = new PanelInspectorWidget(m_bridge, this);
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

    m_inspector->setView(m_cabView);
    m_inspector->show();
    m_inspector->selectProperty(m_id, m_key);
}
