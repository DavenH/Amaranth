#include <QtQuickTest/quicktest.h>

#include "DemoSetup.h"

int main(int argc, char** argv) {
    configureDemoGraphics();
    registerDemoTypes();
    return quick_test_main(argc, argv, "qt-quick-workbench", QT_QMLTEST_SOURCE_DIR);
}
