#include "mainwindow.h"
#include "panelscenario.h"
#include "scenarioeditor.h"
#include <algorithm>
#include "scenefile.h"
#include <QApplication>
#include <QAction>
#include <QActionGroup>
#include <QMenu>
#include "simplifielcabview.h"
#include "bindingeditorwidget.h"
#include <QFileDialog>
#include <QDebug>
#include "viewersettings.h"
#include <QFileInfo>
#include <QLocalSocket>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QTimer>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDir>
#include <QThread>
#include <QMetaObject>
#include <QComboBox>
#include <QSignalBlocker>
#include <QMessageBox>
#include "panelinspectorwidget.h"
#include "selfcheckwidget.h"
#include <QTableWidget>
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>

namespace {
const QString kDefaultRanetMemoryName = QStringLiteral("RaNETFileMappingObject");
const QString kRanetMemoryNameKey = QStringLiteral("ranet/commonMemoryName");
const QString kRanetModelIndexKey = QStringLiteral("ranet/modelIndex");
const QString kRecentScenes = QStringLiteral("session/recentScenes");

QString libraryForScene(const QFileInfo& scene, const QString& configured)
{
    const auto dir = scene.absoluteDir();
    QStringList candidates;
    for (const auto& relative : {"ComponentLibrary", "../ComponentLibrary"}) {
        const auto candidate = QFileInfo(dir.filePath(relative)).canonicalFilePath();
        if (ComponentLibrarySettings::isLibrary(candidate) && !candidates.contains(candidate))
            candidates.append(candidate);
    }
    return candidates.size() == 1 ? candidates.first() : configured;
}

QStringList recentScenes()
{
    auto settings = viewerSettings();
    auto paths = settings.value(kRecentScenes).toStringList();
    paths.removeIf([](const QString& path) { return !QFileInfo(path).isFile(); });
    return paths;
}
}

MainWindow::~MainWindow()
{
    disconnect(m_scenario, nullptr, this, nullptr);
    m_scenario->stop();
    disconnect(m_bridge, nullptr, this, nullptr);
    disconnect(m_readRanet, nullptr, this, nullptr);
    m_bridge->setOperatingMode(Mode::Read);
    while (!m_panels.isEmpty())
        delete m_panels.takeLast();
    delete m_bridge;

    if (m_ranetThread->isRunning()) {
        if (m_readRanet) {
            QMetaObject::invokeMethod(
                m_readRanet, &ReadRanet::disconnectFromRanet, Qt::BlockingQueuedConnection);
        }

        m_ranetThread->quit();

        if (!m_ranetThread->wait(3000)) {
            qWarning() << "RaNET thread did not stop within 3000 ms";

            m_ranetThread->wait();
        }
    }
}

void MainWindow::bindViewSettings(SimplifiedCabView* view)
{
    view->setOperatorView(true);
    view->setAppearance(m_colors);
    connect(view, &SimplifiedCabView::sceneChanged, this, [this, view] {
        if (view == activeView())
            m_preview->clear();
    });
    connect(view, &SimplifiedCabView::zoomChanged, this, [this, view] {
        if (activeView() == view)
            updateZoomLabel();
    });
    view->setSignalsOnly(m_bridge->operatingMode() != Mode::Simulation);
    view->setDisplayTestEnabled(m_bridge->operatingMode() == Mode::Simulation);
    connect(view, &SimplifiedCabView::objectSelected, this, [this, view](QObject* obj, const QString& key) {
        if (m_scenario->active() && view != m_cabView)
            return;
        for (const auto& item : m_bridge->cabViewsForUi()) {
            const auto name = item.toMap()["name"].toString();
            if (view == m_bridge->cabViewByName(name) && name != m_viewName) {
                m_viewName = name;
                rebuildComponents();
            }
        }
        m_search->clear();
        const auto id = obj->property("my_id").toString();
        if (!view->writable(id))
            m_commandsOnly->setChecked(false);
        if (m_id != id || m_key != key)
            selectComponent(id, key);
    });
    const auto applyLibrary = [this, view] {
        view->setComponentLibraryPath(m_library.libraryPath());
    };
    const auto applyLanguage = [this, view] {
        view->setCockpitLanguage(m_cockpitLanguage->checkedAction()->data().toString());
    };
    applyLibrary();
    applyLanguage();
    connect(&m_library, &ComponentLibrarySettings::libraryPathChanged, view, applyLibrary);
    connect(m_cockpitLanguage, &QActionGroup::triggered, view, applyLanguage);
}

MainWindow::MainWindow(QWidget* parent, const Simulation& simulation)
    : QMainWindow(parent)
    , m_isolatedLaunch(!simulation.scene.isEmpty() || !simulation.map.isEmpty())
    , m_previewScene(simulation.scene)
    , m_constructorSession(simulation.session)
    , m_library(nullptr, simulation.library)
{
    resize(1390, 880);
    m_cabView = new SimplifiedCabView(this);
    m_readRanet = new ReadRanet;
    m_bridge = new ModelDataBridge(m_readRanet, m_cabView, new BindingManager(m_cabView), this);
    setupUi();
    connect(m_scenario, &PanelScenario::stateChanged, this, [this] {
        if (!m_scenario->active())
            m_followedStep = 0;
        updateAccess();
        refreshValues();
    });
    reloadAppearance();
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive)
            reloadAppearance();
    });
    bindViewSettings(m_cabView);
    setupRanet();
    connect(m_cabView, &SimplifiedCabView::sceneRestorationFailed, this, [this](const QStringList& errors) {
        QMessageBox::warning(this, tr("Не удалось загрузить сцену"), errors.join('\n'));
    });
    connect(
        m_bridge, &ModelDataBridge::viewsChanged, this, [this] {
            rebuildComponents();
            if (m_pages->currentIndex() == Bindings)
                m_bindingEditor->edit(m_viewName, m_id, m_key);
        }, Qt::QueuedConnection);
    connect(m_bridge, &ModelDataBridge::bindingsChanged, this, [this] {
        m_applyMessage.clear();
        updateAccess();
    });
    connect(m_bindingEditor, &BindingEditorWidget::saveRequested, this, [this](BindingManager* document, const PropertyBinding& b) {
        if (!document || document != activeBindings())
            return;
        if (document->addOrUpdateBinding(b) || document->hasUnsavedChanges())
            saveBindings();
        rebuildComponents();
    });
    connect(m_bindingEditor, &BindingEditorWidget::removeRequested, this,
        [this](BindingManager* document, const QString& id, const QString& key) {
            if (!document || document != activeBindings())
                return;
            if (document->removeBinding(id, key))
                saveBindings();
            rebuildComponents();
        });
    connect(m_bindingEditor, &BindingEditorWidget::selected, this,
        [this](const QString& view, const QString& id, const QString& key) {
            if (m_viewName != view) {
                m_viewName = view;
                rebuildComponents();
            }
            selectComponent(id, key);
        });
    connect(m_bindingEditor, &BindingEditorWidget::panelRequested, this, [this] {
        showPage(Panel);
        activeView()->focusObject(m_id);
        activeView()->window()->raise();
    });
    connect(m_bindingEditor, &BindingEditorWidget::inspectRequested, this, [this] { showPage(Diagnostics); });
    const auto showInstrument = [this](const QString& id, const QString& key) {
        m_search->clear();
        m_toggle->setChecked(true);
        selectComponent(id, key);
        showPage(Panel);
        activeView()->focusObject(id);
        activeView()->window()->raise();
    };
    const auto editProperty = [this](const QString& id, const QString& key) {
        selectComponent(id, key);
        openBindingEditor();
    };
    const auto selectPanel = [this](const QString& name) {
        if (!m_bridge->cabViewByName(name))
            return false;
        if (name != m_viewName) {
            m_viewName = name;
            rebuildComponents();
        }
        return true;
    };
    connect(m_inspector, &PanelInspectorWidget::panelRequested, this,
        [selectPanel, showInstrument](const QString& id, const QString& key, const QString& name) {
            if (selectPanel(name))
                showInstrument(id, key);
        });
    connect(m_inspector, &PanelInspectorWidget::editRequested, this,
        [selectPanel, editProperty](const QString& id, const QString& key, const QString& name) {
            if (selectPanel(name))
                editProperty(id, key);
        });
    connect(m_selfCheck, &SelfCheckWidget::panelRequested, this, showInstrument);
    connect(m_selfCheck, &SelfCheckWidget::editRequested, this, editProperty);
    // The operator list has its own refresh budget, independent of the model frame rate.
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::refreshValues);
    timer->start(160);
    if (!m_isolatedLaunch) {
        restoreSession();
        showPage(m_cabView->scenePath().isEmpty() && m_panels.isEmpty() ? Home : Panel);
    } else if (simulation.scene.endsWith(".cabin", Qt::CaseInsensitive) && simulation.session.isEmpty()) {
        const auto error = loadCabinProject(simulation.scene);
        if (!error.isEmpty()) {
            showPage(Files);
            QMessageBox::warning(this, tr("Открытие кабины"), error);
        }
    } else {
        // Only the original --simulate-su27 shortcut uses the built-in scene name.
        const auto scene = simulation.scene.isEmpty()
            ? QDir::cleanPath(QDir(m_library.libraryPath()).absoluteFilePath("../confJson/Su27.json"))
            : simulation.scene;
        const bool ok = loadScene(scene);
        if (ok && !m_constructorSession.isEmpty())
            m_appliedBindings = SceneFile::encodeBindings(activeBindings()->bindings());
        if (ok && !simulation.map.isEmpty())
            loadMaps({ simulation.map });
        requestMode(Mode::Simulation);
        if (!ok)
            showPage(Files);
    }
    rebuildComponents();
}

void MainWindow::setupRanet()
{
    m_ranetMemoryNameEdit->setText(kDefaultRanetMemoryName);
    m_ranetThread = new QThread(this);
    m_readRanet->moveToThread(m_ranetThread);
    connect(m_ranetThread, &QThread::finished, m_readRanet, &QObject::deleteLater);
    connect(m_readRanet, &ReadRanet::newData, this, [this](const ReadRanet::Snapshot& snapshot) {
        const auto& previous = m_bridge->latestSnapshot();
        const auto prior = previous.link();
        const bool changed = prior != snapshot.link() || !snapshot.sharesCatalog(previous);
        m_bridge->onNewData(snapshot);
        if (m_connecting && m_connected && snapshot.link() != ReadRanet::Link::Offline
            && m_target != Mode::Simulation
            && (!snapshot.simulated() || (snapshot.automaticTimeMs() >= 0) == (m_target == Mode::Read))) {
            m_connecting = false;
            if (m_target == Mode::Write && snapshot.simulated() && snapshot.writable())
                m_bridge->setOperatingMode(Mode::Write);
            updateAccess();
        } else if (changed) {
            if (m_connected && !m_connecting && !snapshot.writable()) {
                m_target = Mode::Read;
                m_feedback->clear();
            } else if (snapshot.writable() && prior != ReadRanet::Link::Offline
                && prior != ReadRanet::Link::Ready && prior != ReadRanet::Link::Waiting) {
                m_feedback->setText(tr("Обмен восстановлен · только чтение"));
            }
            updateAccess();
        }
    });
    connect(m_readRanet, &ReadRanet::connected, this, [this] {
        m_connected = true;
        updateStatus();
    });
    connect(m_readRanet, &ReadRanet::disconnected, this, [this] {
        m_connected = false;
        m_connecting = false;
        m_feedback->clear();
        updateAccess();
    });
    connect(m_readRanet, &ReadRanet::connectionFailed, this, [this](const QString& message) {
        m_connected = false;
        m_connecting = false;
        m_connectionError = message;
        m_target = Mode::Read;
        m_bridge->setOperatingMode(Mode::Read);
        updateAccess();
        showPage(Network);
    });
    connect(m_readRanet, &ReadRanet::controlFinished, this,
        [this](quint64, const QString& name, const QVariant& value, ReadRanet::WriteResult result) {
            if (m_bridge->operatingMode() != Mode::Write)
                return;
            using Result = ReadRanet::WriteResult;
            if (result == Result::Written) {
                m_feedback->setText(m_engineering->isChecked() ? tr("Записано   ·   %1  ←  %2").arg(name, value.toString())
                                                          : tr("Последняя команда записана в память"));
            } else if (result == Result::Rejected || result == Result::Timeout || result == Result::TargetChanged) {
                requestMode(Mode::Read);
                m_feedback->setText(m_engineering->isChecked() ? tr("Запись отклонена   ·   %1").arg(name)
                                                          : tr("Команда отклонена. Включено чтение."));
            }
        });
    connect(m_readRanet, &ReadRanet::catalogResult, this,
        [this](const QStringList& paths, const QString& error) {
            m_loading = false;
            m_catalogError = error;
            if (error.isEmpty()) {
                m_loadedRmpPaths = paths;
                const auto indices = m_bridge->latestSnapshot().modelIndices();
                if (indices.size() == 1 && m_isolatedLaunch)
                    m_ranetModelIndexSpinBox->setValue(indices.first());
            } else {
                m_catalogStatus->setToolTip(paths.join('\n'));
            }
            updateAccess();
            if (m_pages->currentIndex() == Bindings)
                openBindingEditor();
            if (!error.isEmpty())
                showPage(Files);
        });
    m_ranetThread->start();
}

void MainWindow::loadMaps(const QStringList& paths, bool newProject)
{
    if (newProject)
        m_loadedRmpPaths.clear();
    m_loading = true;
    updateStatus();
    QMetaObject::invokeMethod(
        m_readRanet, [reader = m_readRanet, paths, newProject] { reader->loadSourcesFromRmpFiles(paths, newProject); });
}

void MainWindow::requestMode(Mode mode)
{
    if (m_connecting || m_scenario->active())
        return;
    if (mode == Mode::Write && m_connected && m_bridge->operatingMode() != mode) {
        const auto& frame = m_bridge->latestSnapshot();
        if (!frame.writable() || !m_writable) {
            updateStatus();
            return;
        }
        if (!frame.simulated()) {
            const auto before = frame;
            const auto answer = QMessageBox::question(this, tr("Включить запись в РАНЕТ?"),
                tr("Клики во всех окнах будут изменять общую память «%1», модель %2. Всего команд — %3.\n"
                   "Убедитесь, что управление со стенда разрешено.")
                    .arg(m_ranetMemoryNameEdit->text().trimmed()).arg(m_ranetModelIndexSpinBox->value()).arg(m_writable),
                QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
            if (answer != QMessageBox::Yes || !m_connected || !frame.writable()
                || before.session() != frame.session() || !before.sharesCatalog(frame)) {
                updateStatus();
                return;
            }
        }
    }
    if (!m_connected && mode == Mode::Write && !testSource())
        mode = Mode::Read; // Live writes are armed separately, after a fresh frame.
    m_target = mode;
    m_connectionError.clear();
    m_feedback->clear();
    if (mode == Mode::Simulation) {
        m_bridge->setOperatingMode(mode);
        if (m_connected) {
            m_connecting = true;
            QMetaObject::invokeMethod(m_readRanet, &ReadRanet::disconnectFromRanet);
        }
    } else if (!m_connected) {
        showPage(Network);
        return;
    } else if (m_bridge->operatingMode() != mode) {
        if (m_bridge->latestSnapshot().simulated()) {
            m_bridge->setOperatingMode(Mode::Read);
            m_connecting = true;
            QMetaObject::invokeMethod(m_readRanet,
                [reader = m_readRanet, mode] { reader->setSimulationAutomatic(mode == Mode::Read); });
        } else {
            m_bridge->setOperatingMode(mode);
        }
    }
    updateAccess();
    showPage(Panel);
}

bool MainWindow::testSource() const
{
    // A copy launched by Constructor must never use the installed stand profile.
    return m_isolatedLaunch || !m_standSource->isChecked();
}

void MainWindow::changeConnection()
{
    if (m_scenario->active() || m_connecting || (!m_connected && !m_ranetConnectionButton->isEnabled()))
        return;
    const bool isolated = testSource();
    const auto name = m_ranetMemoryNameEdit->text().trimmed();
    const int index = m_ranetModelIndexSpinBox->value();
    m_connectionError.clear();
    m_bridge->setOperatingMode(Mode::Read);
    m_connecting = true;
    if (!m_connected)
        showPage(Panel);
    if (m_connected) {
        m_target = Mode::Read;
        QMetaObject::invokeMethod(m_readRanet, &ReadRanet::disconnectFromRanet);
    } else if (isolated && m_separateModel->isChecked()) {
        const auto tests = m_bridge->testChannels();
        QMetaObject::invokeMethod(m_readRanet,
            [reader = m_readRanet, index, automatic = m_target == Mode::Read, tests] {
                reader->connectTestModel(index, automatic, tests);
            });
    } else if (isolated) {
        QMetaObject::invokeMethod(
            m_readRanet, [reader = m_readRanet, index, automatic = m_target == Mode::Read] {
                reader->connectIsolated(index, automatic);
            });
    } else {
        m_target = Mode::Read;
        QMetaObject::invokeMethod(
            m_readRanet, [reader = m_readRanet, name, index] { reader->connectToRanet(name, index); });
    }
    updateAccess();
}

void MainWindow::showPage(Page page)
{
    if (m_scenario->active() && page != Panel)
        return;
    if (page != Panel && m_connecting && m_target == Mode::Write)
        return;
    if (page != Panel && m_bridge->operatingMode() == Mode::Write) {
        requestMode(Mode::Read);
    }
    if (page == Files)
        updatePreview();
    if (page == Diagnostics) {
        m_inspector->setView(activeView(), m_views->actions().size() > 1);
        // After repairing a binding, keep the list of remaining problems.
        if (m_pages->currentIndex() == Panel)
            m_inspector->selectProperty(m_id, m_key);
    } else {
        m_selfCheck->stop();
    }
    m_pages->setCurrentIndex(page);
    for (int i = 0; i < m_nav.size(); ++i)
        m_nav[i]->setChecked(i == page);
    if (page == Bindings)
        m_bindingEditor->edit(m_viewName, m_id, m_key);
    updateConstructorBar();
    updateStatus();
    if (page == Panel)
        refreshValues();
}

void MainWindow::openBindingEditor()
{
    showPage(Bindings);
}

SimplifiedCabView* MainWindow::activeView() const
{
    auto* view = m_bridge->cabViewByName(m_viewName);
    return view ? view : m_cabView;
}

void MainWindow::updateAccess()
{
    const auto& snapshot = m_bridge->latestSnapshot();
    const bool write
        = m_bridge->operatingMode() == Mode::Write && snapshot.writable() && m_connected && !m_connecting;
    m_issues = m_writable = m_linked = 0;
    for (const auto& item : m_bridge->cabViewsForUi()) {
        auto* view = m_bridge->cabViewByName(item.toMap()["name"].toString());
        if (!view)
            continue;
        const bool displayTest = m_bridge->operatingMode() == Mode::Simulation || snapshot.modelPid();
        view->setSignalsOnly(!displayTest);
        view->setDisplayTestEnabled(displayTest);
        auto* manager = m_bridge->bindingsForView(view);
        const auto saved = manager->bindings().size();
        m_linked += saved;
        const auto bindings = manager->frameBindings(*view, snapshot);
        for (auto* entry : m_views->actions()) {
            if (entry->data() != item.toMap()["name"])
                continue;
            const auto info = tr("%1   ·   привязок %2").arg(QFileInfo(view->scenePath()).fileName()).arg(saved)
                + (bindings.size() > saved ? tr("   ·   SIM %1").arg(bindings.size() - saved) : QString());
            entry->setText(info);
            break;
        }
        QHash<QString, QStringList> commands;
        for (const auto& b : bindings) {
            const bool valid = snapshot.sourceCount() ? manager->issue(b, view, snapshot).isEmpty()
                                                      : b.targetIssue(view->channels()).isEmpty();
            if (!valid && view == activeView())
                ++m_issues;
            if (valid && snapshot.sourceCount() && b.canWrite(m_connected ? snapshot.simulated() : testSource()))
                ++m_writable;
            if (write && valid && b.canWrite(snapshot.simulated()))
                commands[b.objectId] << b.propertyName;
        }
        if (view == m_cabView && m_scenario->state() == PanelScenario::Recording)
            for (const auto& ch : view->channels().dynamic())
                if (m_scenario->recordable(ch.id, ch.key))
                    commands[ch.id] << ch.key;
        view->setWritableProperties(commands);
    }
    m_commandsOnly->setVisible(write);
    if (!write)
        m_commandsOnly->setChecked(false);
    filterComponents();
    updateConstructorBar();
    updateStatus();
}

bool MainWindow::previewPending() const
{
    if (m_appliedBindings.isEmpty()) return false;
    for (const auto& entry : m_bridge->cabViewsForUi()) {
        const auto info = entry.toMap();
        if (info["scenePath"].toString() != m_previewScene) continue;
        auto* links = m_bridge->bindingsForView(m_bridge->cabViewByName(info["name"].toString()));
        return links && links->currentFilePath() == SceneFile::bindingsPath(QFileInfo(m_previewScene))
            && SceneFile::encodeBindings(links->bindings()) != m_appliedBindings;
    }
    return false;
}

bool MainWindow::mayLeavePreview()
{
    if (m_applying) return false;
    if (!previewPending()) return true;
    return QMessageBox::question(this, tr("Правки в копии"),
        tr("Привязки ещё не применены в Constructor. Отбросить изменения в копии?"),
        QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Discard;
}

void MainWindow::updateConstructorBar()
{
    if (m_constructorSession.isEmpty()) return;
    const bool pending = previewPending();
    const auto* links = activeBindings();
    m_constructorStatus->parentWidget()->setVisible(m_pages->currentIndex() == Bindings
        || m_engineering->isChecked() || pending
        || links->hasUnsavedChanges() || !m_applyMessage.isEmpty());
    const auto& frame = m_bridge->latestSnapshot();
    const bool preview = activeView()->scenePath() == m_previewScene
        && links->currentFilePath() == SceneFile::bindingsPath(QFileInfo(m_previewScene));
    const auto problems = preview && frame.sourceCount()
        ? links->validate(activeView(), frame) : QStringList{};
    const bool ready = preview && pending && !m_applying && !links->hasUnsavedChanges()
        && !m_loading && frame.sourceCount() && m_catalogError.isEmpty() && problems.isEmpty();
    m_applyToConstructor->setEnabled(ready);
    m_constructorStatus->setText(m_applying ? tr("Проверяем исходную сцену…")
        : !preview ? tr("Применение доступно только для исходной копии F6.")
        : links->hasUnsavedChanges() ? tr("Сначала сохраните привязку в копии.")
        : !m_applyMessage.isEmpty() ? m_applyMessage
        : !problems.isEmpty() ? tr("Ошибок %1 · %2. Откройте «Диагностику».").arg(problems.size()).arg(problems.first())
        : !frame.sourceCount() || !m_catalogError.isEmpty() ? tr("Для проверки привязок нужна карта RMP.")
        : pending ? tr("Правки есть только в копии. Примените их к исходному проекту.")
                  : tr("Работаете с копией. Сохраните изменения во вкладке «Привязки»."));
    m_constructorStatus->setToolTip(problems.join('\n'));
}

void MainWindow::applyToConstructor()
{
    updateConstructorBar();
    if (m_constructorSession.isEmpty() || !m_applyToConstructor->isEnabled()) return;
    const auto data = SceneFile::encodeBindings(activeBindings()->bindings());
    const auto request = QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() + '\n';
    m_applying = true;
    updateConstructorBar();
    auto* socket = new QLocalSocket(this);
    const auto finish = [this, socket, data](const QString& error) {
        socket->disconnect(this);
        socket->deleteLater();
        m_applying = false;
        if (error.isEmpty()) m_appliedBindings = data;
        m_applyMessage = !error.isEmpty() ? error : previewPending() ? QString()
            : tr("Применено в Constructor · %1").arg(QFileInfo(m_previewScene).fileName());
        updateConstructorBar();
    };
    connect(socket, &QLocalSocket::connected, this, [socket, request] { socket->write(request); });
    connect(socket, &QLocalSocket::readyRead, this, [socket, finish] {
        if (!socket->canReadLine()) return;
        const auto reply = QJsonDocument::fromJson(socket->readLine());
        finish(reply.object().value("error").isString() ? reply.object().value("error").toString()
                                : tr("Неверный ответ Constructor. Проверьте проект."));
    });
    connect(socket, &QLocalSocket::errorOccurred, this, [finish] {
        finish(tr("Нет ответа Constructor. Проверьте проект или сохраните копию через «Проект»."));
    });
    QTimer::singleShot(5000, socket, [finish] { finish(tr("Нет подтверждения. Проверьте привязки в Constructor.")); });
    socket->connectToServer(m_constructorSession);
}

void MainWindow::updateStatus()
{
    const bool expanded = m_engineering->isChecked();
    const bool panel = m_pages->currentIndex() == Panel;
    const auto mode = m_bridge->operatingMode();
    const bool sim = mode == Mode::Simulation;
    const bool isolated = testSource();
    const auto& snap = m_bridge->latestSnapshot();
    const bool available = !m_connected && !m_connecting;
    const bool loaded = !activeView()->scenePath().isEmpty();
    const bool writeTarget = m_target == Mode::Write && isolated;
    m_mapFile.browse->setEnabled(available && !m_loading);
    updateConnectionSummary();
    const bool interrupted = snap.link() == ReadRanet::Link::Interrupted;
    const bool blocked = m_connected && !m_connecting && !sim && !snap.writable();
    const auto reason = snap.linkMessage();
    m_interrupt->setVisible(m_connected && snap.simulated() && !sim && panel);
    m_interrupt->setEnabled(!m_connecting);
    m_interrupt->setText(interrupted ? tr("Возобновить чтение") : tr("Имитировать обрыв"));
    const bool scenario = m_scenario->active();
    const bool recording = m_scenario->state() == PanelScenario::Recording;
    const bool paused = m_scenario->state() == PanelScenario::Paused;
    const bool finished = m_scenario->state() == PanelScenario::Finished;
    const bool canNavigate = !scenario && (!m_connecting || m_target != Mode::Write);
    const bool several = m_views->actions().size() > 1;
    m_views->menuAction()->setVisible(several);
    m_views->setEnabled(!scenario);
    m_showPanel->setVisible(several);
    m_showPanel->setEnabled(canNavigate);
    m_panelsButton->setToolTip(several
        ? tr("Панелей %1   ·   Всего привязок %2   ·   Общий режим").arg(m_views->actions().size()).arg(m_linked)
        : tr("Добавить панель, вынести в окно или открыть сценарии"));
    m_addPanel->setEnabled(available && !scenario && loaded);
    m_addPanel->setToolTip(!available ? tr("Для добавления панели отключите обмен")
        : tr("Открыть сцены Constructor в отдельных окнах с общим режимом кабины"));
    m_addProjectPanel->setEnabled(m_addPanel->isEnabled());
    m_addProjectPanel->setToolTip(m_addPanel->toolTip());
    m_panelButton->setEnabled(!scenario && activeView() == m_cabView && !m_cabView->scenePath().isEmpty());
    m_externalButton->setEnabled(m_panelButton->isEnabled());
    m_bind->setEnabled(!scenario && !m_id.isEmpty());
    const bool home = m_pages->currentIndex() == Home;
    m_sections->setEnabled(canNavigate);
    m_settings->setEnabled(canNavigate);
    m_cabins->setVisible(!home && !m_isolatedLaunch && available);
    const bool multiple = !m_panels.isEmpty();
    m_cabins->setEnabled(!m_loading && !scenario);
    m_cabins->setToolTip(multiple ? tr("Открыть другой проект кабины (.cabin) во всех окнах")
                                   : tr("Открыть другую кабину или недавний проект"));
    if (home)
        updateHome();
    const bool choosing = !m_connected && m_pages->currentIndex() == Network && m_target != Mode::Simulation;
    // Drop the previous page's controls before adding the next ones to the same row.
    m_disconnect->setVisible(m_connected && panel && !sim);
    m_disconnect->setEnabled(!m_connecting);
    m_cycle->setVisible(sim && panel);
    m_modeLabel->setVisible(loaded && choosing);
    m_bind->setVisible(expanded);
    m_source->setVisible(expanded);
    for (int page = 0; page < m_nav.size(); ++page)
        m_nav[page]->setEnabled(canNavigate && (loaded || page == Files || page == Network));
    m_nav[Network]->setText(m_connecting ? tr("Подключение…") : tr("Подключение"));
    m_viewButton->setVisible(panel);
    m_panelsButton->setVisible(panel || (several && !home && m_pages->currentIndex() != Bindings));
    m_toggle->setVisible(panel);
    if (m_pages->currentIndex() == Diagnostics)
        m_selfCheck->setContext(activeView(), m_ranetModelIndexSpinBox->value(), available && !m_loading);
    const bool project = m_pages->currentIndex() == Files;
    m_modeButton->setVisible(loaded && (panel || m_pages->currentIndex() == Network));
    m_footer->setVisible(!home && !project && (!panel || expanded) && !(multiple && m_pages->currentIndex() == Diagnostics));
    updateProject();
    const auto selectedMode = choosing ? m_target : mode;
    const bool selected = choosing || sim || m_connected;
    m_modeButton->setEnabled(!scenario && !m_connecting);
    m_modeButton->setText(selected ? m_modes[int(selectedMode)]->text() : tr("Выбрать режим"));
    m_modeButton->setIcon(selected ? m_modes[int(selectedMode)]->icon() : QIcon());
    for (int i = 0; i < m_modes.size(); ++i) {
        m_modes[i]->setChecked(selected && i == int(selectedMode));
        m_modes[i]->setEnabled(m_modeButton->isEnabled()
            && (i != int(Mode::Write) || (!m_connected ? !choosing || isolated : snap.writable() && m_writable > 0)));
    }
    m_speed->setVisible(!scenario);
    m_pause->setVisible(!scenario);
    m_step->setVisible(!scenario);
    m_openScenario->setVisible(panel && sim && !scenario);
    m_openScenario->setEnabled(available && activeView() == m_cabView && !m_cabView->channels().dynamic().isEmpty());
    m_pauseScenario->setVisible(scenario && !recording && !finished);
    m_pauseScenario->setText(paused ? tr("▶  Продолжить") : tr("Ⅱ  Пауза"));
    m_stepScenario->setVisible(paused);
    m_stopScenario->setVisible(scenario);
    m_stopScenario->setText(finished ? tr("К сценарию") : tr("■  Стоп"));
    m_feedback->setVisible(expanded || (!sim && m_connected));
    if (!sim && !m_connected)
        m_feedback->clear();
    const bool initial = m_bridge->simulationMs() == 0;
    m_pause->setText(!m_bridge->simulationPaused() ? tr("Ⅱ  Пауза")
        : initial ? tr("▶  Запустить") : tr("▶  Продолжить"));
    const auto hint = recording ? tr("Управляйте приборами в оранжевой рамке. «Стоп» откроет список действий.")
            : finished ? tr("Показан последний кадр. Вернитесь к сценарию для правки или повтора.")
            : scenario ? tr("Локальный повтор действий. Пауза позволяет пройти по одному шагу.")
            : blocked ? reason
            : choosing && writeTarget ? tr("Запись в тестовую память включится после подтверждения.")
            : choosing && m_target == Mode::Write ? tr("Сначала подключитесь для чтения. Запись включается отдельно на панели.")
            : choosing ? tr("Чтение начнётся после подтверждения подключения.")
            : sim && m_bridge->simulationPaused() ? (initial
                ? tr("Нажмите «Запустить» или меняйте показания по шагам.")
                : tr("Пауза. Нажмите «Продолжить» или «Шаг»."))
            : sim ? tr("Показания меняются автоматически на всех панелях.")
            : !m_connected ? tr("Выберите «Имитация» для проверки без стенда.")
            : mode == Mode::Read ? tr("Панель показывает поступающие сигналы. Нажатия только выбирают прибор.")
                                 : tr("Команды доступны для приборов в оранжевой рамке (%1).").arg(m_writable);
    m_modeButton->setToolTip(tr("Режим всей кабины") + "\n" + hint);
    const auto role = recording ? "error" : blocked ? (snap.hasData() ? "warning" : "error")
        : choosing ? "muted" : sim ? "simulation" : mode == Mode::Write ? "write" : m_connected ? "read" : "muted";
    const auto statusStyle = QString("color:%1; font-weight:600;").arg(m_colors.value(role).toString());
    if (m_status->styleSheet() != statusStyle)
        m_status->setStyleSheet(statusStyle);
    const auto source = snap.modelPid() ? tr("CabinaModel · тест")
        : isolated ? tr("Тестовая память") : tr("Стенд РАНЕТ");
    const auto status = home && !loaded ? QString()
            : recording ? tr("●  Запись действий · без стенда")
            : scenario ? (finished ? tr("Сценарий остановлен") : paused ? tr("Сценарий · пауза") : tr("▶  Повтор без стенда"))
            : m_connecting ? source + tr(" · подключение…")
            : choosing ? tr("○  Нет подключения")
            : blocked && snap.link() == ReadRanet::Link::Waiting ? source + tr(" · ожидание")
            : blocked && !snap.hasData() ? source + (interrupted ? tr(" · обрыв") : tr(" · нет данных"))
            : blocked ? source + tr(" · запись отключена")
            : sim ? (m_bridge->simulationPaused() ? tr("Ⅱ  Имитация · пауза") : tr("●  Имитация · без стенда"))
            : !m_connected ? tr("○  Нет подключения")
                           : source + (mode == Mode::Write ? tr(" · запись") : tr(" · чтение"));
    m_status->setText(panel && sim && !scenario && !m_connecting ? QString() : status);
    m_status->setToolTip(reason.isEmpty() ? status : reason);
    const auto bindingPath = activeBindings()->currentFilePath();
    const auto file = QFileInfo(bindingPath).fileName();
    const bool temporary = !m_previewScene.isEmpty() && bindingPath == SceneFile::bindingsPath(QFileInfo(m_previewScene));
    const auto warning = temporary && m_constructorSession.isEmpty()
        ? tr("Только копия  ·  для возврата сохраните сцену до F6  ·  экспорт в «Проекте»     ") : QString();
    m_filename->setText(warning + tr("%1   ·   %2%3")
            .arg(file.isEmpty() ? tr("Привязки") : file)
            .arg(activeBindings()->bindings().size())
            .arg(activeBindings()->hasUnsavedChanges() ? "  *" : ""));
    const bool preview = !m_previewScene.isEmpty() && (m_cabView->scenePath() == m_previewScene
        || (m_cabView->scenePath().isEmpty() && activeView()->scenePath() == m_previewScene));
    const auto context = preview ? tr(" · КОПИЯ ИЗ CONSTRUCTOR") : QString();
    setWindowTitle(home ? tr("Cabina Viewer — Выберите кабину")
        : (loaded ? "Cabina Viewer — " + m_title->text() : QStringLiteral("Cabina Viewer"))
          + context + " · " + status.toUpper());
    for (auto* window : m_panels)
        window->setCabinStatus(status, m_cabView->scenePath().isEmpty() && !scenario);
}

void MainWindow::rebuildComponents()
{
    m_views->clear();
    QAction* selected = nullptr;
    for (const auto& item : m_bridge->cabViewsForUi()) {
        const auto info = item.toMap();
        const auto path = info["scenePath"].toString();
        if (path.isEmpty())
            continue;
        auto* entry = m_views->addAction(QFileInfo(path).fileName());
        entry->setToolTip(QDir::toNativeSeparators(path));
        entry->setData(info["name"]);
        entry->setCheckable(true);
        if (!selected || entry->data().toString() == m_viewName)
            selected = entry;
    }
    if (selected)
        selected->setChecked(true);
    m_viewName = selected ? selected->data().toString() : QStringLiteral("Main View");
    auto* view = activeView();
    if (m_pages->currentIndex() == Diagnostics)
        m_inspector->setView(view, m_views->actions().size() > 1);
    const bool empty = m_cabView->scenePath().isEmpty();
    m_return->setVisible(empty && !m_panels.isEmpty());
    updateZoomLabel();
    m_cabView->setVisible(!empty || m_panels.isEmpty());
    const auto titlePath = empty ? view->scenePath() : m_cabView->scenePath();
    const auto scene = QFileInfo(titlePath).completeBaseName();
    const auto title = scene == "Su27" ? tr("Су-27УБ") : scene.isEmpty() ? "Cabina Viewer" : scene;
    m_title->setText(m_title->fontMetrics().elidedText(title, Qt::ElideMiddle, m_title->maximumWidth()));
    m_title->setToolTip(QDir::toNativeSeparators(titlePath));
    const QSignalBlocker selecting(m_components);
    m_components->setRowCount(0);
    QHash<QString, QStringList> signalsById;
    for (const auto& binding : activeBindings()->bindings())
        signalsById[binding.objectId] << binding.sourceName;
    QStringList ids;
    QSet<QString> seen;
    for (const auto& ch : view->channels().dynamic()) {
        if (!seen.contains(ch.id)) {
            seen.insert(ch.id);
            ids << ch.id;
        }
    }
    const QStringList first { "Su30LandingGear_1", "Su30Clock_1", "Su30RudderTrimToggle_1",
        "Su30YellowToggle3_1", "Simple_btn_2" };
    for (auto it = first.crbegin(); it != first.crend(); ++it)
        if (ids.removeOne(*it))
            ids.prepend(*it);
    for (const auto& id : ids) {
        const int row = m_components->rowCount();
        m_components->insertRow(row);
        auto* name = new QTableWidgetItem(view->componentTitle(id));
        name->setData(Qt::UserRole, id);
        QStringList terms { name->text(), id, view->componentCaption(id) };
        terms.removeAll(QString());
        terms.append(signalsById.value(id));
        name->setData(Qt::UserRole + 1, terms.join(" · "));
        m_components->setItem(row, 0, name);
        auto* value = new QTableWidgetItem;
        value->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_components->setItem(row, 1, value);
    }
    filterComponents();
    m_count->setText(tr("Компонентов %1   ·   Свойств %2").arg(ids.size()).arg(view->channels().dynamic().size()));
    selectComponent(ids.contains(m_id) ? m_id : ids.value(0), ids.contains(m_id) ? m_key : QString());
    view->setMarkers(m_mark->isChecked());
    updateAccess();
}

void MainWindow::filterComponents()
{
    const auto query = m_search->text().trimmed();
    const auto* view = activeView();
    int count = 0;
    for (int i = 0; i < m_components->rowCount(); ++i) {
        auto* item = m_components->item(i, 0);
        const auto id = item->data(Qt::UserRole).toString();
        const bool write = view->writable(id);
        const auto terms = item->data(Qt::UserRole + 1).toString();
        const bool match = (!m_commandsOnly->isChecked() || write)
            && terms.contains(query, Qt::CaseInsensitive);
        const auto title = view->componentTitle(id);
        item->setToolTip(m_engineering->isChecked() ? terms : title);
        item->setText(write ? "●  " + title : title);
        item->setForeground(write ? QBrush(QColor(m_colors["write"].toString())) : QBrush());
        m_components->setRowHidden(i, !match);
        count += match;
    }
    m_total->setText(query.isEmpty() && !m_commandsOnly->isChecked() ? QString::number(count)
                                    : tr("%1 из %2").arg(count).arg(m_components->rowCount()));
    m_noResults->setVisible(!count && (!query.isEmpty() || m_commandsOnly->isChecked()));
}

void MainWindow::updateZoomLabel()
{
    m_viewButton->setText(tr("Вид  ·  %1%").arg(activeView()->zoomPercent()));
}

void MainWindow::selectComponent(const QString& id, const QString& property)
{
    auto* view = activeView();
    m_id = id;
    m_bridge->clearHighlights();
    if (!id.isEmpty())
        view->highlightObject(id);
    m_property->clear();
    for (const auto& ch : view->channels().dynamic())
        if (ch.id == id)
            m_property->addItem(ch.title, ch.key);
    if (!property.isEmpty() && m_property->findData(property) < 0)
        m_property->addItem(property, property);
    m_property->setCurrentIndex(qMax(0, m_property->findData(property)));
    m_key = m_property->currentData().toString();
    if (auto* panel = qobject_cast<SceneWindow*>(view->window()))
        panel->setSelection(id, m_key);
    m_selection->setText(id.isEmpty() ? tr("Выберите прибор") : view->componentTitle(id));
    m_property->setVisible(m_property->count() > 1);
    m_bind->setEnabled(!m_scenario->active() && !id.isEmpty());
    m_focus->setEnabled(!id.isEmpty());
    for (int row = 0; row < m_components->rowCount(); ++row)
        if (m_components->item(row, 0)->data(Qt::UserRole).toString() == id) {
            m_components->selectRow(row);
            m_components->scrollToItem(m_components->item(row, 0));
            break;
        }
    refreshValues();
}

void MainWindow::refreshInstrumentList(SimplifiedCabView* view)
{
    QHash<QString, QString> values;
    values.reserve(m_components->rowCount());
    for (const auto& ch : view->channels().dynamic()) {
        if (ch.id == m_id && ch.key != m_key)
            continue;
        if (values.contains(ch.id))
            continue;
        auto* obj = view->objectById(ch.id);
        if (!obj)
            continue;
        const auto value = ch.label(obj->property(ch.key.toUtf8()));
        values.insert(ch.id, value);
    }
    for (int i = 0; i < m_components->rowCount(); ++i) {
        const auto value = values.value(m_components->item(i, 0)->data(Qt::UserRole).toString());
        auto* cell = m_components->item(i, 1);
        if (cell->text() != value) {
            cell->setText(value);
            cell->setToolTip(value);
        }
    }
}

void MainWindow::refreshValues()
{
    for (auto* window : m_panels)
        window->refreshSelection();
    if (m_pages->currentIndex() == Bindings) {
        m_bindingEditor->refreshValue();
        return;
    }
    if (m_pages->currentIndex() != Panel)
        return;
    auto* view = activeView();
    if (m_scenario->active()) {
        m_feedback->setText(m_scenario->progress());
        // Follow playback at the existing UI refresh rate, even for dense rotary input.
        if (m_scenario->played() > m_followedStep) {
            m_followedStep = m_scenario->played();
            const auto& step = m_scenario->steps().at(m_followedStep - 1);
            if (m_id != step.id || m_key != step.key) {
                m_search->clear();
                selectComponent(step.id, step.key);
                return;
            }
        }
    } else if (m_bridge->operatingMode() == Mode::Simulation) {
        m_feedback->setText(m_engineering->isChecked()
            ? tr("Шаг %1   ·   %2   ·   Ctrl + колесо для масштаба")
                .arg(m_bridge->simulationMs() / 1000 + 1)
                .arg(m_bridge->simulationPaused() ? tr("пауза") : tr("автоматически")) : QString());
    }
    const auto& snapshot = m_bridge->latestSnapshot();
    const bool stale = m_connected && !snapshot.hasData() && m_bridge->operatingMode() != Mode::Simulation;
    const auto* channel = view->channels().find(m_id, m_key);
    const bool expanded = m_engineering->isChecked();
    m_selection->setToolTip(expanded ? m_id : m_selection->text());
    m_property->setToolTip(expanded ? m_key : m_property->currentText());
    if (!m_side->isHidden())
        refreshInstrumentList(view);
    const auto* object = view->objectById(m_id);
    const auto value = object && !m_key.isEmpty() ? object->property(m_key.toUtf8()) : QVariant();
    const auto current = channel ? channel->label(value) : value.toString();
    const auto caption = stale ? tr("Последнее значение")
        : m_property->count() > 1 ? tr("На панели") : tr("Состояние");
    m_value->setText(caption + "  ·  " + (current.isEmpty() ? tr("—") : current));
    m_value->setToolTip(m_value->text());
    const auto b = activeBindings()->frameBinding(*view, snapshot, m_id, m_key);
    const auto meta = snapshot.sourceInfo(b.sourceName);
    auto purpose = view->componentCaption(m_id);
    if (purpose.isEmpty()) {
        // ModelKab descriptions append code tables after ':' and numeric ranges in brackets.
        // Keep the full signal description in the engineering tooltip.
        purpose = meta["description"].toString().section(':', 0, 0).section('[', 0, 0).simplified();
    }
    if (purpose.isEmpty() && channel)
        purpose = channel->title;
    m_purpose->setText(purpose);
    m_purpose->setToolTip(purpose);
    m_purpose->setVisible(!purpose.isEmpty());
    const auto mode = m_bridge->operatingMode();
    const bool test = snapshot.modelPid() && b.sourceName.startsWith("SIM/");
    const auto raw = meta.isEmpty() ? QVariant() : snapshot.readValue(b.sourceName);
    const auto command = view->commandHint(m_id, m_key);
    const bool demo = mode == Mode::Simulation;
    const bool validSignal = !demo && m_connected && !stale && raw.isValid()
        && activeBindings()->issue(b, view, snapshot).isEmpty();
    // A read-only dial can share an instrument with writable buttons.
    const bool otherControls = mode == Mode::Write && command.isEmpty() && view->writable(m_id);
    m_signal->setText(demo ? tr("Без стенда · локально")
        : m_connecting ? tr("Переключение…")
        : !m_connected ? tr("Нет подключения")
        : stale ? tr("Нет свежих данных")
        : b.sourceName.isEmpty() ? tr("Сигнал не назначен")
        : !validSignal ? tr("Проверьте привязку")
        : otherControls ? tr("Сигнал получен · только чтение")
        : tr("Сигнал получен"));
    m_signal->setVisible(!m_id.isEmpty());
    m_action->setText(m_scenario->active() ? (!command.isEmpty() ? command : tr("Сценарий · только просмотр"))
            : mode == Mode::Simulation
            ? (m_bridge->simulationPaused() ? tr("Пауза  ·  «Шаг» меняет показания")
                                             : tr("Показания меняются автоматически"))
            : stale ? tr("Дождитесь восстановления связи")
            : !m_connected ? tr("Выберите режим работы")
            : otherControls ? view->commandHint(m_id)
            : !validSignal ? tr("Нет данных для этого свойства")
            : !command.isEmpty() ? command
            : mode == Mode::Write ? tr("Команда для этого прибора недоступна")
                                  : tr("Режим чтения · без команд"));
    m_action->setVisible(!m_id.isEmpty());
    const auto tone = stale ? "error" : otherControls || !command.isEmpty() ? "write"
        : mode == Mode::Simulation ? "simulation" : "read";
    const auto style = QString("color: %1; font-weight:600;").arg(m_colors.value(tone).toString());
    if (m_action->styleSheet() != style)
        m_action->setStyleSheet(style);
    if (!expanded) {
        m_details->hide();
        return;
    }
    const QString address = meta.isEmpty() ? QString()
        : (test ? tr("   ·   %1") : tr("   ·   байт %1")).arg(meta["address"].toString());
    QString access;
    if (!b.sourceName.isEmpty()) {
        if (m_scenario->active())
            access = tr("Без обмена с РАНЕТ");
        else if (m_connected && !snapshot.writable())
            access = tr("Запись отключена");
        else if (meta.isEmpty())
            access = snapshot.sourceCount() ? tr("Нет сигнала в карте") : tr("Нужна карта RMP");
        else if (test)
            access = b.testWrite && mode == Mode::Write ? tr("Тестовая запись") : tr("Тестовое чтение");
        else if (b.testWrite)
            access = tr("Запись только в тесте");
        else
            access = b.readOnly ? tr("Только чтение") : tr("Доступна команда");
    }
    m_source->setText(b.sourceName.isEmpty() ? (m_scenario->active() ? tr("Без обмена с РАНЕТ") : tr("Нет привязки")) : access + "\n" + b.sourceName + address);
    m_source->setToolTip(meta["description"].toString());
    QString detail = raw.isValid()
        ? tr("Ячейка   %1")
              .arg(raw.metaType().id() == QMetaType::Bool ? QString::number(raw.toInt()) : raw.toString())
        : QString();
    if (!stale && b.sourceName == "tbl_gears") {
        QStringList lamps;
        for (const auto& binding : activeBindings()->bindings()) {
            const auto code = binding.sourceName;
            if (code != "lmp_ip_gear_lh" && code != "lmp_ip_gear_rh" && code != "lmp_ip_gear")
                continue;
            if (auto* obj = view->objectById(binding.objectId)) {
                const bool on = obj->property(binding.propertyName.toUtf8()).toBool();
                lamps << (on ? QString("● ") : QString("○ "))
                        + (code.endsWith("lh")        ? tr("Левая")
                                : code.endsWith("rh") ? tr("Правая")
                                                      : tr("Носовая"));
            }
        }
        if (!lamps.isEmpty())
            detail += (detail.isEmpty() ? "" : "\n") + lamps.join("   ");
    }
    m_details->setText(detail);
    m_details->setVisible(!detail.isEmpty());
}

void MainWindow::loadBindingsManually()
{
    auto settings = viewerSettings();
    QString lastDir = settings.value("lastBindingsDir", "").toString();

    QString fileName = QFileDialog::getOpenFileName(
        this, "Открыть файл привязок", lastDir, "JSON files (*.json);;All files (*.*)");

    if (fileName.isEmpty())
        return;

    if (!mayLeavePreview()) return;
    if (!m_constructorSession.isEmpty() && activeView()->scenePath() == m_previewScene) {
        // Import a working copy. Subsequent edits must never autosave to the imported file.
        BindingManager imported;
        if (!imported.loadFromJson(fileName) ||
            !imported.saveToJson(SceneFile::bindingsPath(QFileInfo(m_previewScene)))) {
            QMessageBox::critical(this, tr("Ошибка импорта привязок"), imported.lastError());
            return;
        }
        activeBindings()->swapDocument(imported);
    } else if (!activeBindings()->loadFromJson(fileName)) {
        showBindingsError(tr("Не удалось открыть привязки."), fileName);
        return;
    }
    m_projectFile.clear();
    settings.setValue("lastBindingsDir", QFileInfo(fileName).absolutePath());
    rebuildComponents();
}
void MainWindow::exportBindingsAs()
{
    auto settings = viewerSettings();
    QString lastDir = settings.value("lastBindingsDir", "").toString();

    QString fileName = QFileDialog::getSaveFileName(
        this, "Сохранить привязки", lastDir, "JSON files (*.json);;All files (*.*)");

    if (fileName.isEmpty())
        return;

    if (!fileName.endsWith(".json", Qt::CaseInsensitive)) {
        fileName += ".json";
    }

    const bool copy = !m_constructorSession.isEmpty() && activeView()->scenePath() == m_previewScene;
    const bool ok = copy ? activeBindings()->exportCopy(fileName) : activeBindings()->saveToJson(fileName);

    if (ok) {
        if (!copy) m_projectFile.clear();
        settings.setValue("lastBindingsDir", QFileInfo(fileName).absolutePath());
        qDebug() << "Bindings saved as:" << fileName;
    } else {
        showBindingsError(tr("Не удалось сохранить привязки."), fileName);
    }
}

void MainWindow::showBindingsError(const QString& action, const QString& filePath)
{
    const QString path = filePath.isEmpty() ? tr("не выбран") : QDir::toNativeSeparators(filePath);
    QMessageBox::critical(this, tr("Ошибка привязок"),
        tr("%1\nФайл: %2\n%3\nРабочие привязки сохранены в памяти.")
            .arg(action, path, activeBindings()->lastError()));
}

void MainWindow::saveBindings()
{
    const QString path = activeBindings()->currentFilePath();
    if (!activeBindings()->save())
        showBindingsError(tr("Не удалось сохранить привязки."), path);
}

void MainWindow::choosePanels()
{
    const auto paths = QFileDialog::getOpenFileNames(this, tr("Добавить панели из Constructor"),
        QFileInfo(activeView()->scenePath()).absolutePath(), tr("Сцены Constructor (*.json)"));
    for (const auto& path : paths)
        openPanel(path);
}

SceneWindow* MainWindow::openPanel(const QString& filePath)
{
    if (m_scenario->active() || m_connected || m_connecting || filePath.isEmpty())
        return nullptr;
    const QFileInfo file(filePath);
    if (file == QFileInfo(m_cabView->scenePath())) {
        m_viewName = "Main View";
        rebuildComponents();
        showPage(Panel);
        return nullptr;
    }
    auto* window = createPanelWindow(file.absoluteFilePath());
    if (!window) return nullptr;
    if (m_cabView->scenePath().isEmpty())
        m_viewName = window->viewName();
    if (window->bindingManager()->bindings().isEmpty() && testSource())
        m_separateModel->setChecked(true);
    m_search->clear();
    rebuildComponents();
    showPage(Panel);
    if (window->isMinimized()) window->showNormal();
    window->raise();
    window->activateWindow();
    return window;
}

SceneWindow* MainWindow::createPanelWindow(const QString& scenePath, bool transfer)
{
    for (auto* panel : m_panels)
        if (QFileInfo(panel->scenePath()) == QFileInfo(scenePath))
            return panel;
    auto* window = preparePanel(scenePath, transfer ? m_cabView->componentLibraryPath()
        : libraryForScene(QFileInfo(scenePath), m_library.libraryPath()), {}, transfer);
    if (!window)
        return nullptr;
    const auto key = QString::fromUtf8(scenePath.toUtf8().toBase64());
    const auto geometry = viewerSettings().value("panelWindows/" + key + "/geometry").toByteArray();
    if (!geometry.isEmpty())
        window->restoreGeometry(geometry);
    m_projectFile.clear();
    attachPanel(window);
    return window;
}

SceneWindow* MainWindow::preparePanel(const QString& scene, const QString& library,
                                      const QString& bindings, bool transfer)
{
    auto* window = new SceneWindow(QString("External View %1").arg(++m_externalSceneCounter));
    window->setPalette(palette());
    window->setStyleSheet(styleSheet());
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setBridge(m_bridge);
    bindViewSettings(window->cabView());
    window->cabView()->setComponentLibraryPath(library);
    const bool ok = transfer ? window->loadScene(scene, m_bridge->bindingsForView(m_cabView))
        : window->cabView()->loadJsonScene(scene, window->bindingManager(), bindings);
    if (!ok) {
        delete window;
        return nullptr;
    }
    return window;
}

void MainWindow::attachPanel(SceneWindow* window)
{
    m_panels.append(window);
    connect(window, &QObject::destroyed, this, [this, window] {
        if (m_panels.removeOne(window))
            m_projectFile.clear();
    });

    m_bridge->addCabView(window->cabView(), window->viewName(), window->bindingManager());

    connect(window, &SceneWindow::returnRequested, this, [this, window] { returnPanel(window); });
    connect(
        window, &SceneWindow::editRequested, this, [this, window](const QString& id, const QString& prop) {
            m_viewName = window->viewName();
            rebuildComponents();
            selectComponent(id, prop);
            openBindingEditor();
            raise();
            activateWindow();
        });
    window->installEventFilter(this);
    window->setAttribute(Qt::WA_QuitOnClose, false);
    window->show();
}

void MainWindow::openCurrentSceneAsPanelWindow()
{
    if (m_scenario->active())
        return;
    if (m_cabView->scenePath().isEmpty()) {
        qDebug() << "No scene loaded";
        return;
    }

    SceneWindow* window = createPanelWindow(m_cabView->scenePath(), true);

    if (!window)
        return;

    m_cabView->clearScene();
    m_viewName = window->viewName();
    rebuildComponents();
    showPage(Panel);
}

QString MainWindow::demoScene() const
{
    if (m_library.libraryPath().isEmpty())
        return {};
    return QFileInfo(QDir(m_library.libraryPath()), "../confJson/Su27.json").canonicalFilePath();
}

void MainWindow::updateHome()
{
    const bool ready = !m_loading && !m_connecting && !m_connected;
    const QFileInfo demoFile(demoScene());
    const bool demo = demoFile.isFile();
    m_homeHint->setText(!ready ? tr("Подождите, пока Viewer подготовит файлы.")
        : !demo ? tr("Для имитации выберите библиотеку с комплектной сценой Су-27УБ в разделе «Проект».")
                : tr("Для первого знакомства подключение к стенду не требуется."));
    m_demo->setEnabled(ready && demo);
    m_openCabin->setEnabled(ready);
    const auto paths = recentScenes();
    m_recentEmpty->setVisible(paths.isEmpty());
    for (int i = 0; i < m_recent.size(); ++i) {
        auto* entry = m_recent[i];
        const auto path = paths.value(i);
        entry->setVisible(!path.isEmpty());
        if (path.isEmpty())
            continue;
        const QFileInfo file(path);
        const auto folder = file.absoluteDir().dirName();
        const auto title = file == demoFile ? tr("Су-27УБ") : file.completeBaseName();
        const auto caption = folder.isEmpty() ? title : title + "     ·     " + folder;
        entry->setText(entry->fontMetrics().elidedText(caption, Qt::ElideMiddle, 670)
                           .replace('&', "&&"));
        entry->setToolTip(QDir::toNativeSeparators(path));
        entry->setProperty("scenePath", path);
        entry->setEnabled(ready);
    }
}

void MainWindow::rememberCabin(const QString& path)
{
    if (m_isolatedLaunch) return;
    const QFileInfo file(path);
    auto recent = recentScenes();
    recent.removeAll(file.absoluteFilePath());
    recent.prepend(file.absoluteFilePath());
    auto settings = viewerSettings();
    settings.setValue(kRecentScenes, recent.mid(0, m_recent.size()));
    settings.setValue("lastSceneDir", file.absolutePath());
}

void MainWindow::openCabin(const QString& path)
{
    if (path.endsWith(".cabin", Qt::CaseInsensitive)) {
        const auto error = loadCabinProject(path);
        if (!error.isEmpty())
            QMessageBox::warning(this, tr("Открытие кабины"), error);
        return;
    }
    if (m_isolatedLaunch || m_connected || m_connecting || m_loading || !m_panels.isEmpty())
        return;
    const QFileInfo scene(path);
    if (!scene.isFile()) {
        updateHome();
        m_homeHint->setText(tr("Файл кабины не найден. Выберите его заново."));
        return;
    }
    if (m_bridge->bindingsForView(m_cabView)->hasUnsavedChanges()) {
        showPage(Files);
        QMessageBox::information(this, tr("Правки привязок"),
            tr("Сохраните изменения привязок перед открытием другой кабины."));
        return;
    }
    const auto library = libraryForScene(scene, m_library.libraryPath());
    if (!ComponentLibrarySettings::isLibrary(library)) {
        showPage(Files);
        return;
    }
    const auto previous = m_cabView->componentLibraryPath();
    m_cabView->setComponentLibraryPath(library);
    if (!loadScene(scene.absoluteFilePath())) {
        m_cabView->setComponentLibraryPath(previous);
        return;
    }
    const QFileInfo map(scene.absoluteDir(), scene.completeBaseName() + ".rmp");
    QStringList maps;
    if (map.isFile())
        maps << map.absoluteFilePath();
    else if (scene == QFileInfo(demoScene()))
        maps << ":/debug/import/ModelKab.rmp";
    m_testSource->setChecked(true);
    m_separateModel->setChecked(activeBindings()->bindings().isEmpty());
    loadMaps(maps, true);
    m_bridge->resetSimulation();
    requestMode(Mode::Simulation);
}

void MainWindow::onLoadJson()
{
    auto settings = viewerSettings();

    QString lastDir = settings.value("lastSceneDir", "").toString();

    QString fileName = QFileDialog::getOpenFileName(
        this, tr("Открыть кабину или сцену"), lastDir,
        tr("Кабины и сцены (*.cabin *.json);;Кабины Viewer (*.cabin);;Сцены Constructor (*.json)"));

    if (fileName.isEmpty())
        return;

    if (m_pages->currentIndex() == Home || fileName.endsWith(".cabin", Qt::CaseInsensitive)) {
        openCabin(fileName);
    } else if (mayLeavePreview() && loadScene(fileName)) {
        showPage(Files);
    }
}

bool MainWindow::loadScene(const QString& filePath)
{
    for (auto* panel : m_panels)
        if (QFileInfo(panel->scenePath()) == QFileInfo(filePath)) {
            panel->raise();
            panel->activateWindow();
            return false;
        }
    if (m_scenario->active() || !m_scenarioEditor->mayDiscard())
        return false;
    if (!m_cabView->loadJsonScene(filePath, m_bridge->bindingsForView(m_cabView)))
        return false;

    m_scenario->reset();
    m_projectFile.clear();
    rememberCabin(filePath);
    m_viewName = "Main View";
    if (m_bridge->bindingsForView(m_cabView)->bindings().isEmpty() && testSource())
        m_separateModel->setChecked(true);
    m_search->clear();
    rebuildComponents();
    return true;
}

void MainWindow::returnPanel(SceneWindow* window)
{
    if (!window)
        return;
    if (!m_cabView->scenePath().isEmpty()) {
        QMessageBox::information(this, tr("Возврат панели"), tr("Основное окно уже занято другой сценой."));
        return;
    }
    m_cabView->setComponentLibraryPath(window->cabView()->componentLibraryPath());
    if (!m_cabView->loadJsonScene(window->scenePath()))
        return;
    m_bridge->removeCabView(window->cabView());
    m_bridge->bindingsForView(m_cabView)->swapDocument(*window->bindingManager());
    window->close();
    m_viewName = "Main View";
    rebuildComponents();
    showPage(Panel);
    raise();
    activateWindow();
}
void MainWindow::saveSession()
{
    if (m_isolatedLaunch)
        return;
    auto settings = viewerSettings();

    settings.setValue("session/cabinProject", m_projectFile);
    settings.setValue("session/rmpPaths", m_loadedRmpPaths);
    settings.setValue("session/mainScenePath", m_cabView->scenePath());
    QStringList panelPaths;
    for (const auto& value : m_bridge->cabViewsForUi()) {
        const auto view = value.toMap();
        if (m_bridge->cabViewByName(view["name"].toString()) != m_cabView) {
            const QString path = view["scenePath"].toString();
            if (!path.isEmpty() && !panelPaths.contains(path))
                panelPaths.append(path);
        }
    }
    settings.setValue("session/panelScenePaths", panelPaths);
    settings.setValue(kRanetMemoryNameKey, m_ranetMemoryNameEdit->text().trimmed());
    settings.setValue(kRanetModelIndexKey, m_ranetModelIndexSpinBox->value());

    qDebug() << "QSettings file:" << settings.fileName();

    qDebug() << "Session saved";
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Close && qobject_cast<SceneWindow*>(watched)
        && static_cast<SceneWindow*>(watched)->scenePath() == m_previewScene
        && m_cabView->scenePath() != m_previewScene
        && !mayLeavePreview()) {
        event->ignore();
        return true;
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    m_scenario->stop();
    if (!m_scenarioEditor->mayDiscard() || !mayLeavePreview()) {
        event->ignore();
        return;
    }
    m_selfCheck->stop();
    saveSession();
    for (auto* panel : m_panels)
        panel->hide();
    QMainWindow::closeEvent(event);
}
void MainWindow::restoreSession()
{
    restoreRanetConnectionSettings();

    auto settings = viewerSettings();

    const auto project = settings.value("session/cabinProject").toString();
    if (!project.isEmpty()) {
        const auto error = loadCabinProject(project);
        if (!error.isEmpty())
            QMessageBox::warning(this, tr("Восстановление кабины"), error);
        return;
    }
    const auto paths = settings.value("session/rmpPaths").toStringList();
    QString mainScenePath = settings.value("session/mainScenePath").toString();
    QStringList panelScenePaths = settings.value("session/panelScenePaths").toStringList();

    if (!paths.isEmpty())
        loadMaps(paths);
    // 2. Restore Main Scene
    if (QFileInfo(mainScenePath).isFile()) {
        m_cabView->setComponentLibraryPath(libraryForScene(QFileInfo(mainScenePath), m_library.libraryPath()));
        loadScene(mainScenePath);
    }

    // 3. Restore Panel Windows
    for (const QString& scenePath : panelScenePaths) {
        createPanelWindow(scenePath);
    }

    qDebug() << "Session restored";
}

void MainWindow::restoreRanetConnectionSettings()
{
    auto settings = viewerSettings();

    QString memoryName = settings.value(kRanetMemoryNameKey, kDefaultRanetMemoryName).toString().trimmed();
    if (memoryName.isEmpty())
        memoryName = kDefaultRanetMemoryName;

    bool modelIndexOk = false;
    const int savedModelIndex = settings.value(kRanetModelIndexKey, MODEL_INDEX_KAB).toInt(&modelIndexOk);
    const int modelIndex = modelIndexOk && savedModelIndex >= 0 && savedModelIndex < MaxModelCount
        ? savedModelIndex
        : MODEL_INDEX_KAB;

    const QSignalBlocker memoryNameBlocker(m_ranetMemoryNameEdit);
    const QSignalBlocker modelIndexBlocker(m_ranetModelIndexSpinBox);
    m_ranetMemoryNameEdit->setText(memoryName);
    m_ranetModelIndexSpinBox->setValue(modelIndex);
}

void MainWindow::selectComponentLibrary()
{
    const QString startPath = m_library.libraryPath().isEmpty() ? QCoreApplication::applicationDirPath()
                                                                : m_library.libraryPath();
    const QString path = QFileDialog::getExistingDirectory(
        this, "Библиотека компонентов", startPath, QFileDialog::ShowDirsOnly);
    if (path.isEmpty())
        return;
    if (!m_library.setLibraryPath(path)) {
        QMessageBox::warning(this, tr("Не удалось выбрать библиотеку"),
            tr("Выберите папку ComponentLibrary с каталогами common_qml и elements. Проверьте доступ к настройкам."));
        return;
    }
    m_projectFile.clear();
    // Re-selecting the shared library after a local override emits no libraryPathChanged.
    m_cabView->setComponentLibraryPath(m_library.libraryPath());
    updateProject();
}
