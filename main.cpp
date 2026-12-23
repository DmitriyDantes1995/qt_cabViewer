#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    QTranslator componentLabels;
    if (componentLabels.load(":/translation/ru.qm"))
        app.installTranslator(&componentLabels);
    else
        qWarning("Cannot load Constructor component translations");

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"simulate-su27", "Open Su27.json on a private simulated ModelKab.", "rmp"});
    parser.addOption({"simulate-scene", "Open a Constructor preview in isolated simulation.", "scene.json"});
    parser.addOption({"simulate-cabin", "Open a Viewer cabin project in isolated simulation.", "project.cabin"});
    parser.addOption({"panel", "Open another Constructor scene in its own simulation window. Repeat for more panels.", "scene.json"});
    parser.addOption({"constructor-session", "Return saved bindings to the launching Constructor.", "local-name"});
    parser.addOption({"library", "Use this ComponentLibrary for this simulation only.", "directory"});
    parser.process(app);

    MainWindow::Simulation simulation;
    if (parser.isSet("constructor-session") && !parser.isSet("simulate-scene"))
        parser.showHelp(1);
    if (parser.isSet("library")) {
        const auto library = parser.value("library");
        if ((!parser.isSet("simulate-scene") && !parser.isSet("simulate-su27"))
            || !ComponentLibrarySettings::isLibrary(library))
            parser.showHelp(1);
        simulation.library = QFileInfo(library).absoluteFilePath();
    }
    if (parser.isSet("simulate-cabin")) {
        const QFileInfo project(parser.value("simulate-cabin"));
        if (!project.isFile() || project.suffix().compare("cabin", Qt::CaseInsensitive)
            || parser.isSet("simulate-scene") || parser.isSet("simulate-su27") || parser.isSet("panel"))
            parser.showHelp(1);
        simulation.scene = project.absoluteFilePath();
    } else if (parser.isSet("simulate-scene")) {
        const QFileInfo scene(parser.value("simulate-scene"));
        if (parser.isSet("simulate-su27") || !scene.isFile() || simulation.library.isEmpty())
            parser.showHelp(1);
        simulation.scene = scene.absoluteFilePath();
        simulation.session = parser.value("constructor-session");
        simulation.map = ":/debug/import/ModelKab.rmp";
    } else if (parser.isSet("simulate-su27")) {
        const QFileInfo map(parser.value("simulate-su27"));
        if (!map.isFile())
            parser.showHelp(1);
        simulation.map = map.absoluteFilePath();
    }
    const auto panels = parser.values("panel");
    for (const auto& file : panels)
        if (simulation.map.isEmpty() || !QFileInfo(file).isFile())
            parser.showHelp(1);
    MainWindow window(nullptr, simulation);
    if (parser.isSet("simulate-cabin") || (simulation.scene.isEmpty() && simulation.map.isEmpty())) window.show();
    else window.showMaximized();
    for (const auto& file : panels)
        window.openPanel(file);

    return app.exec();
}
