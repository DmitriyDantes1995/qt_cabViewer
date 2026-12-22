#include "readranet.h"
#include <QCoreApplication>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments() != QStringList{app.arguments().first(), "--private-model"})
        return 1;
    ReadRanet model;
    return model.serveTestModel();
}
