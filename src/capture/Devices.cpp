#include "Devices.hpp"

#include <QCoreApplication>
#include <QMediaDevices>
#include <QPermissions>
#include <QTimer>
#include <QVideoFrame>

namespace lab {

void Devices::camera(bool enable)
{
	const auto request = ++cameraGeneration;
	if (!enable) {
		if (camera_) {
			camera_->stop();
		}
		session_.reset();
		camera_.reset();
		emit video({});
		emit result(true, false, {});
		return;
	}
	qApp->requestPermission(QCameraPermission{}, this, [this, request](const QPermission &permission) {
		if (request != cameraGeneration) {
			return;
		}
		if (permission.status() != Qt::PermissionStatus::Granted ||
		    QMediaDevices::defaultVideoInput().isNull()) {
			emit result(true, false, tr("请检查相机权限和默认视频设备"));
			return;
		}
		session_ = std::make_unique<QMediaCaptureSession>();
		camera_ = std::make_unique<QCamera>();
		auto *sink = new QVideoSink(session_.get());
		session_->setCamera(camera_.get());
		session_->setVideoSink(sink);
		auto *watchdog = new QTimer(sink);
		watchdog->setSingleShot(true);
		watchdog->setInterval(8000);
		connect(
		        watchdog, &QTimer::timeout, this,
		        [this, request] {
			        if (request != cameraGeneration) {
				        return;
			        }
			        camera(false);
			        emit result(true, false, tr("摄像头长时间未送帧，已停止采集"));
		        },
		        Qt::QueuedConnection);
		watchdog->start();
		connect(sink, &QVideoSink::videoFrameChanged, sink, [this, watchdog](const QVideoFrame &frame) {
			if (frame.isValid()) {
				auto pixels = frame.toImage();
				if (!pixels.isNull()) {
					watchdog->start();
					emit video(pixels);
				}
			}
		});
		connect(
		        camera_.get(), &QCamera::errorOccurred, camera_.get(),
		        [this](QCamera::Error, const QString &reason) {
			        camera(false);
			        emit result(true, false, reason);
		        },
		        Qt::QueuedConnection);
		camera_->start();
		emit result(true, true, {});
	});
}

void Devices::microphone(bool enable)
{
	const auto request = ++micGeneration;
	if (!enable) {
		if (microphone_) {
			microphone_->stop();
		}
		microphone_.reset();
		emit audio({});
		emit result(false, false, {});
		return;
	}
	qApp->requestPermission(QMicrophonePermission{}, this, [this, request](const QPermission &permission) {
		if (request != micGeneration) {
			return;
		}
		if (permission.status() != Qt::PermissionStatus::Granted) {
			emit result(false, false, tr("麦克风未获授权"));
			return;
		}
		QAudioFormat format;
		format.setSampleRate(48000);
		format.setChannelCount(1);
		format.setSampleFormat(QAudioFormat::Float);
		const auto device = QMediaDevices::defaultAudioInput();
		if (device.isNull() || !device.isFormatSupported(format)) {
			emit result(false, false, tr("默认麦克风不支持 48 kHz 单声道浮点采集"));
			return;
		}
		microphone_ = std::make_unique<QAudioSource>(device, format);
		auto *input = microphone_->start();
		if (!input) {
			microphone_.reset();
			emit result(false, false, tr("无法打开麦克风"));
			return;
		}
		connect(input, &QIODevice::readyRead, input, [this, input] {
			const auto samples = input->readAll();
			if (!samples.isEmpty()) {
				emit audio(samples);
			}
		});
		connect(
		        microphone_.get(), &QAudioSource::stateChanged, microphone_.get(),
		        [this](QAudio::State state) {
			        if (state == QAudio::StoppedState && microphone_->error() != QAudio::NoError) {
				        microphone(false);
				        emit result(false, false, tr("麦克风采集已中断"));
			        }
		        },
		        Qt::QueuedConnection);
		emit result(false, true, {});
	});
}

} // namespace lab
