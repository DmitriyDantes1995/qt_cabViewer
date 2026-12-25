#include "mainwindow.h"
#include "panelscenario.h"
#include "scenarioeditor.h"
#include "interfaceappearance.h"
#include <QApplication>
#include <QPainter>
#include <QAbstractButton>
#include <QLabel>
#include <QTextEdit>
#include <QAbstractTextDocumentLayout>
#include "simplifielcabview.h"
#include "bindingeditorwidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QToolButton>
#include <QPushButton>
#include <QFileDialog>
#include <QDebug>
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
#include <QMenu>
#include <QActionGroup>
#include <QWidgetAction>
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

// A folded side keeps its label along the edge without reserving the column.
class SidebarHeader final : public QAbstractButton
{
public:
    explicit SidebarHeader(bool left) : m_left(left)
    {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }

    QSize sizeHint() const override { return {34, 46}; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (underMouse() || hasFocus()) {
            auto tint = palette().highlight().color();
            tint.setAlpha(hasFocus() ? 45 : 24);
            p.fillRect(rect(), tint);
        }
        const bool open = isChecked();
        const int x = open ? (m_left ? width() - 21 : 21) : width() / 2;
        const int y = 23;
        const int dx = (m_left == open) ? -3 : 3;
        p.setPen(QPen(palette().windowText(), 2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(x - dx, y - 5, x + dx, y);
        p.drawLine(x + dx, y, x - dx, y + 5);
        QFont title = font();
        title.setPointSize(open ? 12 : 10);
        title.setWeight(QFont::DemiBold);
        p.setFont(title);
        p.setPen(palette().windowText().color());
        if (open) {
            const QRect bounds = rect().adjusted(m_left ? 14 : 39, 0, m_left ? -39 : -14, 0);
            p.drawText(bounds, Qt::AlignVCenter | Qt::AlignLeft, text());
        } else {
            p.translate(width() / 2., height() / 2.);
            p.rotate(m_left ? -90 : 90);
            p.drawText(QRect(-height() / 2, -width() / 2, height(), width()), Qt::AlignCenter, text());
        }
    }

private:
    const bool m_left;
};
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
    m_chooseScene->setIcon(QIcon(m_cabins->icon().pixmap(32, 32, QIcon::Normal, QIcon::On)));
    m_demo->setIcon(icon("topbar/play", "simulation"));
    for (auto* recent : m_recent)
        recent->setIcon(icon("cockpit", "read"));
    m_nav[Panel]->setIcon(icon("cockpit", "simulation"));
    m_nav[Bindings]->setIcon(icon("links", "links"));
    m_nav[Diagnostics]->setIcon(icon("inspect", "write"));
    m_nav[Network]->setIcon(icon("network", "network"));
    m_modes[int(Mode::Simulation)]->setIcon(icon("topbar/play", "simulation"));
    m_modes[int(Mode::Read)]->setIcon(icon("receive", "read"));
    m_modes[int(Mode::Write)]->setIcon(icon("send", "write"));
    updateStatus();
}

void MainWindow::reloadLanguage()
{
    const QString code = CabinaUi::settings().value("uiLanguage") == "en" ? "en" : "ru";
    if (m_language == code)
        return;

    const auto install = [](QTranslator& translator, const QString& file) {
        qApp->removeTranslator(&translator);
        if (file.isEmpty())
            return;
        if (translator.load(":/translation/" + file + ".qm"))
            qApp->installTranslator(&translator);
        else
            qWarning() << "Missing translation" << file;
    };
    m_language = code;
    install(m_qtTranslator, code == "ru" ? "qtbase_ru" : "");
    install(m_componentsTranslator, code);
    install(m_viewerTranslator, code == "en" ? "viewer_en" : "");
    if (!m_languages) // Before setupUi, all controls will be created in this language.
        return;

    for (auto* action : m_languages->actions())
        action->setChecked(action->data() == code);
    m_cabView->setCockpitLanguage(code);
    for (auto* window : m_panels) {
        window->cabView()->setCockpitLanguage(code);
        window->retranslateUi();
    }
    m_texts.refresh();
    m_scenarioEditor->retranslateUi();
    m_bindingEditor->retranslateUi();
    m_selfCheck->retranslateUi();
    m_inspector->retranslateUi();
    rebuildComponents();
    updateHome();
    refreshValues();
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
    m_sections = m_texts.caption(button(QString(), "sectionsButton"), QT_TR_NOOP("Разделы"));
    auto* sections = new QMenu(m_sections);
    sections->setObjectName("sectionsMenu");
    sections->setToolTipsVisible(true);
    m_sections->setMenu(sections);
    const QList<const char*> pages { QT_TR_NOOP("Панель"), QT_TR_NOOP("Привязки"), QT_TR_NOOP("Диагностика"), QT_TR_NOOP("Подключение") };
    const QList<const char*> tips {
        QT_TR_NOOP("Открыть файлы, выбрать прибор и управлять режимом кабины"),
        QT_TR_NOOP("Связать свойство прибора с сигналом RaNET"),
        QT_TR_NOOP("Состояние кабины, ошибки привязок и самопроверка"),
        QT_TR_NOOP("Настроить тестовую память или подключение к стенду")
    };
    const char* names[] = { "navPanel", "navBindings", "navInspector", "navNetwork" };
    for (int i = 0; i < pages.size(); ++i) {
        if (i == Network)
            sections->addSeparator();
        auto* item = m_texts.caption(sections->addAction(QString()), pages[i]);
        item->setObjectName(names[i]);
        item->setCheckable(true);
        m_texts.bind([item, tip = tips[i]] { item->setToolTip(tr(tip)); });
        m_nav << item;
        connect(item, &QAction::triggered, this, [this, i] { showPage(Page(i)); });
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
    nav->addWidget(m_sections);
    m_cabins = m_texts.caption(sections->addAction(QString()), QT_TR_NOOP("Кабины…"));
    m_cabins->setObjectName("cabins");
    connect(m_cabins, &QAction::triggered, this, [this] {
        if (m_panels.isEmpty()) {
            showPage(Home);
            return;
        }
        const auto file = QFileDialog::getOpenFileName(this, tr("Открыть кабину"),
            QFileInfo(m_projectFile).absolutePath(), tr("Кабины Viewer (*.cabin)"));
        if (!file.isEmpty())
            openCabin(file);
    });
    auto* panelTools = new QHBoxLayout;
    panelTools->setSpacing(4);
    nav->addLayout(panelTools);
    nav->addSpacing(8);
    m_modeButton = button({}, "cabinMode");
    m_texts.bind([=] { m_modeButton->setAccessibleName(tr("Режим кабины")); });
    m_modeButton->setMinimumWidth(124);
    auto* menu = new QMenu(m_modeButton);
    menu->setObjectName("modeMenu");
    menu->setToolTipsVisible(true);
    m_modeButton->setMenu(menu);
    m_liveModes = new QWidget;
    auto* liveModes = new QHBoxLayout(m_liveModes);
    liveModes->setContentsMargins(0, 0, 0, 0);
    liveModes->setSpacing(0);
    nav->addWidget(m_liveModes);
    nav->addWidget(m_modeButton);
    m_modes.resize(3);
    const auto addMode = [this](Mode mode, const char* name, const char* text, const char* tip) {
        auto* action = m_texts.caption(new QAction(this), text);
        action->setObjectName(name);
        action->setCheckable(true);
        m_texts.bind([=] { action->setToolTip(tr(tip)); });
        m_modes[int(mode)] = action;
        connect(action, &QAction::triggered, this, [this, mode] { requestMode(mode); });
    };
    addMode(Mode::Simulation, "modeSimulation", QT_TR_NOOP("Имитация"), QT_TR_NOOP("Проверять приборы без подключения к RaNET"));
    addMode(Mode::Read, "modeRead", QT_TR_NOOP("Чтение"), QT_TR_NOOP("Получать показания без отправки команд"));
    addMode(Mode::Write, "modeWrite", QT_TR_NOOP("Запись"), QT_TR_NOOP("Отправлять команды с доступных органов управления"));
    menu->addAction(m_modes[int(Mode::Simulation)]);
    menu->addAction(m_nav[Network]);
    for (auto mode : { Mode::Read, Mode::Write }) {
        auto* option = new QToolButton;
        option->setObjectName(mode == Mode::Read ? "panelRead" : "panelWrite");
        option->setDefaultAction(m_modes[int(mode)]);
        option->setToolButtonStyle(Qt::ToolButtonTextOnly);
        option->setCursor(Qt::PointingHandCursor);
        liveModes->addWidget(option);
    }
    menu->addSeparator();
    m_interrupt = m_texts.caption(menu->addAction(QString()), QT_TR_NOOP("Имитировать обрыв"));
    m_interrupt->setObjectName("interruptTestFrames");
    m_texts.bind([=] { m_interrupt->setToolTip(tr("Приостановить тестовые кадры и сбросить запись. После восстановления доступно только чтение.")); });
    connect(m_interrupt, &QAction::triggered, this, [this] {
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
    m_texts.bind([=] { m_speed->setAccessibleName(tr("Скорость имитации")); });
    m_speed->addItem("0,5 ×", .5);
    m_speed->addItem("1 ×", 1.);
    m_speed->addItem("2 ×", 2.);
    m_speed->setCurrentIndex(1);
    controls->addWidget(m_pause = button({}, "pauseSimulation"));
    m_pause->setMinimumWidth(126);
    controls->addWidget(m_step = m_texts.caption(button(QString(), "stepSimulation"), QT_TR_NOOP("▷  Шаг")));
    controls->addWidget(m_speed);
    m_scenario = new PanelScenario(m_cabView, m_bridge, this);
    m_scenarioEditor = new ScenarioEditor(m_scenario, m_cabView, this);
    controls->addWidget(m_pauseScenario = button({}, "pauseScenario"));
    controls->addWidget(m_stepScenario = m_texts.caption(button(QString(), "stepScenario"), QT_TR_NOOP("Шаг")));
    controls->addWidget(m_stopScenario = m_texts.caption(button(QString(), "stopScenario"), QT_TR_NOOP("■  Стоп")));
    connect(m_pauseScenario, &QPushButton::clicked, m_scenario, &PanelScenario::togglePause);
    connect(m_stepScenario, &QPushButton::clicked, m_scenario, &PanelScenario::advance);
    connect(m_stopScenario, &QPushButton::clicked, this, [this] {
        m_scenario->stop();
        m_scenarioEditor->edit();
    });
    m_texts.bind([=] { m_pause->setToolTip(tr("Остановить или продолжить автоматическую смену положений")); });
    m_texts.bind([=] { m_step->setToolTip(tr("Поставить имитацию на паузу и показать следующее положение")); });
    m_texts.bind([=] { m_speed->setToolTip(tr("Скорость автоматической смены положений")); });
    nav->addWidget(m_cycle);
    nav->addWidget(m_status = label({}, "state"), 1);
    m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_status->setWordWrap(true);
    m_status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    nav->addWidget(m_disconnect = m_texts.caption(button(QString(), "disconnectPanel"), QT_TR_NOOP("Отключить")));
    connect(m_disconnect, &QPushButton::clicked, this, [this] {
        if (m_connected && !m_connecting)
            changeConnection();
    });

    m_settings = button({}, "settingsButton");
    m_texts.bind([=] { m_settings->setAccessibleName(tr("Настройки")); });
    m_texts.bind([=] { m_settings->setToolTip(tr("Настройки · язык интерфейса и приборов")); });
    m_settings->setIconSize(QSize(20, 20));
    m_settings->setFixedWidth(36);
    auto* settings = new QMenu(m_settings);
    settings->setObjectName("settingsMenu");
    m_settings->setMenu(settings);
    nav->addWidget(m_settings);
    auto* heading = new QWidgetAction(settings);
    heading->setDefaultWidget(m_texts.caption(label(QString(), "settingsHeading"), QT_TR_NOOP("Язык")));
    settings->addAction(heading);
    m_languages = new QActionGroup(settings);
    const auto language = [this, settings](const QString& name, const QString& code) {
        auto* action = settings->addAction(name);
        action->setData(code);
        action->setObjectName("language_" + code);
        action->setCheckable(true);
        m_languages->addAction(action);
        return action;
    };
    language("Русский", "ru");
    language("English", "en");
    for (auto* item : m_languages->actions())
        item->setChecked(item->data() == m_language);
    connect(m_languages, &QActionGroup::triggered, this, [this](QAction* selected) {
        CabinaUi::settings().setValue("uiLanguage", selected->data());
        reloadLanguage();
    });

    connect(m_speed, &QComboBox::currentIndexChanged, this,
        [this] { m_bridge->setSimulationRate(m_speed->currentData().toDouble()); });
    connect(m_pause, &QPushButton::clicked, this, [this] {
        m_bridge->setSimulationPaused(!m_bridge->simulationPaused());
        updateStatus();
        refreshValues();
    });
    connect(m_step, &QPushButton::clicked, this, [this] {
        m_bridge->stepSimulation();
        updateStatus();
        refreshValues();
    });

    m_pages = new QStackedWidget;
    layout->addWidget(m_pages, 1);
    const auto addForm = [this](QWidget* form, int maxWidth = formWidth) {
        auto* scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        auto* canvas = new QWidget;
        canvas->setObjectName("base");
        auto* content = new QHBoxLayout(canvas);
        content->setContentsMargins(0, 0, 0, 0);
        form->setMaximumWidth(maxWidth);
        content->addWidget(form);
        scroll->setWidget(canvas);
        canvas->setAttribute(Qt::WA_StyledBackground, true);
        canvas->setAutoFillBackground(false);
        m_pages->addWidget(scroll);
    };
    m_pages->addWidget(panelPage(panelTools));
    addForm(m_bindingEditor = new BindingEditorWidget(m_bridge, this));
    m_selfCheck = new SelfCheckWidget(m_bridge);
    m_pages->addWidget(m_inspector = new PanelInspectorWidget(m_bridge, m_pages, m_selfCheck));
    auto* find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, this, [this] {
        QLineEdit* field = nullptr;
        switch (m_pages->currentIndex()) {
        case Panel:
            if (m_side->isHidden()) return;
            m_instrumentsHeader->setChecked(true);
            field = m_search;
            break;
        case Bindings: m_bindingEditor->chooseSource(); return;
        case Diagnostics: field = m_inspector->searchField(); break;
        default: return;
        }
        field->setFocus(Qt::ShortcutFocusReason);
        field->selectAll();
    });
    addForm(networkPage(), 716);
    addForm(homePage());
    auto* previewBar = row("constructorBar");
    previewBar->parentWidget()->hide();
    auto* origin = m_texts.caption(label(QString(), "fileTitle"), QT_TR_NOOP("F6   ·   Constructor"));
    previewBar->addWidget(origin);
    m_constructorStatus = label({}, "constructorStatus");
    m_constructorStatus->setWordWrap(true);
    m_constructorStatus->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    previewBar->addSpacing(10);
    previewBar->addWidget(m_constructorStatus, 1);
    m_applyToConstructor = m_texts.caption(button(QString(), "applyToConstructor"), QT_TR_NOOP("Применить в Constructor"));
    m_applyToConstructor->setProperty("primary", true);
    m_texts.bind([=] { m_applyToConstructor->setToolTip(tr("Заменить привязки исходной сцены сохранёнными правками из копии. Сама сцена не изменится.")); });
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
    const auto sidebar = [box](bool left, QAbstractButton*& heading, QWidget* body) {
        auto* frame = new QFrame;
        frame->setObjectName(left ? "fileSidebar" : "side");
        auto* stack = new QVBoxLayout(frame);
        stack->setContentsMargins(0, 0, 0, 0);
        stack->setSpacing(0);
        heading = new SidebarHeader(left);
        heading->setObjectName(left ? "projectFiles" : "instrumentsHeader");
        stack->addWidget(heading);
        stack->addWidget(body, 1);
        connect(heading, &QAbstractButton::toggled, frame, [frame, body](bool open) {
            body->setVisible(open);
            frame->setMinimumWidth(open ? 246 : 36);
            frame->setMaximumWidth(open ? 336 : 36);
        });
        heading->setChecked(true);
        box->addWidget(frame, 1);
        return frame;
    };
    sidebar(true, m_filesHeader, projectFiles());
    m_texts.caption(m_filesHeader, QT_TR_NOOP("Файлы проекта"));
    auto* board = new QFrame;
    board->setObjectName("board");
    box->addWidget(board, 2);
    auto* main = new QVBoxLayout(board);
    main->setContentsMargins(10, 8, 10, 5);
    const auto action = [header](const QString& text, const char* name) {
        auto* b = button(text, name);
        header->addWidget(b);
        return b;
    };
    m_viewButton = m_texts.caption(action(QString(), "viewButton"), QT_TR_NOOP("Вид"));
    auto* viewMenu = SceneWindow::createViewMenu(page, m_texts, [this] { return activeView(); });
    m_viewButton->setMenu(viewMenu);
    viewMenu->addSeparator();
    m_focus = viewMenu->addAction(QString(), this, [this] { activeView()->focusObject(m_id); });
    m_texts.caption(m_focus, QT_TR_NOOP("Приблизить выбранный прибор"));
    m_focus->setObjectName("focusObject");
    m_focus->setEnabled(false);
    m_mark = m_texts.caption(viewMenu->addAction(QString()), QT_TR_NOOP("Показать границы приборов"));
    m_mark->setObjectName("markers");
    m_mark->setCheckable(true);
    connect(m_mark, &QAction::toggled, this, [this](bool on) { activeView()->setMarkers(on); });

    m_panelsButton = m_texts.caption(action(QString(), "panelsButton"), QT_TR_NOOP("Панели"));
    auto* panelMenu = new QMenu(m_panelsButton);
    panelMenu->setObjectName("panelsMenu");
    m_panelsButton->setMenu(panelMenu);
    m_views = panelMenu->addMenu(QString());
    m_texts.bind([this] { m_views->setTitle(tr("Выбрать панель")); });
    m_views->setObjectName("activePanel");
    m_views->setToolTipsVisible(true);
    connect(m_views, &QMenu::triggered, this, [this](QAction* item) {
        if (m_pages->currentIndex() == Diagnostics)
            m_inspector->limitToPanel();
        m_viewName = item->data().toString();
        m_search->clear();
        rebuildComponents();
    });
    m_showPanel = panelMenu->addAction(QString(), this, [this] {
        showPage(Panel);
        auto* window = activeView()->window();
        if (window->isMinimized()) window->showNormal();
        window->raise();
        window->activateWindow();
    });
    m_texts.caption(m_showPanel, QT_TR_NOOP("Показать окно"));
    m_showPanel->setObjectName("showPanelWindow");
    panelMenu->addSeparator();
    m_addPanel = panelMenu->addAction(QString(), this, &MainWindow::choosePanels);
    m_texts.caption(m_addPanel, QT_TR_NOOP("Добавить панель…"));
    m_addPanel->setObjectName("addPanel");
    m_panelButton = panelMenu->addAction(QString(), this, &MainWindow::openCurrentSceneAsPanelWindow);
    m_texts.caption(m_panelButton, QT_TR_NOOP("Вынести в отдельное окно"));
    m_panelButton->setObjectName("openPanel");
    panelMenu->addSeparator();
    m_openScenario = panelMenu->addAction(QString(), this, [this] { m_scenarioEditor->edit(m_id, m_key); });
    m_texts.caption(m_openScenario, QT_TR_NOOP("Сценарии…"));
    m_openScenario->setObjectName("openScenario");
    m_texts.bind([=] { m_openScenario->setToolTip(tr("Составьте сценарий или запишите действия мышью на основной панели без RaNET")); });
    m_projectStart = new QFrame;
    m_projectStart->setObjectName("projectStart");
    m_projectStart->setAcceptDrops(true);
    m_projectStart->installEventFilter(this);
    main->addWidget(m_projectStart, 1, Qt::AlignCenter);
    auto* start = new QVBoxLayout(m_projectStart);
    start->setContentsMargins(24, 46, 24, 48);
    start->setSpacing(10);
    auto* instruments = label({});
    instruments->setPixmap(QIcon(":/icons/instruments.svg").pixmap(232, 96));
    start->addWidget(instruments, 0, Qt::AlignHCenter);
    start->addSpacing(6);
    start->addWidget(m_texts.caption(label(QString(), "pageTitle"), QT_TR_NOOP("Откройте кабину")), 0, Qt::AlignHCenter);
    start->addWidget(m_texts.caption(label(QString(), "projectHint"), QT_TR_NOOP("Перетащите сюда сцену .json или проект .cabin")), 0, Qt::AlignHCenter);
    start->addSpacing(14);
    m_chooseScene = m_texts.caption(button(QString(), "chooseScene"), QT_TR_NOOP("Выбрать файл…"));
    m_chooseScene->setProperty("primary", true);
    m_chooseScene->setIconSize(QSize(21, 21));
    start->addWidget(m_chooseScene, 0, Qt::AlignHCenter);
    connect(m_chooseScene, &QPushButton::clicked, this, &MainWindow::onLoadJson);

    main->addWidget(m_cabView, 1);
    m_return = m_texts.caption(button(QString(), "returnPanel"), QT_TR_NOOP("Вернуть панель из отдельного окна"));
    main->addWidget(m_return, 0, Qt::AlignCenter);
    connect(m_return, &QPushButton::clicked, this, [this] {
        returnPanel(qobject_cast<SceneWindow*>(activeView()->window()));
    });
    m_feedback = label({}, "panelFeedback");
    m_feedback->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_feedback->setWordWrap(true);
    auto* instrumentsBody = new QWidget;
    m_side = sidebar(false, m_instrumentsHeader, instrumentsBody);
    m_texts.bind([this] { m_instrumentsHeader->setToolTip(tr("Показать или скрыть список приборов · Ctrl+F для поиска")); });
    connect(m_instrumentsHeader, &QAbstractButton::toggled, this, &MainWindow::refreshValues);
    auto* list = new QVBoxLayout(instrumentsBody);
    list->setContentsMargins(12, 0, 12, 12);
    m_search = new QLineEdit;
    m_search->setObjectName("componentSearch");
    m_texts.bind([=] { m_search->setAccessibleName(tr("Поиск компонента")); });
    m_search->setClearButtonEnabled(true);
    m_texts.bind([=] { m_search->setPlaceholderText(tr("Найти прибор   ·   Ctrl+F")); });
    list->addWidget(m_search);
    m_commandsOnly = m_texts.caption(new QCheckBox(), QT_TR_NOOP("Только управляемые приборы"));
    m_commandsOnly->setObjectName("commandsOnly");
    m_commandsOnly->hide();
    list->addWidget(m_commandsOnly);
    connect(m_commandsOnly, &QCheckBox::toggled, this, &MainWindow::filterComponents);
    m_components = new QTableWidget(0, 2);
    m_components->setObjectName("components");
    m_components->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_components->setSelectionMode(QAbstractItemView::SingleSelection);
    m_components->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_components->verticalHeader()->hide();
    m_components->horizontalHeader()->hide();
    m_components->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_components->setColumnWidth(1, 91);
    m_components->verticalHeader()->setDefaultSectionSize(32);
    m_components->setShowGrid(false);
    m_components->setWordWrap(false);
    m_components->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_components->setAlternatingRowColors(true);
    list->addWidget(m_components, 1);
    m_noResults = m_texts.caption(label(QString()), QT_TR_NOOP("Совпадений нет. Измените запрос."));
    m_noResults->setAlignment(Qt::AlignCenter);
    list->addWidget(m_noResults);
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
    m_instrumentCard = card;
    card->setObjectName("instrumentCard");
    main->addWidget(card);
    main->addWidget(m_feedback);
    auto* details = new QHBoxLayout(card);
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
    m_texts.bind([=] { m_property->setAccessibleName(tr("Свойство выбранного прибора")); });
    m_property->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    connect(m_property, &QComboBox::currentTextChanged, m_property, &QWidget::setToolTip);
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
    for (auto* text : {m_selection, m_purpose, m_value, m_action, m_signal}) {
        text->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        text->setWordWrap(true);
    }
    card->setMinimumHeight(78);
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
    layout->addWidget(m_texts.caption(label(QString(), "heading"), QT_TR_NOOP("Выберите кабину")));
    layout->addWidget(m_homeHint = label({}, "purpose"));
    m_homeHint->setWordWrap(true);
    auto* actions = new QHBoxLayout;
    actions->setSpacing(14);
    layout->addLayout(actions);
    const auto option = [this, actions](QPushButton* b, const char* description) {
        b->setIconSize(QSize(26, 26));
        m_texts.bind([=] { b->setAccessibleDescription(tr(description)); });
        auto* column = new QVBoxLayout;
        column->setSpacing(7);
        column->addWidget(b);
        auto* caption = m_texts.caption(label({}, "purpose"), description);
        caption->setWordWrap(true);
        column->addWidget(caption);
        actions->addLayout(column, 1);
    };
    option(m_openCabin = m_texts.caption(button(QString(), "openCabin"), QT_TR_NOOP("Открыть кабину")),
           QT_TR_NOOP("Кабина Viewer (.cabin) или сцена Constructor (.json)"));
    option(m_demo = m_texts.caption(button(QString(), "demoCabin"), QT_TR_NOOP("Открыть имитацию")),
           QT_TR_NOOP("Су-27УБ · проверка без стенда"));
    connect(m_openCabin, &QPushButton::clicked, this, &MainWindow::onLoadJson);
    connect(m_demo, &QPushButton::clicked, this, [this] { openCabin(demoScene()); });
    layout->addSpacing(16);
    layout->addWidget(m_texts.caption(label(QString(), "cardTitle"), QT_TR_NOOP("Открыть недавний проект")));
    layout->addWidget(m_recentEmpty = m_texts.caption(label(QString(), "purpose"), QT_TR_NOOP("Здесь появятся последние открытые кабины.")));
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

QWidget* MainWindow::projectFiles()
{
    auto* scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* details = new QWidget;
    details->setObjectName("fileDetails");
    scroll->setWidget(details);
    auto* files = new QVBoxLayout(details);
    files->setContentsMargins(14, 0, 14, 14);
    files->setSpacing(10);
    // Wrap unbroken Windows paths without inserting characters into copied text.
    const auto fileText = [](const char* id) {
        auto* field = new QTextEdit;
        field->setObjectName(id);
        field->setReadOnly(true);
        field->setFrameShape(QFrame::NoFrame);
        field->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        field->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        field->setWordWrapMode(QTextOption::WrapAnywhere);
        field->document()->setDocumentMargin(0);
        connect(field->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
            field, [field](const QSizeF& size) {
                field->setFixedHeight(qCeil(size.height()) + 2 * field->frameWidth());
            });
        return field;
    };
    m_projectTitle = fileText("projectTitle");
    files->addWidget(m_projectTitle);
    m_showPaths = m_texts.caption(new QCheckBox(), QT_TR_NOOP("Показать пути к файлам"));
    m_showPaths->setObjectName("showPaths");
    m_showPaths->setCursor(Qt::PointingHandCursor);
    files->addWidget(m_showPaths);
    const auto file = [this, files, fileText](ProjectFile& row, const char* title,
                               const char* action, const char* id, const char* help) {
        row.container = new QWidget;
        files->addWidget(row.container);
        auto* box = new QVBoxLayout(row.container);
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(4);
        auto* line = new QFrame;
        line->setFixedHeight(1);
        line->setObjectName("projectLine");
        box->addWidget(line);
        auto* fields = new QHBoxLayout;
        fields->setSpacing(6);
        row.state = label({}, "fileState");
        row.state->setAlignment(Qt::AlignCenter);
        row.state->setFixedSize(20, 20);
        fields->addWidget(row.state);
        auto* caption = m_texts.caption(label({}, "fileTitle"), title);
        caption->setWordWrap(true);
        fields->addWidget(caption, 1);
        row.browse = m_texts.caption(button({}, id), action);
        m_texts.bind([browse = row.browse, help] {
            browse->setToolTip(tr(help));
            browse->setAccessibleDescription(tr(help));
        });
        fields->addWidget(row.browse);
        box->addLayout(fields);
        row.name = fileText("fileName");
        box->addWidget(row.name);
        row.path = fileText("filePath");
        box->addWidget(row.path);
    };
    file(m_libraryFile, QT_TR_NOOP("Библиотека"), QT_TR_NOOP("Папка…"), "chooseLibrary",
        QT_TR_NOOP("Укажите общую с Конструктором папку ComponentLibrary. В ней хранятся приборы."));
    connect(m_libraryFile.browse, &QPushButton::clicked, this, &MainWindow::selectComponentLibrary);
    connect(&m_library, &ComponentLibrarySettings::libraryPathChanged, this, &MainWindow::updateProject);
    file(m_sceneFile, QT_TR_NOOP("Сцена"), QT_TR_NOOP("Сменить…"), "changeScene",
        QT_TR_NOOP("Выберите JSON из Конструктора. Viewer автоматически откроет соседний файл привязок."));
    m_sceneFile.path->setObjectName("scenePath");
    connect(m_sceneFile.browse, &QPushButton::clicked, this, &MainWindow::onLoadJson);
    file(m_bindingFile, QT_TR_NOOP("Привязки"), QT_TR_NOOP("Открыть JSON…"), "chooseBindings",
        QT_TR_NOOP("Выберите файл .bindings.json, который связывает приборы с ячейками RaNET."));
    connect(m_bindingFile.browse, &QPushButton::clicked, this, &MainWindow::loadBindingsManually);
    file(m_mapFile, QT_TR_NOOP("Карта сигналов"), QT_TR_NOOP("Выбрать RMP…"), "chooseMaps",
        QT_TR_NOOP("Карта содержит имена и адреса сигналов. Можно выбрать несколько файлов."));
    connect(m_mapFile.browse, &QPushButton::clicked, this, &MainWindow::chooseMaps);
    connect(m_showPaths, &QCheckBox::toggled, this, &MainWindow::updateProject);
    m_catalogStatus = label({}, "catalogStatus");
    m_catalogStatus->setMinimumWidth(120);
    m_catalogStatus->setWordWrap(true);
    files->addWidget(m_catalogStatus);
    files->addStretch(1);
    m_exportBindings = m_texts.caption(button(QString(), "exportBindings"), QT_TR_NOOP("Сохранить привязки как…"));
    files->addWidget(m_exportBindings);
    connect(m_exportBindings, &QPushButton::clicked, this, &MainWindow::exportBindingsAs);
    m_saveCabin = m_texts.caption(button(QString(), "saveCabin"), QT_TR_NOOP("Сохранить кабину…"));
    files->addWidget(m_saveCabin);
    connect(m_saveCabin, &QPushButton::clicked, this, &MainWindow::saveCabinAs);
    return scroll;
}

void MainWindow::chooseMaps()
{
    const auto files = QFileDialog::getOpenFileNames(this, tr("Выберите одну или несколько карт"),
        QFileInfo(m_loadedRmpPaths.value(0)).absolutePath(), tr("Карты RaNET (*.rmp)"));
    if (!files.isEmpty()) {
        m_projectFile.clear();
        loadMaps(files);
    }
}

void MainWindow::styleFlag(QWidget* widget, const char* property, bool enabled)
{
    if (widget->property(property).toBool() == enabled)
        return;
    widget->setProperty(property, enabled);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

void MainWindow::ProjectFile::display(const QStringList& paths, bool showPaths, bool ready, const QString& emptyText)
{
    QStringList names;
    for (const auto& file : paths)
        if (!file.isEmpty())
            names << QFileInfo(file).fileName();
    const QString full = QDir::toNativeSeparators(paths.join("\n"));
    if (path->toPlainText() != full)
        path->setPlainText(full);
    path->setVisible(showPaths && !full.isEmpty());
    const auto title = names.isEmpty() ? emptyText : names.join(", ");
    if (name->toPlainText() != title)
        name->setPlainText(title);
    name->setToolTip(full);
    state->setText(ready ? "✓" : "–");
    state->setAccessibleName(ready ? tr("Загружено") : tr("Требуется настройка"));
    styleFlag(state, "ready", ready);
    styleFlag(name, "ready", ready);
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
    const bool editable = !m_connecting && !m_scenario->active() && m_bridge->operatingMode() != Mode::Write;
    const bool canLoad = editable && !m_connected && !m_loading;
    m_sceneFile.container->setVisible(loaded);
    m_bindingFile.container->setVisible(loaded);
    m_exportBindings->setVisible(loaded);
    m_saveCabin->setVisible(loaded);
    const auto path = QDir::toNativeSeparators(m_projectFile);
    m_projectTitle->setVisible(!path.isEmpty());
    const auto title = paths ? path : QFileInfo(m_projectFile).fileName();
    if (m_projectTitle->toPlainText() != title)
        m_projectTitle->setPlainText(title);
    m_projectTitle->setToolTip(path);
    m_libraryFile.display({ library }, paths, !library.isEmpty(), tr("Выберите папку ComponentLibrary"));
    m_sceneFile.display({ scene }, paths, loaded, {});
    m_mapFile.display(m_connected && configuredStand() ? QStringList{standMap()} : m_loadedRmpPaths, paths, mapped, tr("Выберите файл .rmp"));
    m_nav[Diagnostics]->setText(m_issues ? tr("Диагностика · %1").arg(m_issues) : tr("Диагностика"));
    m_bindingFile.display({ activeBindings()->currentFilePath() }, paths, hasBindings && !m_issues,
                          tr("Файл не выбран"));
    const bool unsaved = activeBindings()->hasUnsavedChanges();
    m_exportBindings->setEnabled(editable && (!activeBindings()->currentFilePath().isEmpty() || unsaved));
    m_chooseScene->setEnabled(canLoad);
    m_mapFile.browse->setEnabled(canLoad);
    m_libraryFile.browse->setEnabled(editable);
    // The scene picker replaces the main view. Side windows own a different scene.
    m_sceneFile.browse->setVisible(activeView() == m_cabView);
    m_sceneFile.browse->setEnabled(canLoad);
    m_saveCabin->setEnabled(loaded && editable && !m_loading && m_constructorSession.isEmpty());
    m_saveCabin->setToolTip(m_constructorSession.isEmpty()
        ? tr("Сохранить состав кабины, расположение окон и ссылки на файлы. Сами файлы остаются на месте.")
        : tr("Откройте сохранённую сцену в самостоятельном Viewer, чтобы собрать кабину."));
    m_bindingFile.browse->setEnabled(loaded && editable);
    styleFlag(m_libraryFile.browse, "primary", library.isEmpty());
    const auto summary = tr("Загружено сигналов %1   ·   Привязок %2").arg(snapshot.sourceCount()).arg(activeBindings()->bindings().size());
    QStringList names = snapshot.ambiguousNames().values();
    auto status = m_loading ? tr("Проверяем карты…")
        : !m_catalogError.isEmpty() ? m_catalogError
        : library.isEmpty() ? tr("Для сцены выберите папку с приборами")
        : m_issues ? tr("Ошибок в привязках — %1. Откройте «Диагностику».").arg(m_issues)
        : m_connected ? tr("Чтобы сменить карту, отключитесь в разделе «Подключение».")
        : mapped ? summary : QString();
    if (unsaved) {
        if (!status.isEmpty())
            status += '\n';
        status += tr("Привязки не сохранены");
    }
    m_catalogStatus->setText(status);
    m_catalogStatus->setVisible(!status.isEmpty());
    styleFlag(m_catalogStatus, "invalid", !m_catalogError.isEmpty() || library.isEmpty() || m_issues || unsaved);
    names.sort();
    if (m_catalogError.isEmpty())
        m_catalogStatus->setToolTip(names.isEmpty() ? QString()
            : tr("Для этих сигналов выбирайте конкретный адрес в «Привязках»\n%1").arg(names.join(", ")));
    m_filesHeader->setToolTip(m_catalogStatus->text());
}

void MainWindow::updateConnectionSummary()
{
    const auto& frame = m_bridge->latestSnapshot();
    const bool test = testSource();
    const bool peer = test && m_separateModel->isChecked();
    const bool editable = !m_loading && !m_connecting && !m_connected;
    const bool loaded = !activeView()->scenePath().isEmpty();
    const int index = selectedModelIndex();
    const bool configured = configuredStand();
    const bool waiting = m_retry->isActive();
    const auto modelMap = standMap();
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
        problem = tr("Откройте сцену в разделе «Панель».");
    else if (configured && m_iniPath.isEmpty())
        problem = tr("Выберите RaNET.ini или запустите RaNET и нажмите «Обновить».");
    else if (configured && (m_iniMemory.isEmpty() || m_standModels->count() == 0 || m_modelCount <= 0))
        problem = tr("Проверьте RaNET.ini. Нужны CommonMemoryName и список моделей в [Models].");
    else if (configured && m_standModels->currentIndex() < 0)
        problem = tr("Выберите модель из списка RaNET.");
    else if (configured && index >= m_modelCount)
        problem = tr("Модель %1 вне диапазона. В RaNET.ini указано ModelCount=%2.").arg(index).arg(m_modelCount);
    else if (configured && !m_connected && !QFileInfo(modelMap).isFile())
        problem = tr("Рядом с RaNET.ini нет карты %1. Выберите другую модель или укажите карту вручную.")
            .arg(QFileInfo(modelMap).fileName());
    else if (!configured && !mapped)
        problem = tr("Выберите карту RMP в «Файлах проекта» слева на панели.");
    else if (!configured && !matches)
        problem = indices.size() == 1
            ? tr("Индекс %1 отсутствует в карте. Укажите индекс %2.").arg(index).arg(indices.first())
            : tr("Индекс %1 отсутствует в карте. Доступны индексы %2.").arg(index).arg(choices.join(", "));
    else if (peer && (index != MODEL_INDEX_KAB || indices.size() != 1))
        problem = tr("Для CabinaModel нужна карта ModelKab с единственным индексом %1.").arg(MODEL_INDEX_KAB);
    else if (!test && selectedMemory().isEmpty())
        problem = tr("Введите имя общей памяти стенда.");
    else if (test && noBindings)
        problem = !peer ? tr("Нет привязок. Включите CabinaModel для проверки во временной памяти.")
                                 : tr("Нет привязок к сигналам. Проверьте диагностику или выберите файл привязок слева на панели.");

    m_connectionOptions->setVisible(!m_connected);
    m_connectionOptions->setEnabled(editable);
    m_standSource->setEnabled(!m_isolatedLaunch);
    m_separateModel->setVisible(test);
    m_standConfig->setVisible(!test);
    m_modelFields->setVisible(configured);
    m_iniLabel->setText(m_iniPath.isEmpty() ? tr("Файл RaNET.ini не выбран")
        : m_iniLabel->fontMetrics().elidedText(QDir::toNativeSeparators(m_iniPath), Qt::ElideMiddle, 500));
    m_iniLabel->setToolTip(m_iniPath);
    m_connectionInputs->setVisible(!configured && (!test || (mapped && (!matches || indices.size() > 1))));
    m_connectionNote->setVisible(test);
    m_connectionNote->setText(m_isolatedLaunch
        ? tr("Стенд заблокирован для этой копии. Для работы со стендом запустите Viewer отдельно.")
        : peer ? tr("CabinaModel запустится в отдельном процессе. Память стенда не используется.")
               : tr("Viewer создаёт тестовые сигналы в отдельной памяти. Стенд не используется."));
    m_activeSource->setVisible(m_connected);
    if (m_connected) {
        const auto stand = tr("Стенд RaNET  ·  %1  ·  модель %2").arg(selectedMemory(),
            configured ? m_standModels->currentText() : QString::number(index));
        m_activeSource->setText(!test ? stand : peer ? tr("Тестовая модель  ·  CabinaModel") : tr("Тестовая модель  ·  Viewer"));
    }
    m_fixConnection->setVisible(editable && (!loaded || (!configured && (!mapped || noBindings))));
    m_reviewBindings->setVisible(!configured && editable && loaded && mapped && (m_issues || noBindings));
    m_connectionMap->setVisible(configured ? !modelMap.isEmpty() : mapped);
    m_connectionMap->setText(configured && !m_connected
        ? tr("%1   ·   Модель %2   ·   %3").arg(m_iniMemory).arg(index).arg(QFileInfo(modelMap).fileName())
        : tr("%1   ·   Сигналов %2   ·   Команд %3")
        .arg(frame.loadedRmpFileNames().join(", ")).arg(frame.sourceCount()).arg(commands));
    const bool blocked = m_connected && !frame.writable();
    const auto hint = m_loading ? tr("Проверяем карты сигналов…")
        : waiting ? tr("Ждём запуска RaNET. Чтение начнётся автоматически.")
        : m_connecting ? tr("Переключение…")
        : m_connected && (blocked || !commands) ? writeRestriction()
        : m_connected ? tr("Идёт чтение. Чтобы сменить источник, отключитесь.")
        : !problem.isEmpty() ? problem
        : !m_connectionError.isEmpty() ? m_connectionError
        : !configured && m_issues ? tr("Ошибок привязок — %1. Доступны только исправные сигналы.").arg(m_issues)
        : !configured && !test && !commands ? tr("В этой кабине нет команд для стенда. Доступно только чтение.")
        : tr("Подключение начнётся с чтения. «Запись» включается на панели для всей кабины.");
    m_ranetStatusLabel->setText(hint);
    styleFlag(m_ranetStatusLabel, "invalid", !m_connectionError.isEmpty() || blocked
        || (!m_loading && (!problem.isEmpty() || (!configured && m_issues))));
    m_connectionPanel->setVisible(loaded);
    m_connectionPanel->setEnabled(!m_connecting);
    m_ranetConnectionButton->setEnabled(waiting || (!m_connecting && !m_loading && (m_connected || problem.isEmpty())));
    styleFlag(m_ranetConnectionButton, "primary", !m_connected);
    m_ranetConnectionButton->setText(waiting ? tr("Отменить ожидание") : m_connecting ? tr("Переключение…") : m_connected ? tr("Отключить")
        : test ? tr("Запустить модель") : tr("Подключить стенд"));
}

QWidget* MainWindow::networkPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 28, 24, 18);
    layout->setSpacing(16);
    layout->addWidget(m_texts.caption(label(QString(), "pageTitle"), QT_TR_NOOP("Подключение")));

    auto* card = new QFrame;
    card->setObjectName("projectCard");
    layout->addWidget(card);
    auto* content = new QVBoxLayout(card);
    content->setContentsMargins(22, 20, 22, 20);
    content->setSpacing(12);
    m_connectionOptions = new QWidget;
    content->addWidget(m_connectionOptions);
    auto* options = new QVBoxLayout(m_connectionOptions);
    options->setContentsMargins(0, 0, 0, 0);
    options->setSpacing(10);
    options->addWidget(m_texts.caption(label(QString(), "cardTitle"), QT_TR_NOOP("Источник данных")));
    auto* sources = new QHBoxLayout;
    sources->setSpacing(10);
    options->addLayout(sources);
    auto* group = new QButtonGroup(this);
    m_testSource = m_texts.caption(button(QString(), "sourceTest"), QT_TR_NOOP("Тестовая модель"));
    m_standSource = m_texts.caption(button(QString(), "sourceStand"), QT_TR_NOOP("Реальный стенд"));
    for (auto* option : {m_testSource, m_standSource}) {
        option->setCheckable(true);
        group->addButton(option);
        sources->addWidget(option, 1);
    }
    m_testSource->setChecked(true);
    m_texts.bind([=] { m_standSource->setToolTip(m_isolatedLaunch ? tr("Доступно только при самостоятельном запуске Viewer")
                                              : tr("Подключиться к памяти стенда RaNET для чтения")); });
    m_separateModel = m_texts.caption(new QCheckBox(), QT_TR_NOOP("Запустить CabinaModel отдельно"));
    m_separateModel->setObjectName("separateModel");
    m_texts.bind([=] { m_separateModel->setToolTip(tr("Для проверки обмена между программами. Без этой опции сигналы создаёт Viewer.")); });
    options->addWidget(m_separateModel);
    options->addWidget(m_connectionNote = label({}, "purpose"));
    m_connectionNote->setWordWrap(true);

    m_standConfig = new QWidget;
    options->addWidget(m_standConfig);
    auto* config = new QVBoxLayout(m_standConfig);
    config->setContentsMargins(0, 0, 0, 0);
    auto* iniRow = new QHBoxLayout;
    config->addLayout(iniRow);
    auto* choose = m_texts.caption(button({}, "chooseRanetIni"), QT_TR_NOOP("Выбрать RaNET.ini…"));
    auto* reload = m_texts.caption(button({}, "reloadRanetIni"), QT_TR_NOOP("Обновить"));
    iniRow->addWidget(choose);
    iniRow->addWidget(reload);
    iniRow->addStretch();
    config->addWidget(m_iniLabel = label({}, "purpose"));
    m_manualStand = m_texts.caption(new QCheckBox, QT_TR_NOOP("Вручную"));
    m_manualStand->setObjectName("manualStand");
    iniRow->addWidget(m_manualStand);
    m_modelFields = new QWidget;
    config->addWidget(m_modelFields);
    auto* modelRow = new QHBoxLayout(m_modelFields);
    modelRow->setContentsMargins(0, 0, 0, 0);
    auto* model = m_texts.caption(label({}, "cardTitle"), QT_TR_NOOP("Модель RaNET"));
    modelRow->addWidget(model);
    m_standModels = new QComboBox;
    m_standModels->setObjectName("ranetModels");
    m_texts.bind([=] { m_standModels->setPlaceholderText(tr("Выберите модель…")); });
    model->setBuddy(m_standModels);
    modelRow->addWidget(m_standModels, 1);
    connect(choose, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, tr("Конфигурация RaNET"), m_iniPath, "RaNET (*.ini)");
        if (!path.isEmpty()) {
            const QSignalBlocker blocker(m_manualStand);
            m_manualStand->setChecked(false);
            refreshStand(path);
        }
    });
    connect(reload, &QPushButton::clicked, this, [this] { refreshStand(); });
    connect(m_manualStand, &QCheckBox::toggled, choose, &QWidget::setDisabled);
    connect(m_manualStand, &QCheckBox::toggled, reload, &QWidget::setDisabled);
    connect(m_manualStand, &QCheckBox::toggled, m_iniLabel, &QWidget::setHidden);

    m_connectionInputs = new QWidget;
    options->addWidget(m_connectionInputs);
    auto* fields = new QGridLayout(m_connectionInputs);
    fields->setContentsMargins(0, 0, 0, 0);
    fields->setHorizontalSpacing(12);
    auto* memoryName = m_texts.caption(label(QString(), "purpose"), QT_TR_NOOP("Имя общей памяти RaNET"));
    m_ranetMemoryNameEdit = new QLineEdit;
    m_ranetMemoryNameEdit->setObjectName("ranetMemoryName");
    memoryName->setBuddy(m_ranetMemoryNameEdit);
    fields->addWidget(memoryName, 0, 0);
    fields->addWidget(m_ranetMemoryNameEdit, 1, 0);
    memoryName->hide();
    m_ranetMemoryNameEdit->hide();
    connect(m_standSource, &QPushButton::toggled, memoryName, &QWidget::setVisible);
    connect(m_standSource, &QPushButton::toggled, m_ranetMemoryNameEdit, &QWidget::setVisible);
    auto* index = m_texts.caption(label(QString(), "purpose"), QT_TR_NOOP("Индекс модели"));
    m_ranetModelIndexSpinBox = new QSpinBox;
    m_ranetModelIndexSpinBox->setObjectName("modelIndex");
    m_ranetModelIndexSpinBox->setRange(0, MaxModelCount - 1);
    m_ranetModelIndexSpinBox->setValue(MODEL_INDEX_KAB);
    index->setBuddy(m_ranetModelIndexSpinBox);
    fields->addWidget(index, 0, 1);
    m_ranetModelIndexSpinBox->setMinimumWidth(120);
    fields->addWidget(m_ranetModelIndexSpinBox, 1, 1, Qt::AlignLeft);

    content->addWidget(m_activeSource = label({}, "cardTitle"));
    m_activeSource->setWordWrap(true);
    content->addWidget(m_ranetStatusLabel = label({}, "connectionHint"));
    m_ranetStatusLabel->setWordWrap(true);
    auto* repair = new QHBoxLayout;
    content->addLayout(repair);
    repair->addWidget(m_fixConnection = m_texts.caption(button(QString(), "connectionProject"), QT_TR_NOOP("Файлы проекта")));
    connect(m_fixConnection, &QPushButton::clicked, this, &MainWindow::showFiles);
    repair->addWidget(m_reviewBindings = m_texts.caption(button(QString(), "connectionDiagnostics"), QT_TR_NOOP("Проверить привязки")));
    connect(m_reviewBindings, &QPushButton::clicked, this, [this] {
        showPage(Diagnostics);
    });
    auto* line = new QFrame;
    line->setObjectName("projectLine");
    line->setFixedHeight(1);
    content->addWidget(line);
    content->addWidget(m_connectionMap = label({}, "purpose"));
    m_connectionMap->setWordWrap(true);
    auto* actions = new QHBoxLayout;
    content->addLayout(actions);
    actions->addWidget(m_connectionPanel = m_texts.caption(button(QString(), "connectionPanel"), QT_TR_NOOP("К панели")));
    connect(m_connectionPanel, &QPushButton::clicked, m_nav[Panel], &QAction::trigger);
    actions->addStretch();
    actions->addWidget(m_ranetConnectionButton = button({}, "ranetConnection"));
    connect(m_ranetConnectionButton, &QPushButton::clicked, this, &MainWindow::changeConnection);
    const auto refresh = [this] {
        m_connectionError.clear();
        updateAccess();
    };
    const auto sourceChanged = [this, refresh] {
        if (configuredStand())
            refreshStand();
        else
            refresh();
    };
    connect(m_standSource, &QPushButton::toggled, this, sourceChanged);
    connect(m_manualStand, &QCheckBox::toggled, this, sourceChanged);
    connect(m_separateModel, &QCheckBox::toggled, this, refresh);
    const auto edit = [this] {
        m_connectionError.clear();
        updateStatus();
    };
    connect(m_standModels, &QComboBox::currentIndexChanged, this, edit);
    connect(m_ranetModelIndexSpinBox, &QSpinBox::valueChanged, this, edit);
    connect(m_ranetMemoryNameEdit, &QLineEdit::textChanged, this, edit);
    layout->addStretch();
    return page;
}
