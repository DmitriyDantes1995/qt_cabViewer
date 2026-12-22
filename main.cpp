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
    parser.addOption({"library", "Use this ComponentLibrary for the preview only.", "directory"});
    parser.process(app);

    MainWindow::Simulation simulation;
    if (parser.isSet("simulate-scene")) {
        const QFileInfo scene(parser.value("simulate-scene"));
        const auto library = parser.value("library");
        if (parser.isSet("simulate-su27") || !scene.isFile() || !ComponentLibrarySettings::isLibrary(library))
            parser.showHelp(1);
        simulation = {scene.absoluteFilePath(), QFileInfo(library).absoluteFilePath(), ":/debug/import/ModelKab.rmp"};
    } else {
        simulation.map = parser.value("simulate-su27");
        if (parser.isSet("library") || (parser.isSet("simulate-su27") && !QFileInfo(simulation.map).isFile()))
            parser.showHelp(1);
    }
    MainWindow window(nullptr, simulation);
    if (simulation.scene.isEmpty() && simulation.map.isEmpty()) window.show();
    else window.showMaximized();

    return app.exec();
}