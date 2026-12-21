#include "mainwindow.h"
#include "simplifielcabview.h"
#include "bindingeditorwidget.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <QDebug>
#include <QSettings>
#include <QFileInfo>
#include <QTimer>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDir>
#include <QThread>
#include <QMetaObject>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QSignalBlocker>
#include <QMessageBox>

namespace {
const QString kDefaultRanetMemoryName =
    QStringLiteral("RaNETFileMappingObject");
const QString kRanetMemoryNameKey =
    QStringLiteral("ranet/commonMemoryName");
const QString kRanetModelIndexKey =
    QStringLiteral("ranet/modelIndex");
}

MainWindow::MainWindow(QWidget *parent, const QString& simulationRmp)
    : QMainWindow(parent)
    , m_simulationRmp(simulationRmp)
    , m_cabView(nullptr)
    , m_selectedObject(nullptr)
{
    setupUi();
    setupMainView();

    setWindowTitle("Cabina Viewer");
    resize(1200, 800);

    setupRanet();
    setupWorkflowConnections();

    if (m_simulationRmp.isEmpty()) {
        restoreSession();
        return;
    }
    setWindowTitle(tr("Cabina Viewer — Су-27 · ИМИТАЦИЯ"));
    m_ranetMemoryNameEdit->setText(tr("Су-27 · центральная панель · локальная имитация"));
    m_ranetMemoryNameEdit->setReadOnly(true);
    m_ranetModelIndexSpinBox->setReadOnly(true);
    m_btnLoadRmp->setEnabled(false);
    m_rmpPathLabel->setText("RMP: " + m_simulationRmp);
    const QDir scenes(QDir(m_library.libraryPath()).absoluteFilePath("../confJson"));
    if (!scenes.exists("Su27.bindings.json")
        || !loadScene(QDir::cleanPath(scenes.absoluteFilePath("Su27.json")))) {
        m_ranetStatusLabel->setText(tr("Проверьте Su27.json и Su27.bindings.json в confJson"));
        m_ranetConnectionButton->setEnabled(false);
        return;
    }
    toggleRanetConnection();
}


MainWindow::~MainWindow()
{
    if (!m_ranetThread) {
        return;
    }

    if (m_ranetThread->isRunning()) {
        if (m_readRanet) {
            QMetaObject::invokeMethod(
                m_readRanet,
                &ReadRanet::disconnectFromRanet,
                Qt::BlockingQueuedConnection
                );
        }

        m_ranetThread->quit();

        if (!m_ranetThread->wait(3000)) {
            qWarning()
            << "RaNET thread did not stop within 3000 ms";

            m_ranetThread->wait();
        }
    }
}


void MainWindow::setupUi()
{
    setStyleSheet(R"(
        QMainWindow, BindingEditorWidget { background-color: #1e1e1e; }
        QToolBar { background-color: #2b2b2b; border: none; padding: 4px; spacing: 6px; }
        QToolButton { color: #eeeeee; padding: 6px 10px; border-radius: 4px; }
        QToolButton:hover { background-color: #454c54; }
        QToolButton:pressed { background-color: #2767a8; }
        QPushButton {
            background-color: #3c3c3c;
            color: #ffffff;
            border: 1px solid #555555;
            border-radius: 4px;
            padding: 6px 12px;
            min-height: 20px;
        }
        QPushButton:enabled:hover { background-color: #4a4a4a; }
        QPushButton:enabled:pressed { background-color: #2a2a2a; }
        QPushButton:focus { border-color: #73b7ff; }
        QPushButton:disabled {
            background-color: #292c30;
            color: #92979e;
            border-color: #3d4248;
        }
        QLabel { color: #cccccc; }
        QLineEdit,
        QSpinBox,
        QComboBox {
            background-color: #2d2d2d;
            color: #ffffff;
            border: 1px solid #555555;
            border-radius: 4px;
            padding: 5px;
            min-height: 20px;
        }
        QLineEdit:focus,
        QSpinBox:focus,
        QComboBox:focus { border-color: #73b7ff; }

        QLineEdit:disabled,
        QSpinBox:disabled,
        QComboBox:disabled {
            background-color: #252525;
            color: #777777;
        }
        QListWidget {
            background-color: #2d2d2d;
            color: #cccccc;
            border: 1px solid #555555;
            outline: none;
        }
        QListWidget::item:selected { background-color: #4a6a8a; }
        QListWidget::item:hover { background-color: #3a5a7a; }
    )");

    QWidget* central = new QWidget(this);
    setCentralWidget(central);

    QVBoxLayout* layout = new QVBoxLayout(central);
    layout->setSpacing(8);
    layout->setContentsMargins(8, 8, 8, 8);
    QHBoxLayout* ranetLayout = new QHBoxLayout();

    QLabel* memoryNameLabel =
        new QLabel("RaNET memory:", this);

    m_ranetMemoryNameEdit = new QLineEdit(this);
    m_ranetMemoryNameEdit->setText(kDefaultRanetMemoryName);
    m_ranetMemoryNameEdit->setMinimumWidth(240);
    m_ranetMemoryNameEdit->setPlaceholderText(
        QStringLiteral("CommonMemoryName")
        );

    QLabel* modelIndexLabel =
        new QLabel("Model index:", this);

    m_ranetModelIndexSpinBox = new QSpinBox(this);
    m_ranetModelIndexSpinBox->setRange(
        0,
        MaxModelCount - 1
        );
    m_ranetModelIndexSpinBox->setValue(
        MODEL_INDEX_KAB
        );

    m_ranetConnectionButton =
        new QPushButton("Connect to RaNET", this);
    m_ranetConnectionButton->setObjectName("ranetConnection");

    m_ranetStatusLabel =
        new QLabel("● Disconnected", this);

    m_ranetStatusLabel->setStyleSheet(
        "color: #aaaaaa; font-weight: bold;"
        );

    ranetLayout->addWidget(memoryNameLabel);
    ranetLayout->addWidget(m_ranetMemoryNameEdit, 1);
    ranetLayout->addWidget(modelIndexLabel);
    ranetLayout->addWidget(m_ranetModelIndexSpinBox);
    ranetLayout->addWidget(m_ranetConnectionButton);
    ranetLayout->addWidget(m_ranetStatusLabel);

    layout->addLayout(ranetLayout);

    QHBoxLayout* operatingModeLayout = new QHBoxLayout();
    QLabel* operatingModeTitle = new QLabel("RANET SCENE MODE:", this);
    operatingModeTitle->setStyleSheet(
        "color: #ffffff; font-size: 15px; font-weight: bold;"
        );

    m_operatingModeCombo = new QComboBox(this);
    m_operatingModeCombo->setObjectName("operatingMode");
    m_operatingModeCombo->addItem(m_simulationRmp.isEmpty() ? "READ" : tr("Автопрогон"),
                                  static_cast<int>(ModelDataBridge::OperatingMode::Read));
    m_operatingModeCombo->addItem(m_simulationRmp.isEmpty() ? "WRITE" : tr("Вручную"),
                                  static_cast<int>(ModelDataBridge::OperatingMode::Write));
    m_operatingModeCombo->setCurrentIndex(0);
    m_operatingModeCombo->setMinimumWidth(160);

    m_operatingModeStatusLabel = new QLabel(
        "READ — Ranet updates component properties",
        this
        );
    m_operatingModeStatusLabel->setStyleSheet(
        "color: #7CFC98; font-size: 14px; font-weight: bold;"
        );

    operatingModeLayout->addWidget(operatingModeTitle);
    operatingModeLayout->addWidget(m_operatingModeCombo);
    operatingModeLayout->addWidget(m_operatingModeStatusLabel, 1);
    layout->addLayout(operatingModeLayout);

    m_rmpPathLabel = new QLabel("RMP: not loaded", this);
    m_scenePathLabel = new QLabel("Scene: not loaded", this);
    m_bindingsPathLabel = new QLabel("Bindings: not loaded", this);

    m_rmpPathLabel->setWordWrap(true);
    m_scenePathLabel->setWordWrap(true);
    m_bindingsPathLabel->setWordWrap(true);

    layout->addWidget(m_rmpPathLabel);
    layout->addWidget(m_scenePathLabel);
    layout->addWidget(m_bindingsPathLabel);

    QLabel* workflowLabel = new QLabel(
        "Workflow: 1) Load RMP → 2) Load Scene JSON → 3) Edit Bindings → 4) Open Panel",
        this
        );
    workflowLabel->setWordWrap(true);
    layout->addWidget(workflowLabel);

    QHBoxLayout* row1 = new QHBoxLayout();
    layout->addLayout(row1);

    m_btnLoadRmp = new QPushButton("1. Load RMP", this);
    m_btnLoadScene = new QPushButton("2. Load Scene JSON", this);
    m_btnEditBindings = new QPushButton("3. Edit Bindings", this);
    m_btnOpenPanel = new QPushButton("4. Open Panel && Clear Main", this);

    row1->addWidget(m_btnLoadRmp);
    row1->addWidget(m_btnLoadScene);
    if (m_simulationRmp.isEmpty())
        row1->addWidget(m_btnEditBindings);
    row1->addWidget(m_btnOpenPanel);

    QHBoxLayout* row2 = new QHBoxLayout();
    layout->addLayout(row2);

    m_btnExportBindings = new QPushButton("Export Bindings As...", this);
    m_btnLoadBindings = new QPushButton("Load Bindings Manually", this);
    m_btnSelectLibrary =
        new QPushButton("Component Library...", this);

    row2->addWidget(m_btnExportBindings);
    row2->addWidget(m_btnLoadBindings);
    row2->addWidget(m_btnSelectLibrary);

    row2->addWidget(new QLabel(m_simulationRmp.isEmpty() ? tr("Cockpit language") : tr("Язык панели"), this));
    m_cockpitLanguage = new QComboBox(this);
    m_cockpitLanguage->addItem(QStringLiteral("Русский"), QStringLiteral("ru"));
    m_cockpitLanguage->addItem(QStringLiteral("English"), QStringLiteral("en"));
    QSettings settings("qt_cab", "CabinaViewer");
    const QString language = settings.value("cockpitLanguage", QStringLiteral("ru")).toString();
    m_cockpitLanguage->setCurrentIndex(qMax(0, m_cockpitLanguage->findData(language)));
    connect(m_cockpitLanguage, &QComboBox::currentIndexChanged, this, [this] {
        QSettings settings("qt_cab", "CabinaViewer");
        settings.setValue("cockpitLanguage", m_cockpitLanguage->currentData());
    });
    row2->addWidget(m_cockpitLanguage);
    if (!m_simulationRmp.isEmpty()) {
        for (auto* label : {m_rmpPathLabel, m_scenePathLabel, m_bindingsPathLabel, workflowLabel})
            label->hide();
        for (auto* button : {m_btnLoadRmp, m_btnLoadScene, m_btnSelectLibrary,
                             m_btnLoadBindings, m_btnExportBindings, m_btnOpenPanel})
            button->hide();
        m_btnEditBindings->setText(tr("Привязки"));
        row2->insertWidget(0, m_btnEditBindings);
        m_signalsOnly = new QCheckBox(tr("Только каналы РАНЕТ"), this);
        m_signalsOnly->setObjectName("signalsOnly");
        m_signalsOnly->setToolTip(tr("Показать только данные из ModelKab.rmp. Память остаётся тестовой."));
        m_signalsOnly->setStyleSheet("QCheckBox { color: #e4e9ec; padding: 4px 12px; }");
        connect(m_signalsOnly, &QCheckBox::toggled, this, [this](bool checked) {
            m_cabView->setSignalsOnly(checked);
            if (m_bridge->operatingMode() == ModelDataBridge::OperatingMode::Read)
                updateOperatingModeUi(ModelDataBridge::OperatingMode::Read);
        });
        row2->insertWidget(1, m_signalsOnly);
        row2->insertStretch(2);
        m_operatingModeCombo->setEnabled(false);
        memoryNameLabel->setText(tr("Профиль"));
        modelIndexLabel->setText(tr("Модель"));
        operatingModeTitle->setText(tr("Режим"));
    }
}

void MainWindow::setupMainView()
{
    m_cabView = new SimplifiedCabView(this);
    bindViewSettings(m_cabView);
    connect(m_cabView, &SimplifiedCabView::sceneRestorationFailed, this,
            [this](const QStringList &errors) {
        QMessageBox::warning(this, tr("Не удалось загрузить сцену"), errors.join('\n'));
    });

    QWidget* central = centralWidget();
    QVBoxLayout* layout = qobject_cast<QVBoxLayout*>(central->layout());

    if (layout) {
        layout->addWidget(m_cabView, 1);
    }

    connect(m_cabView, &SimplifiedCabView::objectSelected,
            this, &MainWindow::onObjectSelected);
}

void MainWindow::bindViewSettings(SimplifiedCabView* view)
{
    view->setDisplayTestEnabled(!m_simulationRmp.isEmpty());
    const auto applyLibrary = [this, view] {
        view->setComponentLibraryPath(m_library.libraryPath());
    };
    const auto applyLanguage = [this, view] {
        view->setCockpitLanguage(m_cockpitLanguage->currentData().toString());
    };
    applyLibrary();
    applyLanguage();
    connect(&m_library, &ComponentLibrarySettings::libraryPathChanged, view, applyLibrary);
    connect(m_cockpitLanguage, &QComboBox::currentIndexChanged, view, applyLanguage);
}

void MainWindow::setupRanet()
{
    m_readRanet = new ReadRanet();
    m_bindingManager = new BindingManager(this);
    connect(m_bindingManager, &BindingManager::stateChanged,
            this, &MainWindow::updateBindingsPathLabel);

    m_bridge = new ModelDataBridge(
        m_readRanet,
        m_cabView,
        m_bindingManager,
        this
        );

    m_ranetThread = new QThread(this);

    m_readRanet->moveToThread(m_ranetThread);

    connect(m_readRanet, &ReadRanet::newData, this, [this](const ReadRanet::Snapshot& snapshot) {
        const auto& previous = m_bridge->latestSnapshot();
        const bool startMode = snapshot.simulated() && (!previous.simulated()
            || (snapshot.automaticTimeMs() >= 0) != (previous.automaticTimeMs() >= 0));
        // Deliver the first frame in READ, then enable input for the manual exercise.
        if (startMode)
            m_bridge->setOperatingMode(ModelDataBridge::OperatingMode::Read);
        m_bridge->onNewData(snapshot);
        if (startMode) {
            const auto issues = m_bindingManager->validate(m_cabView, snapshot);
            if (!issues.isEmpty()) {
                m_ranetStatusLabel->setText(tr("Ошибок привязок %1").arg(issues.size()));
                m_ranetStatusLabel->setToolTip(issues.join('\n'));
                m_operatingModeCombo->setEnabled(false);
                return;
            }
            if (snapshot.automaticTimeMs() < 0)
                m_bridge->setOperatingMode(ModelDataBridge::OperatingMode::Write);
            m_operatingModeCombo->setEnabled(true);
        }
    }, Qt::QueuedConnection);
    connect(m_readRanet, &ReadRanet::sourcesChanged, this, [this]() {
        if (m_bindingEditor)
            refreshBindingEditor(m_bindingEditor);
    }, Qt::QueuedConnection);
    connect(
        m_readRanet,
        &ReadRanet::connected,
        this,
        [this](
            const QString& commonMemoryName,
            int modelIndex)
        {
            m_ranetConnected = true;
            m_operatingModeCombo->setEnabled(m_simulationRmp.isEmpty());

            m_ranetConnectionButton->setEnabled(true);
            m_ranetConnectionButton->setText(
                m_simulationRmp.isEmpty() ? tr("Disconnect") : tr("Остановить имитацию")
                );

            m_ranetMemoryNameEdit->setEnabled(false);
            m_ranetModelIndexSpinBox->setEnabled(false);

            m_ranetStatusLabel->setText(m_simulationRmp.isEmpty()
                ? tr("● Connected: %1, index %2").arg(commonMemoryName).arg(modelIndex)
                : tr("● ИМИТАЦИЯ · Привязок %1").arg(m_bindingManager->bindings().size()));

            m_ranetStatusLabel->setStyleSheet(
                "color: #5fd35f; font-weight: bold;"
                );
        }
        );

    connect(
        m_readRanet,
        &ReadRanet::disconnected,
        this,
        [this]()
        {
            m_ranetConnected = false;
            if (!m_simulationRmp.isEmpty())
                m_operatingModeCombo->setEnabled(false);

            m_ranetConnectionButton->setEnabled(true);
            m_ranetConnectionButton->setText(
                m_simulationRmp.isEmpty() ? tr("Connect to RaNET") : tr("Запустить имитацию")
                );

            m_ranetMemoryNameEdit->setEnabled(true);
            m_ranetModelIndexSpinBox->setEnabled(true);

            m_ranetStatusLabel->setText(
                "● Disconnected"
                );

            m_ranetStatusLabel->setStyleSheet(
                "color: #aaaaaa; font-weight: bold;"
                );
        }
        );

    connect(
        m_readRanet,
        &ReadRanet::connectionFailed,
        this,
        [this](const QString& errorMessage)
        {
            m_ranetConnected = false;
            if (!m_simulationRmp.isEmpty())
                m_operatingModeCombo->setEnabled(false);

            m_ranetConnectionButton->setEnabled(true);
            m_ranetConnectionButton->setText(
                m_simulationRmp.isEmpty() ? tr("Connect to RaNET") : tr("Запустить имитацию")
                );

            m_ranetMemoryNameEdit->setEnabled(true);
            m_ranetModelIndexSpinBox->setEnabled(true);

            m_ranetStatusLabel->setText(
                "● " + errorMessage
                );

            m_ranetStatusLabel->setToolTip(
                errorMessage
                );

            m_ranetStatusLabel->setStyleSheet(
                "color: #e06c75; font-weight: bold;"
                );
        }
        );

    connect(
        m_ranetThread,
        &QThread::finished,
        m_readRanet,
        &QObject::deleteLater
        );

    m_ranetThread->start();
}

void MainWindow::setupWorkflowConnections()
{
    connect(m_ranetMemoryNameEdit, &QLineEdit::editingFinished,
            this, &MainWindow::saveRanetConnectionSettings);
    connect(m_ranetModelIndexSpinBox, qOverload<int>(&QSpinBox::valueChanged),
            this, [this](int) { saveRanetConnectionSettings(); });

    connect(
        m_operatingModeCombo,
        qOverload<int>(&QComboBox::currentIndexChanged),
        this,
        [this](int index) {
            if (!m_bridge)
                return;

            const ModelDataBridge::OperatingMode mode =
                static_cast<ModelDataBridge::OperatingMode>(
                    m_operatingModeCombo->itemData(index).toInt()
                    );

            if (!m_simulationRmp.isEmpty()) {
                m_operatingModeCombo->setEnabled(false);
                const bool automatic = mode == ModelDataBridge::OperatingMode::Read;
                QMetaObject::invokeMethod(m_readRanet,
                    [reader = m_readRanet, automatic] { reader->setSimulationAutomatic(automatic); },
                    Qt::QueuedConnection);
                return;
            }
            m_bridge->setOperatingMode(mode);
        }
        );

    connect(
        m_bridge,
        &ModelDataBridge::operatingModeChanged,
        this,
        &MainWindow::updateOperatingModeUi
        );

    updateOperatingModeUi(m_bridge->operatingMode());

    connect(m_btnLoadRmp, &QPushButton::clicked,
            this, &MainWindow::loadRmpFiles);

    connect(m_btnLoadScene, &QPushButton::clicked,
            this, &MainWindow::onLoadJson);

    connect(m_btnEditBindings, &QPushButton::clicked,
            this, &MainWindow::openBindingEditor);

    connect(m_btnOpenPanel, &QPushButton::clicked,
            this, &MainWindow::openCurrentSceneAsPanelWindow);

    connect(m_btnExportBindings, &QPushButton::clicked,
            this, &MainWindow::exportBindingsAs);

    connect(m_btnLoadBindings, &QPushButton::clicked,
            this, &MainWindow::loadBindingsManually);
    connect(  m_btnSelectLibrary,  &QPushButton::clicked,  this, &MainWindow::selectComponentLibrary   );
    connect( m_ranetConnectionButton, &QPushButton::clicked, this, &MainWindow::toggleRanetConnection );
}

void MainWindow::toggleRanetConnection()
{
    if (!m_readRanet || !m_ranetThread) {
        return;
    }

    if (!m_ranetThread->isRunning()) {
        m_ranetStatusLabel->setText(
            "● RaNET worker thread is not running"
            );

        m_ranetStatusLabel->setStyleSheet(
            "color: #e06c75; font-weight: bold;"
            );

        return;
    }

    m_ranetConnectionButton->setEnabled(false);

    if (m_ranetConnected) {
        m_ranetStatusLabel->setText(
            "● Disconnecting..."
            );

        m_ranetStatusLabel->setStyleSheet(
            "color: #d7ba7d; font-weight: bold;"
            );

        QMetaObject::invokeMethod(
            m_readRanet,
            &ReadRanet::disconnectFromRanet,
            Qt::QueuedConnection
            );

        return;
    }

    if (!m_simulationRmp.isEmpty()) {
        QMetaObject::invokeMethod(m_readRanet,
            [reader = m_readRanet, model = m_simulationRmp] { reader->simulateSu27(model, true); },
            Qt::QueuedConnection);
        return;
    }

    const QString commonMemoryName =
        m_ranetMemoryNameEdit->text().trimmed();

    const int modelIndex =
        m_ranetModelIndexSpinBox->value();

    if (commonMemoryName.isEmpty()) {
        m_ranetConnectionButton->setEnabled(true);

        m_ranetStatusLabel->setText(
            "● CommonMemoryName is empty"
            );

        m_ranetStatusLabel->setStyleSheet(
            "color: #e06c75; font-weight: bold;"
            );

        return;
    }

    m_ranetStatusLabel->setText(
        "● Connecting..."
        );

    m_ranetStatusLabel->setStyleSheet(
        "color: #d7ba7d; font-weight: bold;"
        );

    QMetaObject::invokeMethod(
        m_readRanet,
        [readRanet = m_readRanet,
         commonMemoryName,
         modelIndex]()
        {
            readRanet->connectToRanet(
                commonMemoryName,
                modelIndex
                );
        },
        Qt::QueuedConnection
        );
}

void MainWindow::loadRmpFiles()
{
    QSettings settings("qt_cab", "CabinaViewer");
    QString lastDir = settings.value("lastRmpDir", "").toString();

    QStringList fileNames = QFileDialog::getOpenFileNames(
        this,
        "Open RMP files",
        lastDir,
        "RMP files (*.rmp);;All files (*.*)"
        );

    if (fileNames.isEmpty())
        return;

    settings.setValue("lastRmpDir", QFileInfo(fileNames.first()).absolutePath());

    QMetaObject::invokeMethod(m_readRanet,
        [reader = m_readRanet, fileNames]() {
            reader->loadSourcesFromRmpFiles(fileNames);
        }, Qt::QueuedConnection);

    m_loadedRmpPaths = fileNames;

    m_rmpPathLabel->setText(
        "RMP: loaded " + QString::number(fileNames.size()) + " file(s)"
        );
}
void MainWindow::loadBindingsManually()
{
    QSettings settings("qt_cab", "CabinaViewer");
    QString lastDir = settings.value("lastBindingsDir", "").toString();

    QString fileName = QFileDialog::getOpenFileName(
        this,
        "Open Bindings JSON",
        lastDir,
        "JSON files (*.json);;All files (*.*)"
        );

    if (fileName.isEmpty())
        return;

    if (!m_bindingManager->loadFromJson(fileName)) {
        showBindingsError(tr("Не удалось открыть bindings."), fileName);
        return;
    }
    settings.setValue("lastBindingsDir", QFileInfo(fileName).absolutePath());
    if (m_bindingEditor)
        refreshBindingEditor(m_bindingEditor);
}
void MainWindow::exportBindingsAs()
{
    QSettings settings("qt_cab", "CabinaViewer");
    QString lastDir = settings.value("lastBindingsDir", "").toString();

    QString fileName = QFileDialog::getSaveFileName(
        this,
        "Save Bindings JSON",
        lastDir,
        "JSON files (*.json);;All files (*.*)"
        );

    if (fileName.isEmpty())
        return;

    if (!fileName.endsWith(".json", Qt::CaseInsensitive)) {
        fileName += ".json";
    }

    bool ok = m_bindingManager->saveToJson(fileName);

    if (ok) {
        settings.setValue("lastBindingsDir", QFileInfo(fileName).absolutePath());
        qDebug() << "Bindings saved as:" << fileName;
    } else {
        showBindingsError(tr("Не удалось сохранить bindings."), fileName);
    }
}

void MainWindow::updateBindingsPathLabel()
{
    const QString path = m_bindingManager->currentFilePath();
    QString text = path.isEmpty()
        ? tr("Bindings: файл не выбран")
        : "Bindings: " + QDir::toNativeSeparators(path);
    if (m_bindingManager->hasUnsavedChanges())
        text += tr(" — изменения не сохранены");
    m_bindingsPathLabel->setText(text);
}

void MainWindow::showBindingsError(const QString& action, const QString& filePath)
{
    const QString path = filePath.isEmpty()
        ? tr("не выбран") : QDir::toNativeSeparators(filePath);
    QMessageBox::critical(this, tr("Ошибка bindings"),
                          tr("%1\nФайл: %2\n%3\nРабочие bindings сохранены в памяти.")
                              .arg(action, path, m_bindingManager->lastError()));
}

void MainWindow::saveBindings()
{
    const QString path = m_bindingManager->currentFilePath();
    if (!m_bindingManager->save())
        showBindingsError(tr("Не удалось сохранить bindings."), path);
}

SceneWindow* MainWindow::createPanelWindow(const QString& scenePath)
{
    QString viewName = QString("External View %1").arg(m_externalSceneCounter + 1);

    SceneWindow* window = new SceneWindow(viewName, nullptr, m_bindingManager);
    window->setStyleSheet(styleSheet());
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setBridge(m_bridge);
    bindViewSettings(window->cabView());

    QString safeKey = QString::fromUtf8(scenePath.toUtf8().toBase64());

    QSettings settings("qt_cab", "CabinaViewer");
    QByteArray geometry = settings.value(
                                      "panelWindows/" + safeKey + "/geometry"
                                      ).toByteArray();

    if (!geometry.isEmpty()) {
        window->restoreGeometry(geometry);
    }

    const bool reuseBindings = scenePath == m_cabView->scenePath();
    bool ok = window->loadScene(scenePath, reuseBindings);

    if (!ok) {
        qDebug() << "Failed to load scene into SceneWindow:" << scenePath;
        delete window;
        return nullptr;
    }
    ++m_externalSceneCounter;

    m_bridge->addCabView(
        window->cabView(),
        viewName,
        scenePath
        );

    window->show();

    return window;
}

void MainWindow::openCurrentSceneAsPanelWindow()
{
    if (m_cabView->scenePath().isEmpty()) {
        qDebug() << "No scene loaded";
        return;
    }

    SceneWindow* window = createPanelWindow(m_cabView->scenePath());

    if (!window)
        return;

    m_cabView->clearScene();
    m_scenePathLabel->setText("Scene: not loaded");
}

void MainWindow::onLoadJson()
{
    QSettings settings("qt_cab", "CabinaViewer");

    QString lastDir = settings.value("lastSceneDir", "").toString();

    QString fileName = QFileDialog::getOpenFileName(
        this,
        "Open JSON Scene",
        lastDir,
        "JSON files (*.json);;All files (*.*)"
        );

    if (fileName.isEmpty())
        return;

    if (loadScene(fileName))
        settings.setValue("lastSceneDir", QFileInfo(fileName).absolutePath());
}

bool MainWindow::loadScene(const QString& filePath)
{
    if (!m_cabView->loadJsonScene(filePath, m_bindingManager))
        return false;

    m_selectedObject = nullptr;
    m_scenePathLabel->setText("Scene: " + m_cabView->scenePath());
    if (m_bindingEditor)
        refreshBindingEditor(m_bindingEditor);
    return true;
}

void MainWindow::onObjectSelected(QObject* obj)
{
    if (!obj) return;

    m_selectedObject = obj;
    QString subtype = obj->property("my_subtype").toString();
    qDebug() << "Selected:" << subtype;

    QVariantMap props = obj->property("customProperties").toMap();
}
void MainWindow::openBindingEditor()
{
    if (m_bindingEditor) {
        m_bindingEditor->raise();
        m_bindingEditor->activateWindow();
        return;
    }

    m_bindingEditor = createBindingEditor();

    setupBindingEditorConnections(m_bindingEditor);
    refreshBindingEditor(m_bindingEditor);

    m_bindingEditor->show();
}
BindingEditorWidget* MainWindow::createBindingEditor()
{
    BindingEditorWidget* editor = new BindingEditorWidget(nullptr);
    editor->setStyleSheet(styleSheet());

    editor->setAttribute(Qt::WA_DeleteOnClose);
    editor->setWindowModality(Qt::NonModal);
    editor->setWindowFlag(Qt::Window, true);
    editor->setWindowTitle("Binding Editor");
    editor->resize(700, 600);

    connect(editor, &QObject::destroyed,
            this, [this]() {
                m_bindingEditor = nullptr;
            });

    return editor;
}
void MainWindow::refreshBindingEditor(BindingEditorWidget* editor)
{
    if (!editor)
        return;

    editor->setSources(m_bridge->latestSnapshot().sourcesForUi());
    editor->setRmpFiles(m_bridge->latestSnapshot().loadedRmpFileNames());
    editor->setCabViews(m_bridge->cabViewsForUi());

    SimplifiedCabView* selectedView =
        m_bridge->cabViewByName(editor->selectedCabViewName());
    editor->setObjects(selectedView
                           ? selectedView->objectsForUi()
                           : QVariantList());

    QString sourceName = editor->selectedSourceName();

    if (!sourceName.isEmpty()) {
        editor->setLiveValue(
            sourceName,
            m_bridge->latestSnapshot().readValue(sourceName)
            );
    }

    updateBindingEditorStatuses(editor);
}
void MainWindow::updateBindingEditorStatuses(BindingEditorWidget* editor)
{
    if (!editor)
        return;

    QString viewName = editor->selectedCabViewName();

    if (viewName.isEmpty()) {
        QVariantList views = m_bridge->cabViewsForUi();

        if (views.isEmpty())
            return;

        viewName = views.first().toMap()["name"].toString();
    }

    editor->setBindingStatusesForSelectedView(
        m_bridge->bindingStatusesForView(
            m_bindingManager->bindings(),
            viewName
            )
        );
}
void MainWindow::setupBindingEditorConnections(BindingEditorWidget* editor)
{
    if (!editor)
        return;

    const auto updateHighlight = [this, editor](const QString& objectId) {
        m_bridge->clearHighlights();

        SimplifiedCabView* view =
            m_bridge->cabViewByName(editor->selectedCabViewName());
        if (view && !objectId.isEmpty())
            view->highlightObject(objectId);
    };

    connect(editor, &BindingEditorWidget::selectedCabViewChanged,
            this, [this, editor, updateHighlight](const QString& viewName) {
                m_bridge->clearHighlights();

                SimplifiedCabView* view = m_bridge->cabViewByName(viewName);
                editor->setObjects(view
                                       ? view->objectsForUi()
                                       : QVariantList());
                updateBindingEditorStatuses(editor);
                updateHighlight(editor->selectedObjectId());
            });

    connect(editor, &BindingEditorWidget::selectedObjectChanged,
            this, updateHighlight);

    connect(editor, &QObject::destroyed,
            this, [this]() {
                m_bridge->clearHighlights();
            });

    connect(editor, &BindingEditorWidget::addOrUpdateRequested,
            this,
            [this, editor](const QString& sourceName,
                           const QString& objectId,
                           const QString& propertyName)
            {
                bool ok = m_bindingManager->addOrUpdateBinding(
                    sourceName,
                    objectId,
                    propertyName
                    );

                if (!ok)
                    return;

                saveBindings();
                updateBindingEditorStatuses(editor);
            });

    connect(editor, &BindingEditorWidget::removeRequested,
            this,
            [this, editor](const QString& objectId,
                           const QString& propertyName)
            {
                bool ok = m_bindingManager->removeBinding(
                    objectId,
                    propertyName
                    );

                if (!ok)
                    return;

                saveBindings();
                updateBindingEditorStatuses(editor);
            });

    connect(editor, &BindingEditorWidget::refreshRequested,
            this, [this, editor]() {
                refreshBindingEditor(editor);
            });

    QTimer* liveValueTimer = new QTimer(editor);
    liveValueTimer->setInterval(500);

    connect(liveValueTimer, &QTimer::timeout,
            this, [this, editor]() {
                QString sourceName = editor->selectedSourceName();

                if (sourceName.isEmpty())
                    return;

                editor->setLiveValue(
                    sourceName,
                    m_bridge->latestSnapshot().readValue(sourceName)
                    );
            });

    liveValueTimer->start();
}
void MainWindow::saveSession()
{
    if (!m_simulationRmp.isEmpty())
        return;
    QSettings settings("qt_cab", "CabinaViewer");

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
    settings.setValue(kRanetMemoryNameKey,
                      m_ranetMemoryNameEdit->text().trimmed());
    settings.setValue(kRanetModelIndexKey,
                      m_ranetModelIndexSpinBox->value());

    qDebug() << "QSettings file:" << settings.fileName();

    qDebug() << "Session saved";
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    saveSession();
    QMainWindow::closeEvent(event);
}
void MainWindow::restoreSession()
{
    restoreRanetConnectionSettings();

    QSettings settings("qt_cab", "CabinaViewer");

    m_loadedRmpPaths = settings.value("session/rmpPaths").toStringList();
    QString mainScenePath = settings.value("session/mainScenePath").toString();
    QStringList panelScenePaths = settings.value("session/panelScenePaths").toStringList();

    // 1. Restore RMP files
    if (!m_loadedRmpPaths.isEmpty()) {
        QMetaObject::invokeMethod(m_readRanet,
            [reader = m_readRanet, paths = m_loadedRmpPaths]() {
                reader->loadSourcesFromRmpFiles(paths);
            }, Qt::QueuedConnection);

        m_rmpPathLabel->setText(
            "RMP: restored " + QString::number(m_loadedRmpPaths.size()) + " file(s)"
            );
    }

    // 2. Restore Main Scene
    if (!mainScenePath.isEmpty())
        loadScene(mainScenePath);

    // 3. Restore Panel Windows
    for (const QString& scenePath : panelScenePaths) {
        createPanelWindow(scenePath);
    }

    qDebug() << "Session restored";
}

void MainWindow::saveRanetConnectionSettings()
{
    if (!m_simulationRmp.isEmpty())
        return;
    QSettings settings("qt_cab", "CabinaViewer");
    settings.setValue(kRanetMemoryNameKey,
                      m_ranetMemoryNameEdit->text().trimmed());
    settings.setValue(kRanetModelIndexKey,
                      m_ranetModelIndexSpinBox->value());
}

void MainWindow::restoreRanetConnectionSettings()
{
    QSettings settings("qt_cab", "CabinaViewer");

    QString memoryName = settings.value(
        kRanetMemoryNameKey, kDefaultRanetMemoryName).toString().trimmed();
    if (memoryName.isEmpty())
        memoryName = kDefaultRanetMemoryName;

    bool modelIndexOk = false;
    const int savedModelIndex = settings.value(
        kRanetModelIndexKey, MODEL_INDEX_KAB).toInt(&modelIndexOk);
    const int modelIndex = modelIndexOk
            && savedModelIndex >= 0
            && savedModelIndex < MaxModelCount
        ? savedModelIndex
        : MODEL_INDEX_KAB;

    const QSignalBlocker memoryNameBlocker(m_ranetMemoryNameEdit);
    const QSignalBlocker modelIndexBlocker(m_ranetModelIndexSpinBox);
    m_ranetMemoryNameEdit->setText(memoryName);
    m_ranetModelIndexSpinBox->setValue(modelIndex);
}

void MainWindow::selectComponentLibrary()
{
    const QString startPath = m_library.libraryPath().isEmpty()
        ? QCoreApplication::applicationDirPath() : m_library.libraryPath();
    const QString path = QFileDialog::getExistingDirectory(
        this, "Select Component Library", startPath, QFileDialog::ShowDirsOnly);
    if (!path.isEmpty() && !m_library.setLibraryPath(path))
        qWarning() << "Could not select component library:" << path;
}

void MainWindow::updateOperatingModeUi(ModelDataBridge::OperatingMode mode)
{
    if (m_signalsOnly) {
        if (mode == ModelDataBridge::OperatingMode::Write)
            m_signalsOnly->setChecked(false);
        m_signalsOnly->setEnabled(mode == ModelDataBridge::OperatingMode::Read);
    }
    const QSignalBlocker blocker(m_operatingModeCombo);
    const int index = m_operatingModeCombo->findData(static_cast<int>(mode));
    if (index >= 0)
        m_operatingModeCombo->setCurrentIndex(index);

    if (mode == ModelDataBridge::OperatingMode::Read) {
        m_operatingModeCombo->setStyleSheet(
            "QComboBox { font-size: 15px; font-weight: bold; color: #102016; "
            "background-color: #7CFC98; border: 2px solid #b9ffca; "
            "border-radius: 4px; padding: 5px 12px; }"
            );
        m_operatingModeStatusLabel->setText(
            m_simulationRmp.isEmpty()
                ? tr("READ — Ranet updates component properties")
                : m_cabView->signalsOnly()
                    ? tr("Идёт имитация по карте ModelKab. Локальные тесты отключены.")
                    : tr("Все элементы меняют состояние. Для проверки только по карте ModelKab включите фильтр ниже.")
            );
        m_operatingModeStatusLabel->setStyleSheet(
            "color: #7CFC98; font-size: 14px; font-weight: bold;"
            );
    } else {
        m_operatingModeCombo->setStyleSheet(
            "QComboBox { font-size: 15px; font-weight: bold; color: #261806; "
            "background-color: #ffb347; border: 2px solid #ffd08a; "
            "border-radius: 4px; padding: 5px 12px; }"
            );
        m_operatingModeStatusLabel->setText(
            m_simulationRmp.isEmpty()
                ? tr("WRITE — controls send to Ranet, read-only indicators stay live")
                : tr("Проверьте шасси, триммер и кнопки. Зелёная ячейка означает нажатие и отпускание.")
            );
        m_operatingModeStatusLabel->setStyleSheet(
            "color: #ffb347; font-size: 14px; font-weight: bold;"
            );
    }
}
