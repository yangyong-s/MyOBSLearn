#include "Devices.hpp"

#include <QApplication>
#include <QLabel>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

#include <obs.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

class Preview final : public QWidget {
public:
	void showFrame(const QImage &image)
	{
		frame = image;
		update();
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter painter(this);
		painter.fillRect(rect(), Qt::black);
		if (frame.isNull()) {
			painter.setPen(Qt::white);
			painter.drawText(rect(), Qt::AlignCenter, tr("等待摄像头画面"));
			return;
		}
		QRect target(QPoint(), frame.size().scaled(size(), Qt::KeepAspectRatio));
		target.moveCenter(rect().center());
		painter.setRenderHint(QPainter::SmoothPixmapTransform);
		painter.drawImage(target, frame);
	}

private:
	QImage frame;
};

int microphonePeak(const QByteArray &pcm)
{
	// Devices 的麦克风回调交付 48 kHz 单声道 float PCM。
	constexpr qsizetype sampleBytes = sizeof(float);
	float peak = 0;
	for (qsizetype offset = 0; offset + sampleBytes <= pcm.size(); offset += sampleBytes) {
		float sample;
		std::memcpy(&sample, pcm.constData() + offset, sampleBytes);
		peak = std::max(peak, std::abs(sample));
	}
	return qRound(std::min(peak, 1.0f) * 100.0f);
}

// 单独验证开发环境。预览从下面的 Qt 回调直接显示。
int checkObs()
{
	if (!obs_startup("en-US", nullptr, nullptr)) {
		qCritical("obs_startup failed");
		return 1;
	}

	obs_audio_info audio{};
	audio.samples_per_sec = 48000;
	audio.speakers = SPEAKERS_STEREO;
	const bool audioReady = obs_reset_audio(&audio);

	obs_video_info video{};
	video.graphics_module = OBS_CONTENTS "/Frameworks/libobs-metal.dylib";
	video.base_width = video.output_width = 1280;
	video.base_height = video.output_height = 720;
	video.fps_num = 30;
	video.fps_den = 1;
	video.output_format = VIDEO_FORMAT_NV12;
	video.colorspace = VIDEO_CS_709;
	video.range = VIDEO_RANGE_PARTIAL;
	video.gpu_conversion = true;
	const int videoResult = obs_reset_video(&video);

	const bool ready = audioReady && videoResult == OBS_VIDEO_SUCCESS;
	if (ready) {
		qInfo("OBS %s ready (Metal 1280x720 @ 30 fps, 48 kHz stereo)", obs_get_version_string());
	} else {
		qCritical("OBS environment check failed (audio=%d, video=%d)", audioReady, videoResult);
	}
	obs_shutdown();
	return ready ? 0 : 1;
}

} // namespace

int main(int argc, char **argv)
{
	if (argc == 2 && std::strcmp(argv[1], "--check-obs") == 0) {
		QCoreApplication app(argc, argv);
		return checkObs();
	}

	QCoreApplication::addLibraryPath(QStringLiteral(QT_ROOT "/plugins"));
	QApplication app(argc, argv);

	QWidget window;
	window.setWindowTitle(QStringLiteral("摄像头与麦克风练习"));
	window.resize(820, 560);
	auto *layout = new QVBoxLayout(&window);
	auto *preview = new Preview;
	preview->setMinimumSize(320, 180);
	layout->addWidget(preview, 1);

	auto *buttons = new QHBoxLayout;
	auto *camera = new QPushButton(QStringLiteral("开启摄像头"));
	auto *microphone = new QPushButton(QStringLiteral("开启麦克风"));
	camera->setCheckable(true);
	microphone->setCheckable(true);
	buttons->addWidget(camera);
	buttons->addWidget(microphone);
	layout->addLayout(buttons);

	auto *meter = new QProgressBar;
	meter->setRange(0, 100);
	meter->setFormat(QStringLiteral("麦克风峰值 %p%"));
	meter->setValue(0);
	layout->addWidget(meter);
	auto *cameraStatus = new QLabel;
	auto *microphoneStatus = new QLabel;
	layout->addWidget(cameraStatus);
	layout->addWidget(microphoneStatus);

	lab::Devices devices;
	QObject::connect(camera, &QPushButton::clicked, &devices, [&](bool enabled) {
		camera->setEnabled(false);
		devices.camera(enabled);
	});
	QObject::connect(microphone, &QPushButton::clicked, &devices, [&](bool enabled) {
		microphone->setEnabled(false);
		devices.microphone(enabled);
	});

	// 摄像头回调：接到已转换成 QImage 的采集帧，更新本地预览。
	QObject::connect(&devices, &lab::Devices::video, preview, &Preview::showFrame);
	// 麦克风回调：读取采样，更新输入电平。
	QObject::connect(&devices, &lab::Devices::audio, meter,
	                 [meter](const QByteArray &pcm) { meter->setValue(microphonePeak(pcm)); });
	QObject::connect(
	        &devices, &lab::Devices::result, &window, [&](bool isCamera, bool enabled, const QString &error) {
		        auto *button = isCamera ? camera : microphone;
		        button->setChecked(enabled);
		        button->setEnabled(true);
		        if (isCamera) {
			        camera->setText(enabled ? QStringLiteral("关闭摄像头") : QStringLiteral("开启摄像头"));
			        cameraStatus->setText(error);
		        } else {
			        microphone->setText(enabled ? QStringLiteral("关闭麦克风")
				                            : QStringLiteral("开启麦克风"));
			        microphoneStatus->setText(error);
		        }
	        });

	window.show();
	return app.exec();
}
