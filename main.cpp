#include <QApplication>
#include "mainwindow.h"

int main(int argc, char* argv[])
{
	QApplication app(argc, argv);
	app.setApplicationName(QObject::tr("网页链接提取工具"));

	// 改为堆分配，并设置 WA_DeleteOnClose，避免退出时与 C++ 局部变量析构冲突
	MainWindow* window = new MainWindow();
	window->setAttribute(Qt::WA_DeleteOnClose);
	window->resize(1100, 700);
	window->show();

	return app.exec();
}