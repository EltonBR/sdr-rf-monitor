#include "ui/MainWindow.hpp"

#include <QApplication>
#include <QLocale>
#include <clocale>

int main(int argc, char **argv) {
  std::setlocale(LC_NUMERIC, "C");
  QLocale::setDefault(QLocale::c());
  QApplication app(argc, argv);
  ui::MainWindow window;
  window.show();
  return app.exec();
}
