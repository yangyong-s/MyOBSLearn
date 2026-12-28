#pragma once
#include <QImage>
#include <QObject>
#include <memory>

namespace lab {
bool bootObs();
void stopObs();

struct Experiment;
class Engine final : public QObject {
	Q_OBJECT
public:
	explicit Engine(QString folder);
	~Engine() override;
public slots:
	void start();
	void selectLesson(int id, int initial);
	void run(int id, int button, int value);
	void camera(QImage frame);
	void audio(QByteArray pcm);
	void shutdown();
signals:
	void display(QImage cam, QImage pgm, QString stats, int inputPeak, int outputPeak);
	void message(QString text);
	void saved(QString path);
	void ready(int id);

private:
	void tick();
	QString folder;
	std::unique_ptr<Experiment> lab;
	int pending = 1;
	int initial = 0;
	bool closing = false;
	QImage image;
	QByteArray microphone;
	uint64_t received = 0;
};
} // namespace lab
