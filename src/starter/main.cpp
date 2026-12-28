#include "Devices.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QMutex>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

#include <obs.hpp>
#include <graphics/vec2.h>
#include <util/platform.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace {

class Preview final : public QWidget {
public:
	explicit Preview(QString emptyText) : emptyText(std::move(emptyText)) { setMinimumSize(320, 180); }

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
			painter.drawText(rect(), Qt::AlignCenter, emptyText);
			return;
		}
		QRect target(QPoint(), frame.size().scaled(size(), Qt::KeepAspectRatio));
		target.moveCenter(rect().center());
		painter.setRenderHint(QPainter::SmoothPixmapTransform);
		painter.drawImage(target, frame);
	}

private:
	const QString emptyText;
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

constexpr int programWidth = 1280;
constexpr int programHeight = 720;
constexpr int programFps = 30;

class ProgramOutput final {
public:
	bool start();
	~ProgramOutput();
	void submit(const QImage &image);
	QImage takeFrame();

private:
	static void receive(void *context, video_data *frame);

	bool started = false;
	bool watching = false;
	OBSSourceAutoRelease source;
	OBSSceneAutoRelease scene;
	QMutex mutex;
	QImage latest;
};

bool ProgramOutput::start()
{
	if (!obs_startup("en-US", nullptr, nullptr)) {
		qCritical("obs_startup failed");
		return false;
	}
	started = true;

	obs_audio_info audio{};
	// OBS 混音采样率设为 48 kHz，与麦克风输入一致，避免额外重采样。
	audio.samples_per_sec = 48000;
	// OBS 使用立体声混音，输出左、右两个声道。
	audio.speakers = SPEAKERS_STEREO;
	const bool audioReady = obs_reset_audio(&audio);

	obs_video_info video{};
	video.graphics_module = OBS_CONTENTS "/Frameworks/libobs-metal.dylib";
	video.base_width = video.output_width = programWidth;
	video.base_height = video.output_height = programHeight;
	video.fps_num = programFps;
	video.fps_den = 1;
	video.output_format = VIDEO_FORMAT_NV12;
	video.colorspace = VIDEO_CS_709;
	video.range = VIDEO_RANGE_PARTIAL;
	video.gpu_conversion = true;
	const int videoResult = obs_reset_video(&video);

	if (!audioReady || videoResult != OBS_VIDEO_SUCCESS) {
		qCritical("OBS initialization failed (audio=%d, video=%d)", audioReady, videoResult);
		return false;
	}

	obs_source_info info{};
	info.id = "starter_camera";
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_ASYNC_VIDEO;
	info.get_name = [](void *) { return "Starter Camera"; };
	info.create = [](obs_data_t *, obs_source_t *source) -> void * { return source; };
	info.destroy = [](void *) {};
	obs_register_source(&info);

	source = obs_source_create_private(info.id, "CAM", nullptr);
	scene = obs_scene_create_private("Starter PGM");
	auto *item = scene && source ? obs_scene_add(scene, source) : nullptr;
	if (!item) {
		qCritical("OBS camera scene creation failed");
		return false;
	}
	// 给相机图层设定一个与节目画布同样大的边界框（1280×720）。
	vec2 bounds;
	vec2_set(&bounds, programWidth, programHeight);
	obs_sceneitem_set_bounds(item, &bounds);
	// 等比缩放到框内，完整保留相机画面。比例不同时，上下或左右会留边。
	obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_SCALE_INNER);
	// 把缩放后的相机画面放在边界框中央。
	obs_sceneitem_set_bounds_alignment(item, OBS_ALIGN_CENTER);
	// 把整个场景接到主输出的 0 号通道，让 OBS 合成节目画面（PGM）。
	obs_set_output_source(0, obs_scene_get_source(scene));

	// 下面设置的是右侧预览回调要收到的像素规格，OBS 节目管线仍配置为 NV12。
	video_scale_info scale{};
	scale.width = programWidth;
	scale.height = programHeight;
	scale.format = VIDEO_FORMAT_RGBA; // 字节顺序为 R、G、B、A，便于转成 QImage。
	scale.range = VIDEO_RANGE_FULL;   // 请求全范围输出，RGB 分量可用 0–255。
	scale.colorspace = VIDEO_CS_709;   // 颜色转换使用 Rec.709。
	// 合成后，OBS 在输出线程调用 receive(this, frame)。this 用来找到当前 ProgramOutput 实例。
	obs_add_raw_video_callback(&scale, receive, this);
	watching = true;
	return true;
}

ProgramOutput::~ProgramOutput()
{
	if (!started) {
		return;
	}
	if (watching) {
		obs_remove_raw_video_callback(receive, this);
		obs_set_output_source(0, nullptr);
	}
	scene = nullptr;
	source = nullptr;
	obs_wait_for_destroy_queue();
	obs_shutdown();
}

void ProgramOutput::submit(const QImage &image)
{
	if (image.isNull()) {
		obs_source_output_video(source, nullptr);
		return;
	}
	auto rgba = image.convertToFormat(QImage::Format_RGBA8888);
	obs_source_frame frame{};
	frame.data[0] = rgba.bits();
	frame.linesize[0] = uint32_t(rgba.bytesPerLine());
	frame.width = rgba.width();
	frame.height = rgba.height();
	frame.format = VIDEO_FORMAT_RGBA;
	frame.timestamp = os_gettime_ns();
	frame.full_range = true;
	obs_source_output_video(source, &frame);
}

void ProgramOutput::receive(void *context, video_data *frame)
{
	auto &output = *static_cast<ProgramOutput *>(context);
	// OBS 输出线程的帧内存在回调返回后会复用，先复制，再交给 Qt 界面线程。
	auto copy = QImage(frame->data[0], programWidth, programHeight, frame->linesize[0],
	                   QImage::Format_RGBA8888)
	                    .copy();
	QMutexLocker lock(&output.mutex);
	output.latest = std::move(copy);
}

QImage ProgramOutput::takeFrame()
{
	QMutexLocker lock(&mutex);
	return std::exchange(latest, QImage{});
}

int checkObs()
{
	ProgramOutput output;
	if (!output.start()) {
		return 1;
	}

	// 用一张竖向测试图验证送帧、OBS 场景缩放和节目回调，无需开启摄像头。
	QImage input(240, 320, QImage::Format_RGBA8888);
	input.fill(Qt::green);
	QElapsedTimer timeout;
	timeout.start();
	while (timeout.elapsed() < 3000) {
		output.submit(input);
		QThread::msleep(1000 / programFps);
		const auto frame = output.takeFrame();
		if (frame.isNull()) {
			continue;
		}
		const auto center = frame.pixelColor(programWidth / 2, programHeight / 2);
		const auto edge = frame.pixelColor(0, programHeight / 2);
		if (center.green() > 200 && center.red() < 30 && center.blue() < 30 && edge.green() < 30) {
			qInfo("OBS %s ready (Metal 1280x720 @ 30 fps, 48 kHz stereo); program video verified",
			      obs_get_version_string());
			return 0;
		}
	}
	qCritical("OBS program video check failed");
	return 1;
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

	ProgramOutput program;
	const bool obsReady = program.start();
	QWidget window;
	window.setWindowTitle(QStringLiteral("摄像头与 OBS 输出练习"));
	window.resize(1100, 460);
	auto *layout = new QVBoxLayout(&window);
	auto *previews = new QHBoxLayout;
	auto *preview = new Preview(QStringLiteral("等待摄像头画面"));
	auto *programPreview = new Preview(obsReady ? QStringLiteral("等待 OBS 输出")
	                                            : QStringLiteral("OBS 初始化失败"));
	auto addPreview = [previews](const QString &title, Preview *panel) {
		auto *column = new QVBoxLayout;
		column->addWidget(new QLabel(title));
		column->addWidget(panel, 1);
		previews->addLayout(column, 1);
	};
	addPreview(QStringLiteral("CAM · 相机实时预览"), preview);
	addPreview(QStringLiteral("PGM · OBS 节目输出"), programPreview);
	layout->addLayout(previews, 1);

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
	QTimer programTimer;
	if (obsReady) {
		QObject::connect(&devices, &lab::Devices::video, &window,
		                 [&program](const QImage &image) { program.submit(image); });
		// GUI 只取最新一帧，避免界面繁忙时在事件队列里积攒节目帧。
		QObject::connect(&programTimer, &QTimer::timeout, programPreview, [&program, programPreview] {
			const auto frame = program.takeFrame();
			if (!frame.isNull()) {
				programPreview->showFrame(frame);
			}
		});
		programTimer.start(1000 / programFps);
	}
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
