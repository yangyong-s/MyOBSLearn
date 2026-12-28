#include "Window.hpp"
#include "Engine.hpp"
#include <QApplication>
#include <QPermissions>
#include <QTemporaryDir>
#include <QStandardPaths>
#include <QMessageBox>
#include <memory>

int main(int argc, char **argv)
{
	QCoreApplication::addLibraryPath(QStringLiteral(QT_ROOT "/plugins"));
	QApplication app(argc, argv);
	app.setOrganizationName("Learning");
	app.setApplicationName("ObsLearningLab");
	if (app.arguments().contains("--permissions")) {
		qInfo() << "仅查询权限，不开启设备。Camera" << app.checkPermission(QCameraPermission{}) << "Mic"
		        << app.checkPermission(QMicrophonePermission{});
		return 0;
	}
	bool demo = app.arguments().contains("--demo");
	QString folder = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + "/ObsLearningLab";
	if (demo) {
		QTemporaryDir tmp;
		if (!tmp.isValid()) {
			qCritical() << "ERROR demo" << tmp.errorString();
			return 1;
		}
		tmp.setAutoRemove(false);
		folder = tmp.path();
		qInfo().noquote() << "DEMO_DIR" << folder;
	}
	if (!lab::bootObs()) {
		if (!demo) {
			QMessageBox::critical(nullptr, "OBS 初始化失败",
			                      "请确认 Studio Debug 的 Metal、libobs 和插件目录仍在，详见 README。");
		}
		return 1;
	}
	std::unique_ptr<QWidget> window(lab::makeWindow(folder, demo));
	window->show();
	int result = app.exec();
	window.reset();
	lab::stopObs();
	return result;
}
