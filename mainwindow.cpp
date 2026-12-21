#include "mainwindow.h"
#include <QLabel>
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

#include "panelinspectorwidget.h"
#include <QTableWidget>
#include <QHeaderView>
#include <QStackedWidget>
#include <QShortcut>
#include <QScrollArea>
#include <QFormLayout>
#include <QFile>
#include <QFrame>

namespace {
QPushButton* button(const QString& text, const char* name = {})
{
    auto* b = new QPushButton(text);
    if (name)
        b->setObjectName(name);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QLabel* label(const QString& text, const char* name = "muted")
{
    auto* l = new QLabel(text);
    l->setObjectName(name);
    l->setTextFormat(Qt::PlainText);
    return l;
}

QVBoxLayout* section(QBoxLayout* parent, const QString& title)
{
    auto* frame = new QFrame;
    frame->setObjectName("surface");
    parent->addWidget(frame, 1);
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(10);
    layout->addWidget(label(title, "subheading"));
    return layout;
}

const QString kDefaultRanetMemoryName = QStringLiteral("RaNETFileMappingObject");
const QString kRanetMemoryNameKey = QStringLiteral("ranet/commonMemoryName");
const QString kRanetModelIndexKey = QStringLiteral("ranet/modelIndex");
}

MainWindow::~MainWindow()
{
    disconnect(m_bridge, nullptr, this, nullptr);
    disconnect(m_readRanet, nullptr, this, nullptr);
    m_bridge->setOperatingMode(Mode::Read);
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
    view->setSignalsOnly(m_bridge->operatingMode() != Mode::Simulation);
    view->setDisplayTestEnabled(m_bridge->operatingMode() == Mode::Simulation);
    connect(view, &SimplifiedCabView::objectSelected, this, [this, view](QObject* obj) {
        for (const auto& item : m_bridge->cabViewsForUi()) {
            const auto name = item.toMap()["name"].toString();
            if (view == m_bridge->cabViewByName(name) && name != m_viewName) {
                m_viewName = name;
                rebuildComponents();
            }
        }
        m_search->clear();
        selectComponent(obj->property("my_id").toString());
    });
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

MainWindow::MainWindow(QWidget* parent, const QString& simulationRmp)
    : QMainWindow(parent)
    , m_simulationRmp(simulationRmp)
{
    QFile style(":/viewer.qss");
    if (style.open(QFile::ReadOnly))
        setStyleSheet(QString::fromUtf8(style.readAll()));
    resize(1390, 880);
    m_cabView = new SimplifiedCabView(this);
    m_readRanet = new ReadRanet;
    m_bindingManager = new BindingManager(this);
    m_bridge = new ModelDataBridge(m_readRanet, m_cabView, m_bindingManager, this);
    setupUi();
    bindViewSettings(m_cabView);
    setupRanet();
    connect(m_cabView, &SimplifiedCabView::sceneRestorationFailed, this, [this](const QStringList& errors) {
        QMessageBox::warning(this, tr("Не удалось загрузить сцену"), errors.join('\n'));
    });
    connect(
        m_bridge, &ModelDataBridge::viewsChanged, this, &MainWindow::rebuildComponents, Qt::QueuedConnection);
    connect(m_bindingManager, &BindingManager::stateChanged, this, [this] {
        updateBindingsPathLabel();
        m_bridge->refreshBindings();
        updateAccess();
    });
    connect(m_bindingEditor, &BindingEditorWidget::saveRequested, this, [this](const PropertyBinding& b) {
        if (m_bindingManager->addOrUpdateBinding(b) || m_bindingManager->hasUnsavedChanges())
            saveBindings();
        rebuildComponents();
    });
    connect(m_bindingEditor, &BindingEditorWidget::removeRequested, this,
        [this](const QString& id, const QString& key) {
            if (m_bindingManager->removeBinding(id, key))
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
    connect(m_bindingEditor, &BindingEditorWidget::panelRequested, this, [this] { showPage(Panel); });
    connect(m_bindingEditor, &BindingEditorWidget::inspectRequested, this, [this] { showPage(Inspector); });
    connect(m_inspector, &PanelInspectorWidget::refreshRequested, this, &MainWindow::refreshInspector);
    connect(m_inspector, &PanelInspectorWidget::editRequested, this,
        [this](const QString& id, const QString& key) {
            selectComponent(id, key);
            openBindingEditor();
        });
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::refreshValues);
    timer->start(160);
    updateBindingsPathLabel();
    if (m_simulationRmp.isEmpty()) {
        restoreSession();
        showPage(m_cabView->scenePath().isEmpty() ? Files : Panel);
    } else {
        const QDir scenes(QDir(m_library.libraryPath()).absoluteFilePath("../confJson"));
        const bool ok = loadScene(QDir::cleanPath(scenes.absoluteFilePath("Su27.json")));
        loadMaps({ m_simulationRmp });
        requestMode(Mode::Simulation);
        if (!ok)
            showPage(Files);
    }
    rebuildComponents();
}

void MainWindow::setupUi()
{
    auto* root = new QWidget;
    root->setObjectName("base");
    setCentralWidget(root);
    auto* layout = new QVBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    const auto row = [&](const char* name) {
        auto* frame = new QFrame;
        frame->setObjectName(name);
        layout->addWidget(frame);
        auto* box = new QHBoxLayout(frame);
        box->setContentsMargins(16, 9, 16, 9);
        box->setSpacing(6);
        return box;
    };
    auto* nav = row("header");
    auto* mark = label("✈");
    mark->setStyleSheet("font:23pt 'Segoe UI Symbol';color:#79dfef");
    nav->addWidget(mark);
    auto* brand = new QVBoxLayout;
    brand->setSpacing(0);
    brand->addWidget(m_title = label("Cabina Viewer", "subheading"));
    brand->addWidget(m_caption = label(tr("Рабочее место")));
    nav->addLayout(brand);
    nav->addStretch();
    const QStringList pages { tr("Панель"), tr("Файлы"), tr("Привязки"), tr("Инспектор"), tr("РАНЕТ") };
    const char* names[] = { "navPanel", "navFiles", "navBindings", "navInspector", "navNetwork" };
    for (int i = 0; i < pages.size(); ++i) {
        if (i == Network)
            nav->addStretch();
        auto* b = button(pages[i], names[i]);
        b->setCheckable(true);
        b->setProperty("nav", i != Network);
        nav->addWidget(b);
        m_nav << b;
        connect(b, &QPushButton::clicked, this, [this, i] {
            if (i == Network)
                m_target = Mode::Read;
            showPage(Page(i));
        });
    }
    auto* modes = row("rail");
    m_modes = { button(tr("↓  Чтение"), "modeRead"), button(tr("↑  Запись"), "modeWrite"),
        button(tr("↻  Имитация"), "modeSimulation") };
    for (int i = 0; i < m_modes.size(); ++i) {
        auto* b = m_modes[i];
        b->setCheckable(true);
        modes->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, i] { requestMode(Mode(i)); });
    }
    modes->addSpacing(10);
    modes->addWidget(m_help = label({}, "hint"), 1);
    m_help->setWordWrap(true);
    m_help->setMinimumWidth(140);
    m_cycle = new QWidget;
    auto* controls = new QHBoxLayout(m_cycle);
    controls->setContentsMargins(0, 0, 0, 0);
    m_speed = new QComboBox;
    m_speed->setObjectName("cycleSpeed");
    m_speed->addItem("0,5 ×", .5);
    m_speed->addItem("1 ×", 1.);
    m_speed->addItem("2 ×", 2.);
    m_speed->setCurrentIndex(1);
    controls->addWidget(m_speed);
    controls->addWidget(m_pause = button(tr("Ⅱ  Пауза"), "pauseSimulation"));
    controls->addWidget(m_step = button(tr("▷  Шаг"), "stepSimulation"));
    modes->addWidget(m_cycle);
    connect(m_speed, &QComboBox::currentIndexChanged, this,
        [this] { m_bridge->setSimulationRate(m_speed->currentData().toDouble()); });
    connect(m_pause, &QPushButton::clicked, this, [this] {
        m_bridge->setSimulationPaused(!m_bridge->simulationPaused());
        updateStatus();
    });
    connect(m_step, &QPushButton::clicked, this, [this] {
        m_bridge->stepSimulation();
        updateStatus();
        refreshValues();
    });

    m_pages = new QStackedWidget;
    layout->addWidget(m_pages, 1);
    const auto addForm = [this](QWidget* form) {
        auto* scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        form->setObjectName("base");
        scroll->setWidget(form);
        form->setAttribute(Qt::WA_StyledBackground, true);
        form->setAutoFillBackground(false);
        scroll->viewport()->setObjectName("base");
        m_pages->addWidget(scroll);
    };
    m_pages->addWidget(panelPage());
    addForm(filesPage());
    addForm(m_bindingEditor = new BindingEditorWidget(m_bridge, m_bindingManager, this));
    m_pages->addWidget(m_inspector = new PanelInspectorWidget);
    addForm(networkPage());
    auto* footer = row("rail");
    footer->addWidget(m_status = label({}, "state"));
    footer->addStretch();
    footer->addWidget(m_count = label({}));
    footer->addStretch();
    footer->addWidget(m_filename = label({}));
}

QWidget* MainWindow::panelPage()
{
    auto* page = new QWidget;
    auto* box = new QHBoxLayout(page);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);
    auto* board = new QFrame;
    board->setObjectName("board");
    box->addWidget(board, 1);
    auto* main = new QVBoxLayout(board);
    main->setContentsMargins(10, 8, 10, 5);
    auto* controls = new QHBoxLayout;
    controls->setContentsMargins(0, 0, 0, 0);
    controls->setSpacing(4);
    main->addLayout(controls);
    const auto action = [controls](const QString& text, const char* name) {
        auto* b = button(text, name);
        controls->addWidget(b);
        return b;
    };
    connect(action("−", "zoomOut"), &QPushButton::clicked, this, [this] { m_cabView->changeZoom(.8); });
    controls->addWidget(m_zoom = label("100%", "zoom"));
    m_zoom->setMinimumWidth(46);
    m_zoom->setAlignment(Qt::AlignCenter);
    connect(m_cabView, &SimplifiedCabView::zoomChanged, this,
        [this](int p) { m_zoom->setText(QString::number(p) + "%"); });
    connect(action("+", "zoomIn"), &QPushButton::clicked, this, [this] { m_cabView->changeZoom(1.25); });
    connect(
        action(tr("Вписать"), "fitPanel"), &QPushButton::clicked, m_cabView, &SimplifiedCabView::fitPanel);
    connect(action(tr("К прибору"), "focusObject"), &QPushButton::clicked, this,
        [this] { activeView()->focusObject(m_id); });
    m_mark = action(tr("Метки"), "markers");
    m_mark->setCheckable(true);
    connect(m_mark, &QPushButton::toggled, this, [this](bool on) { activeView()->setMarkers(on); });
    controls->addStretch();
    auto* full = action("F11", "fullScreen");
    full->setToolTip(tr("Полный экран · F11"));
    full->setShortcut(Qt::Key_F11);
    connect(
        full, &QPushButton::clicked, this, [this] { isFullScreen() ? showMaximized() : showFullScreen(); });
    m_panelButton = action(tr("↗ Окно"), "openPanel");
    connect(m_panelButton, &QPushButton::clicked, this, &MainWindow::openCurrentSceneAsPanelWindow);
    auto* toggle = action("◫", "toggleSidebar");
    toggle->setToolTip(tr("Показать или скрыть компоненты"));
    toggle->setCheckable(true);
    toggle->setChecked(true);
    main->addWidget(m_cabView, 1);
    m_return = button(tr("Вернуть панель из отдельного окна"), "returnPanel");
    main->addWidget(m_return, 0, Qt::AlignCenter);
    connect(m_return, &QPushButton::clicked, this, [this] { returnPanel(m_external); });
    main->addWidget(m_feedback = label({}));
    auto* side = new QFrame;
    side->setObjectName("side");
    side->setFixedWidth(310);
    connect(toggle, &QPushButton::toggled, side, &QWidget::setVisible);
    box->addWidget(side);
    auto* sidebar = new QVBoxLayout(side);
    sidebar->setContentsMargins(14, 14, 14, 12);
    auto* head = new QHBoxLayout;
    head->addWidget(label(tr("Компоненты"), "subheading"));
    head->addStretch();
    head->addWidget(m_total = label({}));
    sidebar->addLayout(head);
    m_views = new QComboBox;
    sidebar->addWidget(m_views);
    connect(m_views, &QComboBox::activated, this, [this] {
        m_viewName = m_views->currentData().toString();
        rebuildComponents();
    });
    m_search = new QLineEdit;
    m_search->setObjectName("componentSearch");
    m_search->setClearButtonEnabled(true);
    m_search->setPlaceholderText(tr("Название, ID или сигнал"));
    sidebar->addWidget(m_search);
    m_components = new QTableWidget(0, 2);
    m_components->setObjectName("components");
    m_components->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_components->setSelectionMode(QAbstractItemView::SingleSelection);
    m_components->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_components->verticalHeader()->hide();
    m_components->horizontalHeader()->hide();
    m_components->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_components->setColumnWidth(1, 105);
    m_components->verticalHeader()->setDefaultSectionSize(34);
    m_components->setShowGrid(false);
    m_components->setWordWrap(false);
    sidebar->addWidget(m_components, 1);
    connect(m_components, &QTableWidget::cellClicked, this,
        [this](int row, int) { selectComponent(m_components->item(row, 0)->data(Qt::UserRole).toString()); });
    connect(
        m_components, &QTableWidget::cellDoubleClicked, this, [this] { activeView()->focusObject(m_id); });
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& text) {
        int count = 0;
        for (int i = 0; i < m_components->rowCount(); ++i) {
            const auto* item = m_components->item(i, 0);
            const bool match = item->toolTip().contains(text.trimmed(), Qt::CaseInsensitive);
            m_components->setRowHidden(i, !match);
            count += match;
        }
        m_total->setText(QString::number(count));
    });
    auto* details = section(sidebar, tr("Выбранный компонент"));
    sidebar->setStretch(sidebar->count() - 1, 0);
    details->setContentsMargins(12, 10, 12, 10);
    details->setSpacing(5);
    details->addWidget(m_selection = label({}, "name"));
    m_selection->setWordWrap(true);
    details->addWidget(m_property = new QComboBox);
    m_property->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    connect(m_property, &QComboBox::activated, this, [this] {
        m_key = m_property->currentText();
        refreshValues();
    });
    details->addWidget(m_value = label({}, "liveCell"));
    details->addWidget(m_source = label({}));
    m_source->setWordWrap(true);
    details->addWidget(m_details = label({}));
    details->addWidget(m_bind = button(tr("Привязка компонента"), "editComponent"));
    connect(m_bind, &QPushButton::clicked, this, &MainWindow::openBindingEditor);
    return page;
}

QWidget* MainWindow::filesPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(26, 20, 26, 18);
    layout->setSpacing(12);
    auto* title = new QHBoxLayout;
    layout->addLayout(title);
    title->addWidget(label(tr("Файлы проекта"), "heading"));
    title->addStretch();
    auto* back = button(tr("К панели"));
    title->addWidget(back);
    connect(back, &QPushButton::clicked, this, [this] { showPage(Panel); });
    const auto file = [layout](const QString& name, QLabel*& path, const QString& action, const char* id) {
        auto* frame = new QFrame;
        frame->setObjectName("surface");
        layout->addWidget(frame);
        auto* row = new QHBoxLayout(frame);
        row->setContentsMargins(16, 12, 16, 12);
        auto* text = new QVBoxLayout;
        text->addWidget(label(name, "subheading"));
        path = label(tr("Не выбрано"));
        path->setWordWrap(true);
        path->setTextInteractionFlags(Qt::TextSelectableByMouse);
        path->setMinimumWidth(100);
        text->addWidget(path);
        row->addLayout(text, 1);
        auto* b = button(action, id);
        row->addWidget(b);
        return b;
    };
    connect(file(tr("Библиотека компонентов"), m_libraryPath, tr("Выбрать папку"), "chooseLibrary"),
        &QPushButton::clicked, this, &MainWindow::selectComponentLibrary);
    m_libraryPath->setText(QDir::toNativeSeparators(m_library.libraryPath()));
    connect(&m_library, &ComponentLibrarySettings::libraryPathChanged, this,
        [this] { m_libraryPath->setText(QDir::toNativeSeparators(m_library.libraryPath())); });
    connect(file(tr("Сцена  ·  JSON"), m_scenePathLabel, tr("Открыть сцену"), "chooseScene"),
        &QPushButton::clicked, this, &MainWindow::onLoadJson);
    m_loadRmp = file(tr("Карты сигналов  ·  RMP"), m_rmpPathLabel, tr("Выбрать карты"), "chooseMaps");
    connect(m_loadRmp, &QPushButton::clicked, this, [this] {
        const auto files = QFileDialog::getOpenFileNames(this, tr("Выберите одну или несколько карт"),
            QFileInfo(m_loadedRmpPaths.value(0)).absolutePath(), tr("Карты РАНЕТ (*.rmp)"));
        if (!files.isEmpty())
            loadMaps(files);
    });
    layout->addWidget(m_catalogStatus = label({}));
    m_catalogStatus->setWordWrap(true);
    auto* open = file(tr("Привязки  ·  JSON"), m_bindingsPathLabel, tr("Открыть"), "chooseBindings");
    connect(open, &QPushButton::clicked, this, &MainWindow::loadBindingsManually);
    auto* save = button(tr("Сохранить как…"), "exportBindings");
    open->parentWidget()->layout()->addWidget(save);
    connect(save, &QPushButton::clicked, this, &MainWindow::exportBindingsAs);
    auto* tools = new QHBoxLayout;
    layout->addLayout(tools);
    tools->addWidget(label(tr("Язык приборов"), "name"));
    m_cockpitLanguage = new QComboBox;
    m_cockpitLanguage->addItem("Русский", "ru");
    m_cockpitLanguage->addItem("English", "en");
    QSettings settings("qt_cab", "CabinaViewer");
    m_cockpitLanguage->setCurrentIndex(
        qMax(0, m_cockpitLanguage->findData(settings.value("cockpitLanguage", "ru"))));
    connect(m_cockpitLanguage, &QComboBox::currentIndexChanged, this, [this] {
        if (m_simulationRmp.isEmpty())
            QSettings("qt_cab", "CabinaViewer").setValue("cockpitLanguage", m_cockpitLanguage->currentData());
    });
    tools->addWidget(m_cockpitLanguage);
    tools->addStretch();
    auto* external = button(tr("↗ Отдельное окно"));
    tools->addWidget(external);
    connect(external, &QPushButton::clicked, this, &MainWindow::openCurrentSceneAsPanelWindow);
    layout->addWidget(
        label(tr("При открытии сцены Viewer ищет рядом с ней одноимённый файл .bindings.json.")));
    layout->addStretch();
    return page;
}

QWidget* MainWindow::networkPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(26, 20, 26, 18);
    auto* head = new QHBoxLayout;
    layout->addLayout(head);
    head->addWidget(label(tr("Подключение к РАНЕТ"), "heading"));
    head->addStretch();
    auto* back = button(tr("К панели"));
    head->addWidget(back);
    connect(back, &QPushButton::clicked, this, [this] { showPage(Panel); });
    auto* cards = new QHBoxLayout;
    cards->setSpacing(16);
    layout->addLayout(cards);
    auto* inputs = section(cards, tr("Параметры подключения"));
    m_isolated = new QCheckBox(tr("Тестовая память  ·  без стенда"));
    m_isolated->setObjectName("isolated");
    m_isolated->setChecked(true);
    inputs->addWidget(m_isolated);
    inputs->addWidget(label(tr("Имя общей памяти стенда")));
    m_ranetMemoryNameEdit = new QLineEdit(kDefaultRanetMemoryName);
    inputs->addWidget(m_ranetMemoryNameEdit);
    inputs->addWidget(label(tr("Индекс модели")));
    m_ranetModelIndexSpinBox = new QSpinBox;
    m_ranetModelIndexSpinBox->setObjectName("modelIndex");
    m_ranetModelIndexSpinBox->setRange(0, MaxModelCount - 1);
    m_ranetModelIndexSpinBox->setValue(MODEL_INDEX_KAB);
    inputs->addWidget(m_ranetModelIndexSpinBox);
    auto* files = button(tr("Выбрать карты и файлы проекта"));
    inputs->addWidget(files);
    inputs->addStretch();
    connect(files, &QPushButton::clicked, this, [this] { showPage(Files); });
    auto* checks = section(cards, tr("Проверка соединения"));
    m_check = label({}, "summary");
    m_check->setWordWrap(true);
    m_check->setObjectName("connectionChecks");
    checks->addWidget(m_check);
    auto* inspector = button(tr("Проверить привязки в инспекторе"));
    checks->addWidget(inspector);
    connect(inspector, &QPushButton::clicked, this, [this] { showPage(Inspector); });
    checks->addStretch();
    checks->addWidget(m_ranetStatusLabel = label({}));
    m_ranetStatusLabel->setWordWrap(true);
    m_ranetConnectionButton = button({}, "ranetConnection");
    m_ranetConnectionButton->setProperty("primary", true);
    checks->addWidget(m_ranetConnectionButton);
    connect(m_ranetConnectionButton, &QPushButton::clicked, this, &MainWindow::changeConnection);
    connect(m_ranetModelIndexSpinBox, &QSpinBox::valueChanged, this, &MainWindow::updateStatus);
    connect(m_ranetMemoryNameEdit, &QLineEdit::textChanged, this, &MainWindow::updateStatus);
    connect(m_isolated, &QCheckBox::toggled, this, &MainWindow::updateAccess);
    layout->addWidget(label(m_simulationRmp.isEmpty()
            ? tr("Подключение к стенду доступно только после отключения тестовой памяти. Запись включается "
                 "отдельно.")
            : tr("Изолированный запуск. Подключение к настоящему стенду заблокировано.")));
    layout->addStretch();
    return page;
}

void MainWindow::setupRanet()
{
    m_ranetThread = new QThread(this);
    m_readRanet->moveToThread(m_ranetThread);
    connect(m_ranetThread, &QThread::finished, m_readRanet, &QObject::deleteLater);
    connect(m_readRanet, &ReadRanet::newData, this, [this](const ReadRanet::Snapshot& snapshot) {
        const auto& previous = m_bridge->latestSnapshot();
        const bool changed
            = previous.hasData() != snapshot.hasData() || previous.writable() != snapshot.writable();
        m_bridge->onNewData(snapshot);
        if (m_bridge->operatingMode() == Mode::Write)
            refreshValues();
        if (m_connecting && m_connected && snapshot.hasData()
            && (!snapshot.simulated() || (snapshot.automaticTimeMs() >= 0) == (m_target == Mode::Read))) {
            m_connecting = false;
            if (m_target == Mode::Write && snapshot.writable())
                m_bridge->setOperatingMode(Mode::Write);
            updateAccess();
        } else if (changed) {
            if (!snapshot.writable() && m_bridge->operatingMode() == Mode::Write) {
                m_bridge->setOperatingMode(Mode::Read);
                m_feedback->setText(tr("Запись отключена по состоянию модели"));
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
        m_bridge->setOperatingMode(Mode::Read);
        updateAccess();
        showPage(Network);
    });
    connect(
        m_readRanet, &ReadRanet::controlWritten, this, [this](const QString& name, const QVariant& value) {
            if (m_bridge->operatingMode() == Mode::Write)
                m_feedback->setText(tr("Записано   ·   %1  ←  %2").arg(name, value.toString()));
        });
    connect(m_readRanet, &ReadRanet::controlRejected, this, [this](const QString& name) {
        if (m_bridge->operatingMode() == Mode::Write) {
            requestMode(Mode::Read);
            m_feedback->setText(tr("Запись отклонена   ·   %1").arg(name));
        }
    });
    connect(m_readRanet, &ReadRanet::catalogResult, this,
        [this](const QStringList& paths, const QString& error, int duplicates) {
            m_loading = false;
            m_catalogError = error;
            if (error.isEmpty()) {
                m_loadedRmpPaths = paths;
                m_duplicates = duplicates;
                m_rmpPathLabel->setText(QDir::toNativeSeparators(paths.join("\n")));
                const auto indices = m_bridge->latestSnapshot().modelIndices();
                if (indices.size() == 1 && !m_simulationRmp.isEmpty())
                    m_ranetModelIndexSpinBox->setValue(indices.first());
            }
            updateAccess();
            if (m_pages->currentIndex() == Bindings)
                openBindingEditor();
            if (!error.isEmpty())
                showPage(Files);
        });
    m_ranetThread->start();
}

void MainWindow::loadMaps(const QStringList& paths)
{
    m_loading = true;
    updateStatus();
    QMetaObject::invokeMethod(
        m_readRanet, [reader = m_readRanet, paths] { reader->loadSourcesFromRmpFiles(paths); });
}

void MainWindow::requestMode(Mode mode)
{
    if (m_connecting)
        return;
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

void MainWindow::changeConnection()
{
    const bool isolated = !m_simulationRmp.isEmpty() || m_isolated->isChecked();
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
    if (page != Panel && m_connecting && m_target == Mode::Write)
        return;
    if (page != Panel && m_bridge->operatingMode() == Mode::Write) {
        requestMode(Mode::Read);
    }
    m_pages->setCurrentIndex(page);
    for (int i = 0; i < m_nav.size(); ++i)
        m_nav[i]->setChecked(i == page);
    if (page == Bindings)
        m_bindingEditor->edit(m_viewName, m_id, m_key);
    if (page == Inspector)
        refreshInspector();
    updateStatus();
    if (page == Panel)
        refreshValues();
}

void MainWindow::openBindingEditor()
{
    showPage(Bindings);
}
void MainWindow::refreshInspector()
{
    m_inspector->setRows(m_bridge->inspectorRowsForView(activeView()));
}

SimplifiedCabView* MainWindow::activeView() const
{
    auto* view = m_bridge->cabViewByName(m_viewName);
    return view ? view : m_cabView;
}

void MainWindow::updateAccess()
{
    const auto& snapshot = m_bridge->latestSnapshot();
    const auto bindings = m_bindingManager->bindings();
    const bool write
        = m_bridge->operatingMode() == Mode::Write && snapshot.writable() && m_connected && !m_connecting;
    m_issues = m_writable = 0;
    for (const auto& item : m_bridge->cabViewsForUi()) {
        auto* view = m_bridge->cabViewByName(item.toMap()["name"].toString());
        if (!view)
            continue;
        view->setSignalsOnly(m_bridge->operatingMode() != Mode::Simulation);
        QSet<QString> ids;
        for (const auto& b : bindings) {
            const bool valid = m_bindingManager->issue(b, view, snapshot).isEmpty();
            if (view == activeView()) {
                if (!valid)
                    ++m_issues;
                else if (b.canWrite(m_connected ? snapshot.simulated() : m_isolated->isChecked()))
                    ++m_writable;
            }
            if (write && valid && b.canWrite(snapshot.simulated()))
                ids.insert(b.objectId);
        }
        view->setWritableObjects(ids);
    }
    updateStatus();
}

void MainWindow::updateStatus()
{
    const auto mode = m_bridge->operatingMode();
    const bool sim = mode == Mode::Simulation;
    const bool isolated = !m_simulationRmp.isEmpty() || m_isolated->isChecked();
    const auto& snap = m_bridge->latestSnapshot();
    const bool matches = snap.sourceCount() && snap.matchesModel(m_ranetModelIndexSpinBox->value());
    const bool available = !m_connected && !m_connecting;
    m_isolated->setEnabled(m_simulationRmp.isEmpty() && available);
    m_ranetMemoryNameEdit->setEnabled(available && !isolated);
    m_ranetModelIndexSpinBox->setEnabled(available);
    m_loadRmp->setEnabled(available && !m_loading);
    const bool canConnect = matches && (isolated || !m_ranetMemoryNameEdit->text().trimmed().isEmpty());
    const bool writeTarget = m_target == Mode::Write && isolated;
    m_ranetConnectionButton->setEnabled(
        !m_connecting && !m_loading && (m_connected || (canConnect && (!writeTarget || m_writable))));
    m_ranetConnectionButton->setText(m_connecting ? tr("Переключение…")
            : m_connected                         ? tr("Отключить")
            : writeTarget                         ? tr("Подключить тестовую память и включить запись")
            : isolated                            ? tr("Подключить тестовую память для чтения")
                                                  : tr("Подключить РАНЕТ для чтения"));
    QStringList indices;
    for (int i : snap.modelIndices())
        indices << QString::number(i);
    const auto maps = snap.loadedRmpFileNames().join(", ");
    m_check->setText(tr("Карты    %1\n\nМодель по RMP    %2    ·    %3\n\nСигналов    %4\n\nОшибок привязок  "
                        "  %5\n\nДоступно для записи    %6")
            .arg(maps.isEmpty() ? tr("не выбраны") : maps, indices.isEmpty() ? "—" : indices.join(", "),
                !snap.sourceCount() ? tr("выберите карту")
                    : !matches      ? tr("индекс не совпадает")
                                    : tr("проверено"))
            .arg(snap.sourceCount())
            .arg(m_issues)
            .arg(m_writable));
    m_ranetStatusLabel->setText(!m_connectionError.isEmpty() ? m_connectionError
            : m_connected && !snap.writable()                ? tr("Запись недоступна по состоянию модели")
            : isolated ? tr("Используется отдельная память Viewer. Стенд не задействован.")
                       : tr("Будет открыта общая память стенда. Сначала доступно только чтение."));
    m_catalogStatus->setText(m_loading ? tr("Проверка карт…")
            : !m_catalogError.isEmpty()
            ? m_catalogError
            : tr("Сигналов %1   ·   Повторных имён %2   ·   Для замены карт отключите соединение.")
                  .arg(snap.sourceCount())
                  .arg(m_duplicates));
    for (auto* nav : m_nav)
        nav->setEnabled(!m_connecting || m_target != Mode::Write);
    m_nav[Network]->setText(m_connecting ? tr("РАНЕТ · ожидание")
            : m_connected                ? isolated ? tr("●  Тестовая память") : tr("●  РАНЕТ · на связи")
                                         : tr("○  РАНЕТ · подключить"));
    for (int i = 0; i < 3; ++i) {
        m_modes[i]->setChecked(i == int(mode) && (sim || m_connected));
        m_modes[i]->setEnabled(
            !m_connecting && (i != int(Mode::Write) || !m_connected || (snap.writable() && m_writable > 0)));
    }
    m_cycle->setVisible(sim);
    if (!sim && !m_connected)
        m_feedback->clear();
    m_pause->setText(m_bridge->simulationPaused() ? tr("▷  Продолжить") : tr("Ⅱ  Пауза"));
    m_help->setText(sim    ? tr("Автоперебор положений\nЛокально · без подключения")
            : !m_connected ? tr("Выберите режим работы или подключите РАНЕТ")
            : mode == Mode::Read
            ? tr("Ячейка → прибор\nКлик выбирает компонент")
            : tr("Прибор → ячейка   ·   Команд %1\nКлик по выделенному прибору отправляет команду")
                  .arg(m_writable));
    const auto color = sim    ? "#79dfef"
        : mode == Mode::Write ? "#ffc17d"
        : m_connected         ? "#7ee5ae"
                              : "#acbdcd";
    m_status->setStyleSheet(QString("color:%1;font-weight:600;").arg(color));
    m_status->setText(sim  ? tr("Имитация   ·   без стенда")
            : !m_connected ? tr("Нет подключения")
                           : (mode == Mode::Write ? tr("Запись") : tr("Чтение"))
                + (isolated ? tr("   ·   тестовая память") : tr("   ·   РАНЕТ")));
    const auto file = QFileInfo(m_bindingManager->currentFilePath()).fileName();
    m_filename->setText(tr("%1   ·   %2%3")
            .arg(file.isEmpty() ? tr("Привязки") : file)
            .arg(m_bindingManager->bindings().size())
            .arg(m_bindingManager->hasUnsavedChanges() ? "  *" : ""));
    setWindowTitle("Cabina Viewer — " + m_title->text() + " · " + m_status->text().toUpper());
    for (auto* window : findChildren<SceneWindow*>(QString(), Qt::FindDirectChildrenOnly))
        window->setWindowTitle(QFileInfo(window->scenePath()).fileName() + " · " + m_status->text());
}

void MainWindow::rebuildComponents()
{
    m_views->clear();
    for (const auto& item : m_bridge->cabViewsForUi()) {
        const auto info = item.toMap();
        if (info["scenePath"].toString().isEmpty())
            continue;
        const auto name = info["name"].toString();
        m_views->addItem((name == "Main View" ? tr("Панель") : tr("Окно")) + " · "
                + QFileInfo(info["scenePath"].toString()).fileName(),
            name);
    }
    m_views->setCurrentIndex(qMax(0, m_views->findData(m_viewName)));
    m_views->setVisible(m_views->count() > 1);
    m_viewName = m_views->count() ? m_views->currentData().toString() : "Main View";
    auto* view = activeView();
    if (view != m_cabView)
        m_external = qobject_cast<SceneWindow*>(view->window());
    const bool empty = m_cabView->scenePath().isEmpty();
    m_return->setVisible(empty && m_external);
    m_panelButton->setEnabled(!empty);
    m_cabView->setVisible(!empty || !m_external);
    const auto scene = QFileInfo(view->scenePath()).completeBaseName();
    m_title->setText(scene == "Su27" ? tr("Су-27УБ") : scene.isEmpty() ? "Cabina Viewer" : scene);
    m_caption->setText(scene == "Su27" ? tr("Центральная панель") : tr("Просмотр кабины"));
    m_scenePathLabel->setText(
        scene.isEmpty() ? tr("Выберите файл сцены") : QDir::toNativeSeparators(view->scenePath()));
    m_components->setRowCount(0);
    m_search->clear();
    QStringList ids;
    for (const auto& ch : view->channels())
        if (!ids.contains(ch.id))
            ids << ch.id;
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
        QStringList terms { name->text(), id };
        for (const auto& b : m_bindingManager->bindings())
            if (b.objectId == id)
                terms << b.sourceName;
        name->setToolTip(terms.join(" · "));
        m_components->setItem(row, 0, name);
        auto* value = new QTableWidgetItem;
        value->setForeground(QColor("#adccdf"));
        value->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_components->setItem(row, 1, value);
    }
    m_total->setText(QString::number(ids.size()));
    m_count->setText(tr("Компонентов %1   ·   Свойств %2").arg(ids.size()).arg(view->channels().size()));
    selectComponent(ids.contains(m_id) ? m_id : ids.value(0), ids.contains(m_id) ? m_key : QString());
    view->setMarkers(m_mark->isChecked());
    updateAccess();
}

void MainWindow::selectComponent(const QString& id, const QString& property)
{
    auto* view = activeView();
    m_id = id;
    m_bridge->clearHighlights();
    if (!id.isEmpty())
        view->highlightObject(id);
    m_property->clear();
    for (const auto& ch : view->channels())
        if (ch.id == id)
            m_property->addItem(ch.key);
    if (!property.isEmpty() && m_property->findText(property) < 0)
        m_property->addItem(property);
    m_property->setCurrentIndex(qMax(0, m_property->findText(property.isEmpty() ? "timeSeconds" : property)));
    m_key = m_property->currentText();
    m_selection->setText(id.isEmpty() ? tr("Выберите прибор") : view->componentTitle(id));
    m_selection->setToolTip(id);
    m_property->setVisible(m_property->count() > 1);
    m_bind->setEnabled(!id.isEmpty());
    for (int row = 0; row < m_components->rowCount(); ++row)
        if (m_components->item(row, 0)->data(Qt::UserRole).toString() == id) {
            m_components->selectRow(row);
            m_components->scrollToItem(m_components->item(row, 0));
            break;
        }
    refreshValues();
}

void MainWindow::refreshValues()
{
    if (m_pages->currentIndex() == Bindings) {
        m_bindingEditor->refreshValue();
        return;
    }
    if (m_pages->currentIndex() != Panel)
        return;
    auto* view = activeView();
    if (m_bridge->operatingMode() == Mode::Simulation)
        m_feedback->setText(tr("Шаг %1   ·   %2   ·   Ctrl + колесо для масштаба")
                .arg(m_bridge->simulationMs() / 1000 + 1)
                .arg(m_bridge->simulationPaused() ? tr("пауза") : tr("автоматически")));
    QHash<QString, QString> values;
    for (const auto& ch : view->channels()) {
        if (ch.id == m_id && ch.key != m_key)
            continue;
        if (values.contains(ch.id) && ch.key != "timeSeconds")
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
        cell->setText(value);
        cell->setToolTip(value);
    }
    m_value->setText(values.value(m_id, "—"));
    const auto b = m_bindingManager->lookup(m_id, m_key);
    const auto& snapshot = m_bridge->latestSnapshot();
    const auto meta = snapshot.sourceInfo(b.sourceName);
    const QString address = meta.isEmpty() ? QString() : tr("   ·   байт %1").arg(meta["address"].toString());
    m_source->setText(b.sourceName.isEmpty()
            ? tr("Нет привязки")
            : b.sourceName + address + (b.testWrite ? tr("\nЗапись только в тестовую память") : QString()));
    m_source->setToolTip(meta["description"].toString());
    const auto raw = meta.isEmpty() ? QVariant() : snapshot.readValue(b.sourceName);
    QString detail = raw.isValid()
        ? tr("Ячейка   %1")
              .arg(raw.metaType().id() == QMetaType::Bool ? QString::number(raw.toInt()) : raw.toString())
        : QString();
    if (b.sourceName == "tbl_gears") {
        QStringList lamps;
        for (const auto& binding : m_bindingManager->bindings()) {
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
    QSettings settings("qt_cab", "CabinaViewer");
    QString lastDir = settings.value("lastBindingsDir", "").toString();

    QString fileName = QFileDialog::getOpenFileName(
        this, "Открыть файл привязок", lastDir, "JSON files (*.json);;All files (*.*)");

    if (fileName.isEmpty())
        return;

    if (!m_bindingManager->loadFromJson(fileName)) {
        showBindingsError(tr("Не удалось открыть привязки."), fileName);
        return;
    }
    settings.setValue("lastBindingsDir", QFileInfo(fileName).absolutePath());
    rebuildComponents();
}
void MainWindow::exportBindingsAs()
{
    QSettings settings("qt_cab", "CabinaViewer");
    QString lastDir = settings.value("lastBindingsDir", "").toString();

    QString fileName = QFileDialog::getSaveFileName(
        this, "Сохранить привязки", lastDir, "JSON files (*.json);;All files (*.*)");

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
        showBindingsError(tr("Не удалось сохранить привязки."), fileName);
    }
}

void MainWindow::updateBindingsPathLabel()
{
    const QString path = m_bindingManager->currentFilePath();
    QString text = path.isEmpty() ? tr("Файл не выбран") : QDir::toNativeSeparators(path);
    if (m_bindingManager->hasUnsavedChanges())
        text += tr(" — изменения не сохранены");
    m_bindingsPathLabel->setText(text);
}

void MainWindow::showBindingsError(const QString& action, const QString& filePath)
{
    const QString path = filePath.isEmpty() ? tr("не выбран") : QDir::toNativeSeparators(filePath);
    QMessageBox::critical(this, tr("Ошибка привязок"),
        tr("%1\nФайл: %2\n%3\nРабочие привязки сохранены в памяти.")
            .arg(action, path, m_bindingManager->lastError()));
}

void MainWindow::saveBindings()
{
    const QString path = m_bindingManager->currentFilePath();
    if (!m_bindingManager->save())
        showBindingsError(tr("Не удалось сохранить привязки."), path);
}

SceneWindow* MainWindow::createPanelWindow(const QString& scenePath)
{
    QString viewName = QString("External View %1").arg(m_externalSceneCounter + 1);

    SceneWindow* window = new SceneWindow(viewName, this, m_bindingManager);
    window->setStyleSheet(styleSheet());
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setBridge(m_bridge);
    bindViewSettings(window->cabView());

    QString safeKey = QString::fromUtf8(scenePath.toUtf8().toBase64());

    QSettings settings("qt_cab", "CabinaViewer");
    QByteArray geometry = settings.value("panelWindows/" + safeKey + "/geometry").toByteArray();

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

    m_bridge->addCabView(window->cabView(), viewName, scenePath);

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
    m_external = window;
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
    m_viewName = window->viewName();
    rebuildComponents();
}

void MainWindow::onLoadJson()
{
    QSettings settings("qt_cab", "CabinaViewer");

    QString lastDir = settings.value("lastSceneDir", "").toString();

    QString fileName = QFileDialog::getOpenFileName(
        this, "Открыть сцену", lastDir, "JSON files (*.json);;All files (*.*)");

    if (fileName.isEmpty())
        return;

    if (loadScene(fileName))
        settings.setValue("lastSceneDir", QFileInfo(fileName).absolutePath());
}

bool MainWindow::loadScene(const QString& filePath)
{
    if (!m_cabView->loadJsonScene(filePath, m_bindingManager))
        return false;

    m_viewName = "Main View";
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
    if (!m_cabView->loadJsonScene(window->scenePath()))
        return;
    m_bridge->removeCabView(window->cabView());
    window->close();
    m_external = nullptr;
    m_viewName = "Main View";
    rebuildComponents();
    showPage(Panel);
    raise();
    activateWindow();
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
    settings.setValue(kRanetMemoryNameKey, m_ranetMemoryNameEdit->text().trimmed());
    settings.setValue(kRanetModelIndexKey, m_ranetModelIndexSpinBox->value());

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

    const auto paths = settings.value("session/rmpPaths").toStringList();
    QString mainScenePath = settings.value("session/mainScenePath").toString();
    QStringList panelScenePaths = settings.value("session/panelScenePaths").toStringList();

    if (!paths.isEmpty())
        loadMaps(paths);
    // 2. Restore Main Scene
    if (!mainScenePath.isEmpty())
        loadScene(mainScenePath);

    // 3. Restore Panel Windows
    for (const QString& scenePath : panelScenePaths) {
        createPanelWindow(scenePath);
    }

    qDebug() << "Session restored";
}

void MainWindow::restoreRanetConnectionSettings()
{
    QSettings settings("qt_cab", "CabinaViewer");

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
    if (!path.isEmpty() && !m_library.setLibraryPath(path))
        qWarning() << "Could not select component library:" << path;
}
