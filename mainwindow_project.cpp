#include "mainwindow.h"
#include "bindingmanager.h"
#include "panelscenario.h"
#include "scenarioeditor.h"
#include "selfcheckwidget.h"
#include "simplifielcabview.h"

#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QScreen>
#include <QSpinBox>
#include <memory>
#include <vector>

void MainWindow::saveCabinAs()
{
    const QFileInfo scene(activeView()->scenePath());
    const QString suggested = m_projectFile.isEmpty()
        ? scene.dir().filePath(scene.completeBaseName() + ".cabin") : m_projectFile;
    QFileDialog dialog(this, tr("Сохранить кабину"), suggested, tr("Кабина Viewer (*.cabin)"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix("cabin");
    if (dialog.exec() != QDialog::Accepted)
        return;
    const auto error = saveCabinProject(dialog.selectedFiles().first());
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("Сохранение кабины"), error);
    else
        updateProject();
}

QString MainWindow::saveCabinProject(const QString& path)
{
    if (!path.endsWith(".cabin", Qt::CaseInsensitive))
        return tr("Выберите файл с расширением .cabin.");
    if (!m_constructorSession.isEmpty() || m_loading || m_connecting)
        return tr("Сохранение недоступно во время загрузки или предпросмотра из Конструктора.");
    const auto base = QFileInfo(path).absoluteDir();
    const auto relative = [&base](const QString& file) {
        return file.startsWith(":/") ? file : base.relativeFilePath(file);
    };
    QJsonArray panels, maps;
    QList<SimplifiedCabView*> views{m_cabView};
    for (auto* panel : m_panels)
        views << panel->cabView();
    for (auto* view : views) {
        if (view->scenePath().isEmpty())
            continue;
        auto* links = m_bridge->bindingsForView(view);
        const auto bindings = links->currentFilePath();
        if (links->hasUnsavedChanges() || (!links->bindings().isEmpty() && !QFileInfo(bindings).isFile()))
            return tr("Сначала сохраните привязки панели %1.").arg(view->scenePath());
        if (!QFileInfo(view->scenePath()).isFile() || !ComponentLibrarySettings::isLibrary(view->componentLibraryPath()))
            return tr("Проверьте сцену и библиотеку панели %1.").arg(view->scenePath());
        QJsonObject panel{{"main", view == m_cabView}, {"scene", relative(view->scenePath())},
                          {"library", relative(view->componentLibraryPath())}};
        if (QFileInfo(bindings).isFile())
            panel["bindings"] = relative(bindings);
        if (view != m_cabView)
            panel["geometry"] = QString::fromLatin1(view->window()->saveGeometry().toBase64());
        panels.append(panel);
    }
    if (panels.isEmpty())
        return tr("Сначала откройте хотя бы одну панель.");
    for (const auto& map : m_loadedRmpPaths) {
        if (!QFileInfo(map).isFile())
            return tr("Карта недоступна — %1").arg(map);
        maps.append(relative(map));
    }
    const QJsonObject project{{"version", 1}, {"panels", panels}, {"maps", maps},
                              {"model", m_ranetModelIndexSpinBox->value()},
                              {"geometry", QString::fromLatin1(saveGeometry().toBase64())}};
    QSaveFile file(path);
    const auto bytes = QJsonDocument(project).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return file.errorString();
    m_projectFile = QFileInfo(path).absoluteFilePath();
    rememberCabin(m_projectFile);
    return {};
}

QString MainWindow::loadCabinProject(const QString& path)
{
    if (m_connected || m_connecting || m_loading || m_scenario->active() || !m_constructorSession.isEmpty())
        return tr("Завершите загрузку или проверку и отключите обмен перед сменой кабины.");
    const auto unsaved = tr("Перед сменой кабины сохраните изменения привязок.");
    if (m_bridge->bindingsForView(m_cabView)->hasUnsavedChanges())
        return unsaved;
    for (auto* panel : m_panels)
        if (panel->bindingManager()->hasUnsavedChanges())
            return unsaved;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return tr("Не удалось открыть %1. %2").arg(path, file.errorString());
    const auto project = QJsonDocument::fromJson(file.readAll()).object();
    const auto entries = project["panels"].toArray();
    const int model = project.value("model").toInt(MODEL_INDEX_KAB);
    if (project["version"].toInt() != 1 || entries.isEmpty() || !project["maps"].isArray()
        || model < m_ranetModelIndexSpinBox->minimum() || model > m_ranetModelIndexSpinBox->maximum())
        return tr("Проверьте формат и версию проекта %1.").arg(path);
    const auto base = QFileInfo(path).absoluteDir();
    const auto resolve = [&base](const QJsonValue& value) {
        const auto name = value.toString();
        return name.isEmpty() || name.startsWith(":/") ? name : QDir::cleanPath(base.absoluteFilePath(name));
    };
    QStringList maps;
    for (const auto& entry : project["maps"].toArray()) {
        const auto map = resolve(entry);
        if (!QFileInfo(map).isFile())
            return tr("Не найдена карта %1.").arg(map);
        maps << map;
    }
    if (!maps.isEmpty()) {
        // Use the reader's batch validation before replacing any open windows.
        QString error;
        ReadRanet probe;
        connect(&probe, &ReadRanet::catalogResult, &probe,
                [&error](const QStringList&, const QString& message) { error = message; });
        probe.loadSourcesFromRmpFiles(maps);
        if (!error.isEmpty())
            return error;
    }

    QSet<QString> scenes;
    QJsonObject primary;
    std::vector<std::unique_ptr<SceneWindow>> windows;
    for (const auto& entry : entries) {
        const auto panel = entry.toObject();
        const auto scene = resolve(panel["scene"]);
        const auto key = QFileInfo(scene).canonicalFilePath();
        const auto library = resolve(panel["library"]);
        const auto bindings = resolve(panel["bindings"]);
        if (!QFileInfo(scene).isFile() || scenes.contains(key))
            return tr("Сцена отсутствует или указана дважды — %1").arg(scene);
        scenes.insert(key);
        if (!ComponentLibrarySettings::isLibrary(library))
            return tr("Библиотека компонентов недоступна — %1").arg(library);
        if (panel.contains("bindings") && !QFileInfo(bindings).isFile())
            return tr("Не найдены привязки — %1").arg(bindings);
        if (panel["main"].toBool()) {
            if (!primary.isEmpty())
                return tr("В кабине может быть только одна главная панель.");
            primary = panel;
            continue;
        }
        auto* window = preparePanel(scene, library, bindings);
        if (!window)
            return tr("Не удалось загрузить панель %1.").arg(scene);
        windows.emplace_back(window);
        if (panel.contains("geometry"))
            window->restoreGeometry(QByteArray::fromBase64(panel["geometry"].toString().toLatin1()));
    }
    if (!m_scenarioEditor->mayDiscard())
        return tr("Открытие кабины отменено.");
    // loadJsonScene commits the scene and its bindings together. Until it succeeds
    // all external windows are hidden and owned only by the staging list.
    auto* links = m_bridge->bindingsForView(m_cabView);
    if (!primary.isEmpty()) {
        const auto previous = m_cabView->componentLibraryPath();
        m_cabView->setComponentLibraryPath(resolve(primary["library"]));
        if (!m_cabView->loadJsonScene(resolve(primary["scene"]), links, resolve(primary["bindings"]))) {
            m_cabView->setComponentLibraryPath(previous);
            return tr("Не удалось открыть главную панель %1.").arg(primary["scene"].toString());
        }
    } else {
        m_cabView->clearScene();
        links->clear();
    }
    m_selfCheck->stop();
    m_scenario->reset();
    while (!m_panels.isEmpty())
        delete m_panels.takeLast();
    m_viewName = primary.isEmpty() ? windows.front()->viewName() : QStringLiteral("Main View");
    if (project.contains("geometry")) {
        restoreGeometry(QByteArray::fromBase64(project["geometry"].toString().toLatin1()));
    } else if (!primary.isEmpty() && windows.size() == 2) {
        // A portable three-panel project has no coordinates from the author's monitor.
        const auto area = screen()->availableGeometry().adjusted(10, 32, -10, -10);
        const int split = qMax(1000, area.width() * 3 / 5);
        if (area.width() - split >= 560 && area.height() >= 740) {
            setWindowState(Qt::WindowNoState);
            setGeometry(area.x(), area.y(), split - 10, area.height());
            for (int i = 0; i < 2; ++i)
                windows[i]->setGeometry(area.x() + split + 10, area.y() + i * (area.height() / 2 + 20),
                                        area.width() - split - 10, area.height() / 2 - 20);
        }
    }
    for (auto& window : windows)
        attachPanel(window.release());
    m_projectFile = QFileInfo(path).absoluteFilePath();
    rememberCabin(m_projectFile);
    m_search->clear();
    rebuildComponents();
    m_testSource->setChecked(true);
    m_separateModel->setChecked(true);
    m_ranetModelIndexSpinBox->setValue(model);
    loadMaps(maps, true);
    m_bridge->setSimulationPaused(false);
    requestMode(Mode::Simulation);
    return {};
}
