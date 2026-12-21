#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"simulate-su27", "Open Su27.json on a private simulated ModelKab.", "rmp"});
    parser.process(app);
    const auto model = parser.value("simulate-su27");
    if (parser.isSet("simulate-su27") && !QFileInfo(model).isFile())
        parser.showHelp(1);
    MainWindow window(nullptr, model);
    if (model.isEmpty()) window.show();
    else window.showMaximized();

    return app.exec();
}