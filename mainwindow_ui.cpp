#include "mainwindow.h"
#include "panelscenario.h"
#include "scenarioeditor.h"
#include "interfaceappearance.h"
#include <QApplication>
#include <QPainter>
#include <QLabel>
#include "simplifielcabview.h"
#include "bindingeditorwidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <QDebug>
#include "viewersettings.h"
#include <QFileInfo>
#include <QDir>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QButtonGroup>
#include "panelinspectorwidget.h"
#include "selfcheckwidget.h"
#include <QTableWidget>
#include <QHeaderView>
#include <QStackedWidget>
#include <QShortcut>
#include <QScrollArea>
#include <QFile>
#include <QFrame>
#include <QStyle>

namespace {
constexpr int formWidth = 1372;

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
    layout->addWidget(label(title, "cardTitle"));
    return layout;
}

} // namespace

void MainWindow::reloadAppearance()
{
    auto colors = CabinaUi::currentColors();
    const bool dark = QColor(colors["surface"].toString()).lightness() < 128;
    const auto tone = [&](const QString& name, const char* night, const char* day, const char* fill) {
        colors.insert(name, dark ? night : day);
        colors.insert(name + "Fill", fill);
    };
    tone("read", "#85c1ff", "#175eaa", "#2463a5");
    tone("simulation", "#62deba", "#08694d", "#08755a");
    tone("write", "#ffc465", "#894900", "#945109");
    tone("links", "#c5a5ff", "#653bae", "#7144ae");
    tone("network", "#77d7ed", "#006480", "#08647c");
    if (m_colors == colors)
        return;

    QFile file(":/viewer.qss");
    if (!file.open(QFile::ReadOnly)) {
        qWarning() << file.errorString();
        return;
    }
    m_colors = colors;
    QString sheet = QString::fromUtf8(file.readAll());
    for (auto it = colors.cbegin(); it != colors.cend(); ++it)
        sheet.replace("@" + it.key() + "@", it.value().toString());

    auto theme = palette();
    const auto apply = [&](QPalette::ColorRole role, const QString& key) {
        theme.setColor(role, QColor(colors.value(key).toString()));
    };
    apply(QPalette::Window, "surface");
    apply(QPalette::WindowText, "foreground");
    apply(QPalette::Text, "foreground");
    apply(QPalette::Base, "base");
    apply(QPalette::AlternateBase, "card");
    apply(QPalette::Button, "button");
    apply(QPalette::ButtonText, "foreground");
    apply(QPalette::Light, "light");
    apply(QPalette::Midlight, "hover");
    apply(QPalette::Mid, "outline");
    apply(QPalette::Dark, "dark");
    apply(QPalette::Shadow, "shadow");
    apply(QPalette::PlaceholderText, "muted");
    apply(QPalette::Highlight, "accent");
    apply(QPalette::Link, "link");
    theme.setColor(QPalette::HighlightedText, Qt::white);
    setPalette(theme);
    setStyleSheet(sheet);
    m_cabView->setAppearance(colors);
    m_inspector->setAppearance(colors);
    m_selfCheck->setAppearance(colors);
    for (auto* window : m_panels) {
        window->setPalette(theme);
        window->setStyleSheet(sheet);
        window->setAppearance(colors);
    }

    const auto icon = [&colors](const QString& path, const QString& tone) {
        const QIcon source(":/icons/" + path + ".svg");
        QIcon result;
        for (auto state : { QIcon::Off, QIcon::On }) {
            auto pixmap = source.pixmap(48, 48);
            QPainter painter(&pixmap);
            painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
            painter.fillRect(pixmap.rect(), state == QIcon::On ? QColor(Qt::white) : QColor(colors.value(tone).toString()));
            painter.end();
            result.addPixmap(pixmap, QIcon::Normal, state);
        }
        return result;
    };
    m_aircraft->setPixmap(icon("aircraft", "read").pixmap(28, 28));
    m_settings->setIcon(icon("topbar/gear", "read"));
    m_cabins->setIcon(icon("topbar/folder", "read"));
    m_openCabin->setIcon(m_cabins->icon());
    m_demo->setIcon(icon("topbar/play", "simulation"));
    for (auto* recent : m_recent)
        recent->setIcon(icon("cockpit", "read"));
    m_nav[Files]->setIcon(icon("topbar/folder", "read"));
    m_nav[Panel]->setIcon(icon("cockpit", "simulation"));
    m_nav[Bindings]->setIcon(icon("links", "links"));
    m_nav[Diagnostics]->setIcon(icon("inspect", "write"));
    m_nav[Network]->setIcon(icon("network", "network"));
    m_modes[int(Mode::Simulation)]->setIcon(icon("topbar/play", "simulation"));
    m_modes[int(Mode::Read)]->setIcon(icon("receive", "read"));
    m_modes[int(Mode::Write)]->setIcon(icon("send", "write"));
    for (int i = 0; i < m_launch.size(); ++i)
        m_launch[i]->setIcon(m_modes[i]->icon());
    updateStatus();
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
        box->setContentsMargins(14, 6, 14, 6);
        box->setSpacing(6);
        return box;
    };
    auto* nav = row("header");
    nav->setContentsMargins(12, 8, 12, 8);
    nav->setSpacing(4);
    const QStringList pages { tr("Проект"), tr("Панель"), tr("Привязки"), tr("Диагностика"), tr("Подключение") };
    const QStringList tips {
        tr("Открыть сцену, проверить файлы и выбрать режим работы"),
        tr("Посмотреть кабину, выбрать прибор и управлять режимами"),
        tr("Связать свойство прибора с сигналом РАНЕТ"),
        tr("Сигналы, аудит РАНЕТ, журнал команд и самопроверка с отчётами"),
        tr("Настроить тестовую память или подключение к стенду")
    };
    const char* names[] = { "navFiles", "navPanel", "navBindings", "navInspector", "navNetwork" };
    for (int i = 0; i < pages.size(); ++i) {
        auto* b = button(pages[i], names[i]);
        b->setCheckable(true);
        b->setProperty("nav", true);
        b->setIconSize(QSize(19, 19));
        b->setToolTip(tips[i]);
        b->setAccessibleDescription(tips[i]);
        m_nav << b;
        connect(b, &QPushButton::clicked, this, [this, i] {
            if (i == Network)
                m_target = Mode::Read;
            showPage(Page(i));
        });
    }
    m_aircraft = label({});
    nav->addWidget(m_aircraft);
    m_title = label("Cabina Viewer", "sceneName");
    m_title->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    m_title->setMinimumWidth(80);
    m_title->setMaximumWidth(195);
    nav->addWidget(m_title);
    nav->addSpacing(6);
    auto* separator = new QFrame;
    separator->setObjectName("divider");
    separator->setFixedSize(1, 21);
    nav->addWidget(separator);
    nav->addSpacing(4);
    nav->addWidget(m_cabins = button(tr("Кабины"), "cabins"));
    connect(m_cabins, &QPushButton::clicked, this, [this] {
        if (m_panels.isEmpty()) {
            showPage(Home);
            return;
        }
        const auto file = QFileDialog::getOpenFileName(this, tr("Открыть кабину"),
            QFileInfo(m_projectFile).absolutePath(), tr("Кабины Viewer (*.cabin)"));
        if (!file.isEmpty())
            openCabin(file);
    });
    for (int page = Files; page < Network; ++page)
        nav->addWidget(m_nav[page]);
    nav->addWidget(m_status = label({}, "state"), 1);
    m_status->setWordWrap(true);
    m_status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    nav->addSpacing(4);
    nav->addWidget(m_nav[Network]);
    nav->addWidget(m_disconnect = button(tr("Отключить"), "disconnectPanel"));
    connect(m_disconnect, &QPushButton::clicked, this, [this] {
        if (m_connected && !m_connecting)
            changeConnection();
    });
    nav->addWidget(m_settings = button(tr("Настройки"), "engineeringMode"));
    m_settings->setCheckable(true);
    const auto describeSettings = [this](bool expanded) {
        m_settings->setText(expanded ? tr("Готово") : tr("Настройки"));
        m_settings->setToolTip(expanded ? tr("Вернуться к панели и скрыть инженерные инструменты")
                                        : tr("Проект, привязки, диагностика и подключение"));
    };
    describeSettings(false);
    connect(m_settings, &QPushButton::toggled, this, describeSettings);
    connect(m_settings, &QPushButton::clicked, this, [this](bool expanded) {
        if (expanded && m_bridge->operatingMode() == Mode::Write)
            requestMode(Mode::Read);
        const auto page = Page(m_pages->currentIndex());
        showPage(expanded ? (page == Home ? Files : page)
                          : (activeView()->scenePath().isEmpty() ? Home : Panel));
    });

    auto* modes = row("rail");
    m_modeRail = modes->parentWidget();
    modes->setContentsMargins(18, 8, 18, 8);
    modes->addWidget(m_modeLabel = label({}, "name"));
    auto* group = new QFrame;
    group->setObjectName("segments");
    auto* segments = new QHBoxLayout(group);
    segments->setContentsMargins(2, 2, 2, 2);
    segments->setSpacing(2);
    modes->addWidget(group);
    m_modes = { button(tr("Наблюдение"), "modeRead"), button(tr("Управление"), "modeWrite"),
        button(tr("Демонстрация"), "modeSimulation") };
    const QStringList hints { tr("Показывать на панели изменения ячеек РАНЕТ"),
        tr("Отправлять команды щелчком по выделенному прибору"),
        tr("Отключиться от памяти и перебирать все положения приборов") };
    for (const auto mode : { Mode::Simulation, Mode::Read, Mode::Write }) {
        const auto i = int(mode);
        auto* b = m_modes[i];
        b->setCheckable(true);
        b->setToolTip(hints[i]);
        segments->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, i] { requestMode(Mode(i)); });
    }
    modes->addSpacing(10);
    modes->addWidget(m_help = label({}, "hint"), 1);
    m_help->setWordWrap(true);
    m_help->setMinimumWidth(110);
    m_interrupt = button(tr("Имитировать обрыв"), "interruptTestFrames");
    m_interrupt->setToolTip(tr("Приостановить тестовые кадры и сбросить запись. После восстановления доступно только чтение."));
    modes->addWidget(m_interrupt);
    connect(m_interrupt, &QPushButton::clicked, this, [this] {
        const auto& frame = m_bridge->latestSnapshot();
        if (!frame.simulated() || m_connecting)
            return;
        const bool interrupt = frame.link() != ReadRanet::Link::Interrupted;
        m_target = Mode::Read;
        m_bridge->setOperatingMode(Mode::Read);
        updateAccess();
        m_interrupt->setEnabled(false);
        QMetaObject::invokeMethod(m_readRanet,
            [reader = m_readRanet, interrupt] { reader->setTestInterrupted(interrupt); });
    });
    m_cycle = new QWidget;
    auto* controls = new QHBoxLayout(m_cycle);
    controls->setContentsMargins(0, 0, 0, 0);
    m_speed = new QComboBox;
    m_speed->setObjectName("cycleSpeed");
    m_speed->setAccessibleName(tr("Скорость демонстрации"));
    m_speed->addItem("0,5 ×", .5);
    m_speed->addItem("1 ×", 1.);
    m_speed->addItem("2 ×", 2.);
    m_speed->setCurrentIndex(1);
    controls->addWidget(m_speed);
    controls->addWidget(m_pause = button(tr("Ⅱ  Пауза"), "pauseSimulation"));
    controls->addWidget(m_step = button(tr("▷  Шаг"), "stepSimulation"));
    m_scenario = new PanelScenario(m_cabView, m_bridge, this);
    m_scenarioEditor = new ScenarioEditor(m_scenario, m_cabView, this);
    controls->addWidget(m_openScenario = button(tr("Сценарии"), "openScenario"));
    m_openScenario->setToolTip(tr("Составьте сценарий или запишите действия мышью на основной панели без РАНЕТ"));
    controls->addWidget(m_pauseScenario = button({}, "pauseScenario"));
    controls->addWidget(m_stepScenario = button(tr("Шаг"), "stepScenario"));
    controls->addWidget(m_stopScenario = button(tr("■  Стоп"), "stopScenario"));
    connect(m_openScenario, &QPushButton::clicked, this, [this] { m_scenarioEditor->edit(m_id, m_key); });
    connect(m_pauseScenario, &QPushButton::clicked, m_scenario, &PanelScenario::togglePause);
    connect(m_stepScenario, &QPushButton::clicked, m_scenario, &PanelScenario::advance);
    connect(m_stopScenario, &QPushButton::clicked, this, [this] {
        m_scenario->stop();
        m_scenarioEditor->edit();
    });
    m_pause->setToolTip(tr("Остановить или продолжить автоматическую смену положений"));
    m_step->setToolTip(tr("Поставить демонстрацию на паузу и показать следующее положение"));
    m_speed->setToolTip(tr("Скорость автоматической смены положений"));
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

    auto* windows = row("windows");
    m_windowBar = windows->parentWidget();
    windows->addWidget(label(tr("Приборы и связи"), "fileTitle"));
    m_views = new QComboBox;
    m_views->setObjectName("activePanel");
    m_views->setAccessibleName(tr("Панель для просмотра приборов и привязок"));
    m_views->setMinimumWidth(210);
    m_views->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    windows->addWidget(m_views, 1);
    windows->addWidget(m_windowSummary = label({}, "purpose"));
    auto* show = button(tr("Показать окно"), "showPanelWindow");
    windows->addWidget(show);
    connect(show, &QPushButton::clicked, this, [this] {
        showPage(Panel);
        auto* window = activeView()->window();
        if (window->isMinimized()) window->showNormal();
        window->raise();
        window->activateWindow();
    });
    connect(m_views, &QComboBox::activated, this, [this] {
        if (m_pages->currentIndex() == Diagnostics)
            m_inspector->limitToPanel();
        m_viewName = m_views->currentData().toString();
        m_search->clear();
        rebuildComponents();
    });
    m_pages = new QStackedWidget;
    layout->addWidget(m_pages, 1);
    const auto addForm = [this](QWidget* form) {
        auto* scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        auto* canvas = new QWidget;
        canvas->setObjectName("base");
        auto* content = new QHBoxLayout(canvas);
        content->setContentsMargins(0, 0, 0, 0);
        form->setMaximumWidth(formWidth);
        content->addWidget(form);
        scroll->setWidget(canvas);
        canvas->setAttribute(Qt::WA_StyledBackground, true);
        canvas->setAutoFillBackground(false);
        m_pages->addWidget(scroll);
    };
    addForm(filesPage());
    m_pages->addWidget(panelPage(nav));
    addForm(m_bindingEditor = new BindingEditorWidget(m_bridge, this));
    m_selfCheck = new SelfCheckWidget(m_bridge);
    m_pages->addWidget(m_inspector = new PanelInspectorWidget(m_bridge, m_pages, m_selfCheck));
    auto* find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, this, [this] {
        QLineEdit* field = nullptr;
        switch (m_pages->currentIndex()) {
        case Panel:
            m_toggle->setChecked(true);
            field = m_search;
            break;
        case Bindings: field = m_bindingEditor->searchField(); break;
        case Diagnostics: field = m_inspector->searchField(); break;
        default: return;
        }
        field->setFocus(Qt::ShortcutFocusReason);
        field->selectAll();
    });
    addForm(networkPage());
    addForm(homePage());
    auto* previewBar = row("constructorBar");
    previewBar->parentWidget()->hide();
    auto* origin = label(tr("F6   ·   Constructor"), "fileTitle");
    previewBar->addWidget(origin);
    m_constructorStatus = label({}, "constructorStatus");
    m_constructorStatus->setWordWrap(true);
    m_constructorStatus->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    previewBar->addSpacing(10);
    previewBar->addWidget(m_constructorStatus, 1);
    m_applyToConstructor = button(tr("Применить в Constructor"), "applyToConstructor");
    m_applyToConstructor->setProperty("primary", true);
    m_applyToConstructor->setToolTip(tr("Заменить привязки исходной сцены сохранёнными правками из копии. Сама сцена не изменится."));
    previewBar->addWidget(m_applyToConstructor);
    connect(m_applyToConstructor, &QPushButton::clicked, this, &MainWindow::applyToConstructor);
    auto* footer = row("footer");
    m_footer = footer->parentWidget();
    footer->addWidget(m_count = label({}));
    footer->addStretch();
    footer->addWidget(m_filename = label({}));
}

QWidget* MainWindow::panelPage(QHBoxLayout* header)
{
    auto* page = new QWidget;
    auto* box = new QHBoxLayout(page);
    box->setContentsMargins(5, 5, 5, 5);
    box->setSpacing(5);
    auto* board = new QFrame;
    board->setObjectName("board");
    box->addWidget(board, 1);
    auto* main = new QVBoxLayout(board);
    main->setContentsMargins(10, 8, 10, 5);
    m_panelTools = new QWidget;
    auto* controls = new QHBoxLayout(m_panelTools);
    controls->setContentsMargins(0, 0, 0, 0);
    controls->setSpacing(4);
    header->insertWidget(header->indexOf(m_nav[Files]), m_panelTools, 0, Qt::AlignLeft);
    const auto action = [controls](const QString& text, const char* name) {
        auto* b = button(text, name);
        controls->addWidget(b);
        return b;
    };
    auto* zoomOut = action("−", "zoomOut");
    zoomOut->setAccessibleName(tr("Уменьшить"));
    connect(zoomOut, &QPushButton::clicked, this, [this] { activeView()->changeZoom(.8); });
    controls->addWidget(m_zoom = label("100%", "zoom"));
    m_zoom->setMinimumWidth(45);
    m_zoom->setAlignment(Qt::AlignCenter);
    auto* zoomIn = action("+", "zoomIn");
    zoomIn->setAccessibleName(tr("Увеличить"));
    connect(zoomIn, &QPushButton::clicked, this, [this] { activeView()->changeZoom(1.25); });
    auto* fit = action(tr("Вписать"), "fitPanel");
    connect(fit, &QPushButton::clicked, this, [this] { activeView()->fitPanel(); });
    const auto shortcut = [page](QPushButton* b, const QKeySequence& sequence) {
        auto* key = new QShortcut(sequence, page);
        QObject::connect(key, &QShortcut::activated, b, &QPushButton::click);
    };
    shortcut(zoomIn, QKeySequence::ZoomIn);
    shortcut(zoomIn, QKeySequence(Qt::CTRL | Qt::Key_Equal));
    shortcut(zoomOut, QKeySequence::ZoomOut);
    shortcut(fit, QKeySequence(Qt::CTRL | Qt::Key_0));
    zoomIn->setToolTip(tr("Увеличить · Ctrl +"));
    zoomOut->setToolTip(tr("Уменьшить · Ctrl −"));
    fit->setToolTip(tr("Вписать панель в окно · Ctrl 0"));
    m_focus = action(tr("К прибору"), "focusObject");
    m_focus->setToolTip(tr("Приблизить выбранный прибор · Enter в списке"));
    connect(m_focus, &QPushButton::clicked, this, [this] { activeView()->focusObject(m_id); });
    m_mark = action(tr("Метки"), "markers");
    m_mark->setToolTip(tr("Обвести приборы на панели, чтобы найти их границы"));
    m_mark->setCheckable(true);
    connect(m_mark, &QPushButton::toggled, this, [this](bool on) { activeView()->setMarkers(on); });
    controls->addStretch();
    auto* full = action(tr("На весь экран"), "fullScreen");
    full->setToolTip(tr("Полный экран · F11"));
    full->setShortcut(Qt::Key_F11);
    connect(
        full, &QPushButton::clicked, this, [this] { isFullScreen() ? showMaximized() : showFullScreen(); });
    m_panelButton = action(tr("↗ Окно"), "openPanel");
    m_panelButton->setToolTip(tr("Перенести панель в отдельное окно для второго монитора"));
    connect(m_panelButton, &QPushButton::clicked, this, &MainWindow::openCurrentSceneAsPanelWindow);
    m_addPanel = action(tr("+ Панель"), "addPanel");
    m_addPanel->setToolTip(tr("Открыть сцены Constructor в отдельных окнах с общим режимом работы"));
    connect(m_addPanel, &QPushButton::clicked, this, &MainWindow::choosePanels);
    m_toggle = action(tr("Приборы"), "toggleSidebar");
    m_toggle->setToolTip(tr("Показать или скрыть список приборов · Ctrl+F для поиска"));
    m_toggle->setCheckable(true);
    main->addWidget(m_cabView, 1);
    m_return = button(tr("Вернуть панель из отдельного окна"), "returnPanel");
    main->addWidget(m_return, 0, Qt::AlignCenter);
    connect(m_return, &QPushButton::clicked, this, [this] {
        returnPanel(qobject_cast<SceneWindow*>(activeView()->window()));
    });
    m_feedback = label({});
    m_feedback->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_side = new QFrame;
    m_side->setObjectName("side");
    m_side->setFixedWidth(346);
    m_side->hide();
    connect(m_toggle, &QPushButton::toggled, m_side, &QWidget::setVisible);
    connect(m_toggle, &QPushButton::toggled, this, &MainWindow::refreshValues);
    box->addWidget(m_side);
    auto* sidebar = new QVBoxLayout(m_side);
    sidebar->setContentsMargins(14, 14, 14, 12);
    auto* head = new QHBoxLayout;
    head->addWidget(label(tr("Приборы"), "cardTitle"));
    head->addStretch();
    head->addWidget(m_total = label({}));
    sidebar->addLayout(head);
    m_search = new QLineEdit;
    m_search->setObjectName("componentSearch");
    m_search->setAccessibleName(tr("Поиск компонента"));
    m_search->setClearButtonEnabled(true);
    m_search->setPlaceholderText(tr("Найти прибор   ·   Ctrl+F"));
    sidebar->addWidget(m_search);
    m_commandsOnly = new QCheckBox(tr("Только управляемые приборы"));
    m_commandsOnly->setObjectName("commandsOnly");
    m_commandsOnly->hide();
    sidebar->addWidget(m_commandsOnly);
    connect(m_commandsOnly, &QCheckBox::toggled, this, &MainWindow::filterComponents);
    m_components = new QTableWidget(0, 2);
    m_components->setObjectName("components");
    m_components->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_components->setSelectionMode(QAbstractItemView::SingleSelection);
    m_components->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_components->verticalHeader()->hide();
    m_components->horizontalHeader()->hide();
    m_components->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_components->setColumnWidth(1, 103);
    m_components->verticalHeader()->setDefaultSectionSize(32);
    m_components->setShowGrid(false);
    m_components->setWordWrap(false);
    m_components->setAlternatingRowColors(true);
    sidebar->addWidget(m_components, 1);
    m_noResults = label(tr("Совпадений нет. Измените запрос."));
    m_noResults->setAlignment(Qt::AlignCenter);
    sidebar->addWidget(m_noResults);
    connect(m_components, &QTableWidget::currentCellChanged, this, [this](int row) {
        if (row >= 0) {
            const auto id = m_components->item(row, 0)->data(Qt::UserRole).toString();
            if (id != m_id)
                selectComponent(id);
        }
    });
    connect(m_components, &QTableWidget::cellActivated, this, [this] { activeView()->focusObject(m_id); });
    connect(m_search, &QLineEdit::textChanged, this, &MainWindow::filterComponents);
    connect(m_search, &QLineEdit::returnPressed, this, [this] {
        for (int i = 0; i < m_components->rowCount(); ++i) {
            if (!m_components->isRowHidden(i)) {
                m_components->setCurrentCell(i, 0);
                m_components->setFocus();
                activeView()->focusObject(m_id);
                break;
            }
        }
    });
    auto* card = new QFrame;
    card->setObjectName("instrumentCard");
    main->addWidget(card);
    main->addWidget(m_feedback);
    auto* details = new QBoxLayout(QBoxLayout::LeftToRight, card);
    details->setContentsMargins(14, 8, 14, 8);
    details->setSpacing(12);
    const auto column = [details] {
        auto* box = new QVBoxLayout;
        box->setSpacing(3);
        details->addLayout(box, 1);
        return box;
    };
    auto* identity = column();
    identity->addWidget(m_selection = label({}, "instrumentReadout"));
    identity->addWidget(m_purpose = label({}, "instrumentPurpose"));
    auto* reading = column();
    reading->addWidget(m_property = new QComboBox);
    m_property->setObjectName("panelProperty");
    m_property->setAccessibleName(tr("Свойство выбранного прибора"));
    m_property->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    connect(m_property, &QComboBox::activated, this, [this] {
        m_key = m_property->currentData().toString();
        if (auto* panel = qobject_cast<SceneWindow*>(activeView()->window()))
            panel->setSelection(m_id, m_key);
        refreshValues();
    });
    reading->addWidget(m_value = label({}, "instrumentValue"));
    auto* interaction = column();
    interaction->addWidget(m_action = label({}, "componentAction"));
    interaction->addWidget(m_signal = label({}, "instrumentSignal"));
    for (auto* text : {m_selection, m_purpose, m_value, m_action, m_signal})
        text->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_action->setWordWrap(true);
    m_purpose->setWordWrap(true);
    m_signal->setWordWrap(true);
    auto* engineering = new QVBoxLayout;
    details->addLayout(engineering);
    engineering->setSpacing(5);
    engineering->addWidget(m_source = label({}));
    m_source->setWordWrap(true);
    engineering->addWidget(m_details = label({}));
    engineering->addWidget(m_bind = button(tr("Открыть привязку  →"), "editComponent"));
    card->setFixedHeight(78);
    connect(m_bind, &QPushButton::clicked, this, &MainWindow::openBindingEditor);
    // Keep a single set of zoom controls and shortcuts in both layouts.
    connect(m_settings, &QPushButton::toggled, this, [this, header, main, card, sidebar, details, full](bool expanded) {
        // Do not let both toolbars contribute to the window's minimum width during the move.
        m_panelTools->hide();
        full->setText(expanded ? tr("⛶  F11") : tr("На весь экран"));
        full->setAccessibleName(tr("На весь экран"));
        if (expanded)
            main->insertWidget(0, m_panelTools);
        else
            header->insertWidget(header->indexOf(m_nav[Files]), m_panelTools, 0, Qt::AlignLeft);
        card->hide();
        details->setDirection(expanded ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        details->setSpacing(expanded ? 5 : 12);
        for (auto* text : {m_selection, m_value})
            text->setWordWrap(expanded);
        if (expanded) {
            card->setMinimumHeight(0);
            card->setMaximumHeight(QWIDGETSIZE_MAX);
            sidebar->addWidget(card);
        } else {
            card->setFixedHeight(78);
            main->insertWidget(main->indexOf(m_feedback), card);
        }
        card->show();
        m_toggle->setChecked(expanded);
        filterComponents();
        updateConstructorBar();
    });
    return page;
}

QWidget* MainWindow::homePage()
{
    auto* page = new QWidget;
    page->setObjectName("homePage");
    auto* outer = new QHBoxLayout(page);
    outer->setContentsMargins(26, 22, 26, 22);
    auto* center = new QWidget;
    center->setMaximumWidth(860);
    outer->addWidget(center);
    auto* layout = new QVBoxLayout(center);
    layout->setSpacing(12);
    layout->addStretch(1);
    layout->addWidget(label(tr("Выберите кабину"), "heading"));
    layout->addWidget(m_homeHint = label({}, "purpose"));
    m_homeHint->setWordWrap(true);
    auto* actions = new QHBoxLayout;
    actions->setSpacing(14);
    layout->addLayout(actions);
    const auto option = [actions](QPushButton* b, const QString& description) {
        b->setIconSize(QSize(26, 26));
        b->setAccessibleDescription(description);
        auto* column = new QVBoxLayout;
        column->setSpacing(7);
        column->addWidget(b);
        auto* caption = label(description, "purpose");
        caption->setWordWrap(true);
        column->addWidget(caption);
        actions->addLayout(column, 1);
    };
    option(m_openCabin = button(tr("Открыть кабину"), "openCabin"),
           tr("Кабина Viewer (.cabin) или сцена Constructor (.json)"));
    option(m_demo = button(tr("Запустить демонстрацию"), "demoCabin"),
           tr("Су-27УБ · приборы переключаются сами"));
    connect(m_openCabin, &QPushButton::clicked, this, &MainWindow::onLoadJson);
    connect(m_demo, &QPushButton::clicked, this, [this] { openCabin(demoScene()); });
    layout->addSpacing(16);
    layout->addWidget(label(tr("Открыть недавний проект"), "cardTitle"));
    layout->addWidget(m_recentEmpty = label(tr("Здесь появятся последние открытые кабины."), "purpose"));
    for (int i = 0; i < 4; ++i) {
        auto* recent = button({});
        recent->setObjectName("recentCabin" + QString::number(i));
        recent->setProperty("recent", true);
        layout->addWidget(recent);
        m_recent << recent;
        connect(recent, &QPushButton::clicked, this, [this, recent] {
            openCabin(recent->property("scenePath").toString());
        });
    }
    layout->addStretch(2);
    return page;
}

QWidget* MainWindow::filesPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(26, 20, 26, 12);
    layout->setSpacing(16);
    auto* heading = new QHBoxLayout;
    layout->addLayout(heading);
    auto* intro = new QVBoxLayout;
    intro->setSpacing(4);
    intro->addWidget(label(tr("Настройка проекта"), "pageTitle"));
    m_projectHint = label({}, "projectHint");
    m_projectHint->setWordWrap(true);
    intro->addWidget(m_projectHint);
    heading->addLayout(intro, 1);
    m_showPaths = new QCheckBox(tr("Показать пути к файлам"));
    m_showPaths->setObjectName("showPaths");
    m_showPaths->setCursor(Qt::PointingHandCursor);
    heading->addWidget(m_showPaths);
    heading->addWidget(m_saveCabin = button(tr("Сохранить кабину…"), "saveCabin"));
    connect(m_saveCabin, &QPushButton::clicked, this, &MainWindow::saveCabinAs);
    connect(m_showPaths, &QCheckBox::toggled, this, &MainWindow::updateProject);

    auto* columns = new QHBoxLayout;
    columns->setSpacing(20);
    layout->addLayout(columns);
    auto* files = new QVBoxLayout;
    files->setSpacing(16);
    columns->addLayout(files, 3);

    const auto card = [](QBoxLayout* parent, int step, const QString& title, const QString& purpose) {
        auto* frame = new QFrame;
        frame->setObjectName("projectCard");
        parent->addWidget(frame);
        auto* content = new QVBoxLayout(frame);
        content->setContentsMargins(20, 18, 20, 18);
        content->setSpacing(12);
        auto* header = new QHBoxLayout;
        header->setSpacing(10);
        auto* number = label(QString::number(step), "stepNumber");
        number->setAlignment(Qt::AlignCenter);
        number->setFixedSize(28, 28);
        header->addWidget(number);
        header->addWidget(label(title, "cardTitle"));
        header->addStretch();
        header->addWidget(label(purpose, "purpose"));
        content->addLayout(header);
        return content;
    };
    const auto file = [](QVBoxLayout* box, ProjectFile& row, const QString& title,
                          const QString& action, const char* id, const QString& help) {
        auto* line = new QFrame;
        line->setFixedHeight(1);
        line->setObjectName("projectLine");
        box->addWidget(line);
        auto* fields = new QHBoxLayout;
        fields->setSpacing(12);
        row.state = label({}, "fileState");
        row.state->setAlignment(Qt::AlignCenter);
        row.state->setFixedSize(23, 23);
        fields->addWidget(row.state);
        auto* text = new QVBoxLayout;
        text->setSpacing(3);
        text->addWidget(label(title, "fileTitle"));
        row.name = label({}, "fileName");
        row.name->setWordWrap(true);
        row.name->setMinimumWidth(96);
        row.name->setTextInteractionFlags(Qt::TextSelectableByMouse);
        text->addWidget(row.name);
        fields->addLayout(text, 1);
        row.browse = button(action, id);
        row.browse->setToolTip(help);
        row.browse->setAccessibleDescription(help);
        fields->addWidget(row.browse);
        box->addLayout(fields);
        row.path = label({}, "filePath");
        row.path->setMinimumWidth(120);
        row.path->setWordWrap(true);
        row.path->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        box->addWidget(row.path);
    };
    auto* scene = card(files, 1, tr("Кабина"), tr("Для всех режимов"));
    file(scene, m_libraryFile, tr("Библиотека компонентов"), tr("Выбрать папку"), "chooseLibrary",
        tr("Укажите общую с Конструктором папку ComponentLibrary. В ней хранятся приборы."));
    connect(m_libraryFile.browse, &QPushButton::clicked, this, &MainWindow::selectComponentLibrary);
    connect(&m_library, &ComponentLibrarySettings::libraryPathChanged, this, &MainWindow::updateProject);
    file(scene, m_sceneFile, tr("Сцена кабины"), tr("Открыть…"), "chooseScene",
        tr("Выберите JSON из Конструктора. Viewer автоматически откроет соседний файл привязок."));
    m_sceneFile.path->setObjectName("scenePath");
    connect(m_sceneFile.browse, &QPushButton::clicked, this, &MainWindow::onLoadJson);
    auto* tools = new QHBoxLayout;
    tools->setSpacing(10);
    scene->addLayout(tools);
    tools->addWidget(label(tr("Язык приборов"), "fileTitle"));
    m_cockpitLanguage = new QComboBox;
    m_cockpitLanguage->setAccessibleName(tr("Язык приборов"));
    m_cockpitLanguage->addItem("Русский", "ru");
    m_cockpitLanguage->addItem("English", "en");
    auto settings = viewerSettings();
    m_cockpitLanguage->setCurrentIndex(
        qMax(0, m_cockpitLanguage->findData(settings.value("cockpitLanguage", "ru"))));
    connect(m_cockpitLanguage, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_isolatedLaunch)
            viewerSettings().setValue("cockpitLanguage", m_cockpitLanguage->currentData());
    });
    tools->addWidget(m_cockpitLanguage);
    tools->addStretch();
    m_addProjectPanel = button(tr("+ Добавить панель"), "addProjectPanel");
    tools->addWidget(m_addProjectPanel);
    connect(m_addProjectPanel, &QPushButton::clicked, this, &MainWindow::choosePanels);
    m_externalButton = button(tr("↗  В отдельное окно"));
    tools->addWidget(m_externalButton);
    connect(m_externalButton, &QPushButton::clicked, this, &MainWindow::openCurrentSceneAsPanelWindow);
    scene->addStretch();

    auto* signalsCard = card(files, 2, tr("Данные РАНЕТ"), tr("Для чтения и записи"));
    file(signalsCard, m_mapFile, tr("Карта сигналов"), tr("Выбрать RMP"), "chooseMaps",
        tr("Карта содержит имена и адреса сигналов. Можно выбрать несколько файлов."));
    connect(m_mapFile.browse, &QPushButton::clicked, this, [this] {
        const auto files = QFileDialog::getOpenFileNames(this, tr("Выберите одну или несколько карт"),
            QFileInfo(m_loadedRmpPaths.value(0)).absolutePath(), tr("Карты РАНЕТ (*.rmp)"));
        if (!files.isEmpty()) {
            m_projectFile.clear();
            loadMaps(files);
        }
    });
    file(signalsCard, m_bindingFile, tr("Привязки приборов"), tr("Открыть JSON"), "chooseBindings",
        tr("Выберите файл .bindings.json, который связывает приборы с ячейками РАНЕТ."));
    connect(m_bindingFile.browse, &QPushButton::clicked, this, &MainWindow::loadBindingsManually);
    auto* summary = new QHBoxLayout;
    signalsCard->addLayout(summary);
    m_catalogStatus = label({}, "catalogStatus");
    m_catalogStatus->setMinimumWidth(140);
    m_catalogStatus->setWordWrap(true);
    m_catalogStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
    summary->addWidget(m_catalogStatus, 1);
    m_exportBindings = button(tr("Сохранить привязки как…"), "exportBindings");
    summary->addWidget(m_exportBindings);
    connect(m_exportBindings, &QPushButton::clicked, this, &MainWindow::exportBindingsAs);
    signalsCard->addStretch();

    auto* launch = card(columns, 3, tr("Выберите режим"), {});
    columns->setStretch(1, 2);
    m_preview = label({}, "scenePreview");
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setFixedHeight(170);
    m_preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_preview->setToolTip(tr("Снимок текущей сцены. Откройте панель для просмотра в реальном времени."));
    launch->addWidget(m_preview);
    m_previewTitle = label({}, "previewTitle");
    m_previewTitle->setAlignment(Qt::AlignCenter);
    launch->addWidget(m_previewTitle);
    m_launch.resize(m_modes.size());
    m_launchHint.resize(m_modes.size());
    const char* ids[] = { "startRead", "startWrite", "startSimulation" };
    for (auto mode : { Mode::Simulation, Mode::Read, Mode::Write }) {
        const int i = int(mode);
        auto* start = button({}, ids[i]);
        m_launch[i] = start;
        start->setProperty("launch", true);
        start->setAccessibleName(m_modes[i]->text());
        start->setIconSize(QSize(24, 24));
        auto* inside = new QHBoxLayout(start);
        inside->setContentsMargins(52, 5, 12, 5);
        auto* text = new QVBoxLayout;
        text->setSpacing(2);
        auto* title = label(m_modes[i]->text(), "modeTitle");
        m_launchHint[i] = label({}, "modeHint");
        m_launchHint[i]->setMinimumWidth(150);
        m_launchHint[i]->setWordWrap(true);
        text->addWidget(title);
        text->addWidget(m_launchHint[i]);
        inside->addLayout(text, 1);
        inside->addWidget(label("→", "launchArrow"));
        for (auto* child : start->findChildren<QLabel*>())
            child->setAttribute(Qt::WA_TransparentForMouseEvents);
        launch->addWidget(start);
        connect(start, &QPushButton::clicked, this, [this, mode] {
            if (m_connected && mode == Mode::Write && !m_bridge->latestSnapshot().simulated()) {
                // Real writes are always armed explicitly from the panel.
                showPage(Panel);
                return;
            }
            requestMode(mode);
        });
    }
    launch->addStretch();
    layout->addStretch();
    return page;
}

namespace {
void styleFlag(QWidget* widget, const char* property, bool enabled)
{
    if (widget->property(property).toBool() == enabled)
        return;
    widget->setProperty(property, enabled);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}
}

void MainWindow::ProjectFile::display(const QStringList& paths, bool showPaths, bool ready, const QString& emptyText)
{
    QStringList names;
    for (const auto& file : paths)
        if (!file.isEmpty())
            names << QFileInfo(file).fileName();
    const QString full = QDir::toNativeSeparators(paths.join("\n"));
    path->setText(full);
    path->setVisible(showPaths && !full.isEmpty());
    name->setText(names.isEmpty() ? emptyText : names.join(", "));
    name->setToolTip(full);
    state->setText(ready ? "✓" : "–");
    state->setAccessibleName(ready ? tr("Загружено") : tr("Требуется настройка"));
    styleFlag(state, "ready", ready);
    styleFlag(name, "ready", ready);
}

void MainWindow::updatePreview()
{
    auto* view = activeView();
    if (view->scenePath().isEmpty()) {
        m_preview->setText(tr("Здесь появится ваша кабина"));
        return;
    }
    const auto image = view->scenePreview();
    if (image.isNull()) {
        m_preview->setText(tr("Сцена загружена. Откройте панель для просмотра."));
        return;
    }
    const auto ratio = m_preview->devicePixelRatioF();
    auto pixmap = QPixmap::fromImage(image.scaled(QSize(320, 170) * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    pixmap.setDevicePixelRatio(ratio);
    m_preview->setPixmap(pixmap);
}

void MainWindow::updateProject()
{
    const auto& snapshot = m_bridge->latestSnapshot();
    const auto scene = activeView()->scenePath();
    const auto library = activeView()->componentLibraryPath();
    const bool loaded = !scene.isEmpty();
    const bool mapped = snapshot.sourceCount() > 0;
    const bool hasBindings = !activeBindings()->bindings().isEmpty();
    const bool paths = m_showPaths->isChecked();
    m_libraryFile.display({ library }, paths, !library.isEmpty(), tr("Выберите папку ComponentLibrary"));
    m_sceneFile.display({ scene }, paths, loaded, tr("Откройте JSON из Конструктора"));
    m_mapFile.display(m_loadedRmpPaths, paths, mapped, tr("Выберите файл .rmp"));
    m_nav[Diagnostics]->setText(m_issues ? tr("Диагностика · %1").arg(m_issues) : tr("Диагностика"));
    styleFlag(m_nav[Diagnostics], "invalid", m_issues > 0);
    m_bindingFile.display({ activeBindings()->currentFilePath() }, paths, hasBindings && !m_issues,
                          tr("Загрузятся вместе со сценой"));
    const bool unsaved = activeBindings()->hasUnsavedChanges();
    m_exportBindings->setEnabled(!activeBindings()->currentFilePath().isEmpty() || unsaved);
    if (unsaved)
        m_bindingFile.name->setText(m_bindingFile.name->text() + tr("  ·  изменения не сохранены"));
    m_sceneFile.browse->setEnabled(!m_loading && !m_connecting && !m_connected);
    m_saveCabin->setEnabled(loaded && !m_loading && !m_connecting && m_constructorSession.isEmpty());
    m_saveCabin->setToolTip(m_constructorSession.isEmpty()
        ? tr("Сохранить состав кабины, расположение окон и ссылки на файлы. Сами файлы остаются на месте.")
        : tr("Откройте сохранённую сцену в самостоятельном Viewer, чтобы собрать кабину."));
    m_bindingFile.browse->setEnabled(loaded);
    styleFlag(m_libraryFile.browse, "primary", library.isEmpty());
    styleFlag(m_sceneFile.browse, "primary", !library.isEmpty() && !loaded);
    const bool active = m_bridge->operatingMode() == Mode::Simulation;
    m_projectHint->setText(library.isEmpty() ? tr("Откройте файл кабины или укажите папку с приборами из Конструктора.")
        : !loaded ? tr("Откройте сцену кабины. Для демонстрации больше ничего не потребуется.")
        : m_issues ? tr("Проверьте ошибки в «Диагностике». Демонстрация доступна без подключения.")
        : !mapped ? tr("Можно запустить демонстрацию. Для обмена с РАНЕТ добавьте карту сигналов.")
        : !hasBindings ? tr("Для обмена с РАНЕТ откройте файл привязок или создайте связи в разделе «Привязки».")
        : tr("Файлы загружены. Запустите демонстрацию без стенда или выберите режим обмена с РАНЕТ."));
    if (!m_projectFile.isEmpty())
        m_projectHint->setText((paths ? QDir::toNativeSeparators(m_projectFile) : QFileInfo(m_projectFile).fileName())
            + "   ·   " + m_projectHint->text());
    const auto summary = tr("Загружено сигналов %1   ·   Привязок %2").arg(snapshot.sourceCount()).arg(activeBindings()->bindings().size());
    QStringList names = snapshot.ambiguousNames().values();
    m_catalogStatus->setText(m_loading ? tr("Проверяем карты…")
        : !m_catalogError.isEmpty() ? m_catalogError
        : m_connected ? tr("Чтобы сменить карту, отключитесь в разделе «Подключение».")
        : !mapped ? tr("Этот раздел можно пропустить для демонстрации.")
        : m_issues ? summary + tr("\nОшибок в привязках %1. Подробности в «Диагностике».").arg(m_issues)
        : summary + (!names.isEmpty() ? tr("   ·   Имён с разными адресами %1").arg(names.size()) : QString()));
    styleFlag(m_catalogStatus, "invalid", !m_catalogError.isEmpty() || (mapped && m_issues));
    names.sort();
    if (m_catalogError.isEmpty())
        m_catalogStatus->setToolTip(names.isEmpty() ? QString()
            : tr("Для этих сигналов выбирайте конкретный адрес в «Привязках»\n%1").arg(names.join(", ")));
    m_previewTitle->setText(loaded ? m_count->text() : tr("Сцена не выбрана"));
    if (!loaded)
        m_preview->setText(tr("Здесь появится ваша кабина"));
    const bool canLaunch = loaded && !m_connecting;
    const bool canRead = canLaunch && !m_loading && mapped && (m_linked || (testSource() && m_separateModel->isChecked()));
    const bool live = m_connected && !snapshot.simulated();
    m_launch[int(Mode::Simulation)]->setEnabled(canLaunch);
    m_launch[int(Mode::Read)]->setEnabled(canRead);
    m_launch[int(Mode::Write)]->setEnabled(canRead && m_writable > 0 && (!m_connected || snapshot.writable()));
    m_launchHint[int(Mode::Simulation)]->setText(active && loaded
        ? (m_bridge->simulationPaused() ? tr("Открыть панель · на паузе") : tr("Приборы переключаются сами"))
        : m_connected ? tr("Отключить обмен и запустить перебор") : tr("Автоматическая смена показаний без стенда"));
    m_launchHint[int(Mode::Read)]->setText(tr("Показания следуют за сигналами"));
    m_launchHint[int(Mode::Write)]->setText(live ? tr("Открыть панель для включения записи")
        : tr("Нажатие на прибор отправляет команду"));
    for (int i = 0; i < m_launch.size(); ++i) {
        auto* start = m_launch[i];
        const QString explanation = !loaded ? tr("Сначала откройте сцену кабины.")
            : !start->isEnabled() && (!mapped || !hasBindings) ? tr("Проверьте карту сигналов и привязки.")
            : !start->isEnabled() && !m_writable ? tr("Нет доступных команд записи. Проверьте привязки.")
            : m_launchHint[i]->text();
        start->setToolTip(explanation);
        start->setAccessibleDescription(explanation);
    }
}

void MainWindow::updateConnectionSummary()
{
    const auto& frame = m_bridge->latestSnapshot();
    const bool test = testSource();
    const bool peer = test && m_separateModel->isChecked();
    const bool write = test && m_target == Mode::Write;
    const bool editable = !m_loading && !m_connecting && !m_connected;
    const bool loaded = !activeView()->scenePath().isEmpty();
    const int index = m_ranetModelIndexSpinBox->value();
    const bool mapped = frame.sourceCount() > 0;
    const bool matches = mapped && frame.matchesModel(index);
    const auto indices = frame.modelIndices();
    const auto channels = frame.modelPid() ? frame.testChannels()
        : peer && loaded ? m_bridge->testChannels() : QList<ReadRanet::TestChannel>();
    const int extra = std::count_if(channels.cbegin(), channels.cend(), [](const auto& ch) { return ch.writable; });
    const int commands = m_writable + (editable ? extra : 0);
    const bool noBindings = !m_linked && channels.isEmpty();
    QStringList choices;
    for (int i : indices)
        choices << QString::number(i);

    // One readiness decision drives both the action and its explanation.
    QString problem;
    if (!loaded)
        problem = tr("Откройте сцену кабины в проекте.");
    else if (!mapped)
        problem = tr("Выберите карту сигналов RMP в проекте. Для демонстрации карта не нужна.");
    else if (!matches)
        problem = tr("Индекс %1 отсутствует в карте. Доступны индексы %2.").arg(index).arg(choices.join(", "));
    else if (peer && (index != MODEL_INDEX_KAB || indices.size() != 1))
        problem = tr("Для CabinaModel нужна карта ModelKab с единственным индексом %1.").arg(MODEL_INDEX_KAB);
    else if (!test && m_ranetMemoryNameEdit->text().trimmed().isEmpty())
        problem = tr("Введите имя общей памяти стенда.");
    else if (noBindings)
        problem = test && !peer ? tr("Нет привязок. Включите CabinaModel для проверки во временной памяти.")
                                 : tr("Нет привязок к сигналам. Откройте диагностику или файл привязок в проекте.");
    else if (write && !commands)
        problem = tr("Нет доступных команд. Проверьте привязки или выберите «Наблюдение».");

    m_demoSource->setEnabled(editable && loaded);
    m_testSource->setEnabled(editable);
    m_standSource->setEnabled(editable && !m_isolatedLaunch);
    m_separateModel->setVisible(test);
    m_separateModel->setEnabled(test && editable);
    m_ranetMemoryNameEdit->setEnabled(editable && !test);
    m_ranetModelIndexSpinBox->setEnabled(editable);
    m_connectionInputs->setVisible(m_settings->isChecked() || !test || (mapped && !matches));
    m_fixConnection->setVisible(editable && (!loaded || !mapped || noBindings || m_settings->isChecked()));
    m_reviewBindings->setVisible(editable && loaded && mapped && (m_issues || noBindings || (write && !commands)));
    m_connectionTitle->setText(m_connected ? tr("Источник данных") : tr("1   Выберите источник данных"));
    m_connectionNote->setText(!test
        ? tr("Реальный стенд. Сначала доступно только наблюдение. Для записи потребуется отдельное подтверждение.")
        : m_isolatedLaunch ? tr("Запуск на копии. Реальный стенд заблокирован.")
        : tr("Тестовая модель использует отдельную память. Данные стенда не изменяются."));
    const auto scene = QFileInfo(m_cabView->scenePath().isEmpty() ? activeView()->scenePath() : m_cabView->scenePath()).completeBaseName();
    const auto map = frame.loadedRmpFileNames().join(", ");
    const auto caption = scene == "Su27" ? tr("Су-27УБ") : scene;
    m_check->setText(tr("Кабина    %1\nКарта    %2\nСигналов    %3     ·     Команд    %4")
        .arg(loaded ? caption : tr("не выбрана"), mapped ? map : tr("не выбрана"))
        .arg(frame.sourceCount()).arg(commands));
    const bool blocked = m_connected && !frame.writable();
    const auto hint = m_loading ? tr("Проверяем карты сигналов…")
        : m_connecting ? tr("Переключение…")
        : blocked ? frame.linkMessage()
        : m_connected ? tr("Обмен активен. Чтобы сменить источник, отключитесь.")
        : !problem.isEmpty() ? problem
        : !m_connectionError.isEmpty() ? m_connectionError
        : m_issues ? tr("Ошибок привязок — %1. Доступны только исправные сигналы.").arg(m_issues)
        : !test ? tr("Параметры заполнены. Наличие связи проверяется при подключении.")
        : write ? tr("Готово к управлению. Нажатия изменят тестовую память.")
                : tr("Готово к наблюдению. Показания будут меняться автоматически.");
    m_ranetStatusLabel->setText(hint);
    styleFlag(m_ranetStatusLabel, "invalid", !m_connectionError.isEmpty() || blocked
        || (!m_loading && (!problem.isEmpty() || m_issues)));
    m_sourceDetails->setText(peer
        ? tr("CabinaModel · временных ячеек SIM %1, из них для записи %2. После отключения они удаляются.")
            .arg(channels.size()).arg(extra)
        : test ? tr("По умолчанию тестовые сигналы создаёт Viewer. Для проверки обмена между программами включите CabinaModel.")
               : tr("Укажите параметры общей памяти РАНЕТ. До подключения данные стенда не читаются."));
    m_ranetConnectionButton->setEnabled(!m_connecting && !m_loading && (m_connected || problem.isEmpty()));
    m_ranetConnectionButton->setText(m_connecting ? tr("Переключение…") : m_connected ? tr("Отключить")
        : !test ? tr("Подключить стенд для наблюдения")
        : write ? tr("Подключить тестовую память и включить запись")
                : tr("Подключить тестовую память для чтения"));
}

QWidget* MainWindow::networkPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(26, 22, 26, 18);
    layout->setSpacing(14);
    layout->addWidget(m_connectionTitle = label({}, "heading"));
    auto* sources = new QHBoxLayout;
    sources->setSpacing(12);
    layout->addLayout(sources);
    const auto source = [sources](const QString& name, const char* id, const char* kind) {
        auto* option = button(name, id);
        option->setProperty("source", kind);
        sources->addWidget(option, 1);
        return option;
    };
    m_demoSource = source(tr("▶   Демонстрация"), "sourceDemo", "demo");
    m_demoSource->setToolTip(tr("Сразу открыть панель без подключения и перебирать положения приборов"));
    connect(m_demoSource, &QPushButton::clicked, this, [this] { requestMode(Mode::Simulation); });
    m_testSource = source(tr("Тестовая модель"), "sourceTest", "test");
    m_standSource = source(tr("Реальный стенд"), "sourceStand", "stand");
    m_standSource->setToolTip(m_isolatedLaunch ? tr("Доступно только при самостоятельном запуске Viewer")
                                              : tr("Подключиться к памяти стенда РАНЕТ для наблюдения"));
    auto* group = new QButtonGroup(this);
    for (auto* option : {m_testSource, m_standSource}) {
        option->setCheckable(true);
        group->addButton(option);
    }
    m_testSource->setChecked(true);
    layout->addWidget(m_connectionNote = label({}, "purpose"));
    m_connectionNote->setWordWrap(true);

    auto* cards = new QHBoxLayout;
    cards->setSpacing(16);
    layout->addLayout(cards);
    auto* inputs = section(cards, tr("2   Параметры источника"));
    inputs->addWidget(m_sourceDetails = label({}, "purpose"));
    m_sourceDetails->setWordWrap(true);
    m_separateModel = new QCheckBox(tr("Запустить отдельную программу CabinaModel"));
    m_separateModel->setObjectName("separateModel");
    inputs->addWidget(m_separateModel);
    m_connectionInputs = new QWidget;
    auto* fields = new QVBoxLayout(m_connectionInputs);
    fields->setContentsMargins(0, 0, 0, 0);
    auto* memoryName = label(tr("Имя общей памяти стенда"), "purpose");
    fields->addWidget(memoryName);
    m_ranetMemoryNameEdit = new QLineEdit;
    m_ranetMemoryNameEdit->setObjectName("ranetMemoryName");
    fields->addWidget(m_ranetMemoryNameEdit);
    memoryName->hide();
    m_ranetMemoryNameEdit->hide();
    connect(m_standSource, &QPushButton::toggled, memoryName, &QWidget::setVisible);
    connect(m_standSource, &QPushButton::toggled, m_ranetMemoryNameEdit, &QWidget::setVisible);
    fields->addWidget(label(tr("Индекс модели из карты RMP"), "purpose"));
    m_ranetModelIndexSpinBox = new QSpinBox;
    m_ranetModelIndexSpinBox->setObjectName("modelIndex");
    m_ranetModelIndexSpinBox->setRange(0, MaxModelCount - 1);
    m_ranetModelIndexSpinBox->setValue(MODEL_INDEX_KAB);
    fields->addWidget(m_ranetModelIndexSpinBox);
    inputs->addWidget(m_connectionInputs);
    inputs->addWidget(m_fixConnection = button(tr("Открыть файлы проекта"), "connectionProject"));
    connect(m_fixConnection, &QPushButton::clicked, this, [this] { showPage(Files); });
    inputs->addStretch();
    auto* checks = section(cards, tr("3   Проверьте подключение"));
    checks->addWidget(m_check = label({}, "connectionChecks"));
    m_check->setWordWrap(true);
    checks->addWidget(m_ranetStatusLabel = label({}, "connectionHint"));
    m_ranetStatusLabel->setWordWrap(true);
    checks->addWidget(m_reviewBindings = button(tr("Проверить привязки в диагностике"), "connectionDiagnostics"));
    connect(m_reviewBindings, &QPushButton::clicked, this, [this] {
        showPage(Diagnostics);
        m_inspector->showProblems();
    });
    checks->addStretch();
    checks->addWidget(m_ranetConnectionButton = button({}, "ranetConnection"));
    m_ranetConnectionButton->setProperty("primary", true);
    connect(m_ranetConnectionButton, &QPushButton::clicked, this, &MainWindow::changeConnection);
    connect(group, &QButtonGroup::buttonToggled, this, [this](QAbstractButton*, bool checked) {
        if (!checked)
            return;
        if (!testSource())
            m_target = Mode::Read;
        m_connectionError.clear();
        updateAccess();
    });
    connect(m_separateModel, &QCheckBox::toggled, this, &MainWindow::updateAccess);
    connect(m_ranetModelIndexSpinBox, &QSpinBox::valueChanged, this, &MainWindow::updateStatus);
    connect(m_ranetMemoryNameEdit, &QLineEdit::textChanged, this, &MainWindow::updateStatus);
    layout->addStretch();
    return page;
}
