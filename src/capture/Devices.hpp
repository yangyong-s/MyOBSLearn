#pragma once

#include <QAudioSource>
#include <QCamera>
#include <QImage>
#include <QMediaCaptureSession>
#include <QVideoSink>

#include <memory>

namespace lab {

// 真实设备只在用户点击后申请权限。设备对象留在 GUI 线程，跨线程只传有所有权的数据。
class Devices final : public QObject {
	Q_OBJECT

public:
	void camera(bool enable);
	void microphone(bool enable);

signals:
	void video(QImage image);
	void audio(QByteArray pcm);
	void result(bool isCamera, bool enabled, QString error);

private:
	unsigned cameraGeneration = 0;
	unsigned micGeneration = 0;
	std::unique_ptr<QMediaCaptureSession> session_;
	std::unique_ptr<QCamera> camera_;
	std::unique_ptr<QAudioSource> microphone_;
};

} // namespace lab
