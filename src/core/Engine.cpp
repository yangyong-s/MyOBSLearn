#include "Engine.hpp"
#include <obs.hpp>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <util/platform.h>
extern "C" {
#include <libswscale/swscale.h>
}

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QPainter>
#include <QTemporaryDir>
#include <QThread>
#include <QChronoTimer>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <deque>
#include <stdexcept>
namespace lab {
void registerDrawing();
#include "Bootstrap.inc"
#include "Sink.hpp"

constexpr uint64_t ms = 1000000;
static std::atomic_uint draws{0};
static std::atomic_uint creations{0};
static std::atomic_uint updates{0};
static std::atomic_uint destructions{0};

struct Experiment {
	Engine &owner;
	const int lesson;
	int value;
	const QString folder;
	Experiment(Engine &engine, int id, int initial, QString path)
	        : owner(engine),
	          lesson(id),
	          value(initial),
	          folder(path)
	{
	}
	void log(const QString &line)
	{
		qInfo().noquote() << lesson << line;
		emit owner.message(line);
	}
	void fail(QString what)
	{
		qCritical().noquote() << lesson << what;
		log("ERROR · " + what);
	}

	OBSSourceAutoRelease camera = obs_source_create_private("lab_video", "CAM", nullptr);
	OBSSourceAutoRelease badge = obs_source_create_private("lab_video", "Overlay", nullptr);
	OBSSourceAutoRelease audio = obs_source_create_private("lab_audio", "PCM", nullptr);
	OBSSceneAutoRelease scene = obs_scene_create("PGM");
	OBSDataAutoRelease config = obs_data_create();
	OBSSourceAutoRelease extra, player;
	OBSWeakSourceAutoRelease weak;
	obs_sceneitem_t *base = nullptr, *layer = nullptr, *sample = nullptr, *item = nullptr;
	obs_view_t *view = nullptr;
	video_t *clean = nullptr;
	std::unique_ptr<Sink> cache, record;
	QTemporaryDir clips;
	QMutex mutex;
	QImage program;
	std::atomic_int mixed{0};
	std::atomic_bool ended{false};
	OBSSignal endSignal;
	bool watching = false, draining = false, waiting = false, take = false;
	uint64_t deadline = 0, playStart = 0;
	int sequence = 0;
	int64_t number = 0;
	uint64_t previous = 0, now = 0;
	int mode = 0, score = 0, skipped = 0, heldPeak = 0, rate = 48000;
	bool single = false, paused = false, overlay = false, muted = false, follow = false, other = false;
	bool small = false, half = false;
	QString stats, caption;

	std::deque<QImage> queue;
	std::deque<std::pair<uint64_t, QByteArray>> packets;
	uint64_t lastDelivery = 0;
	const uint64_t originalDiscards = cameraDiscards.load();
	SwsContext *converter = nullptr;
	void setup()
	{
		require(camera && badge && audio && scene && clips.isValid() && config, "初始化源与场景");
		base = obs_scene_add(scene, camera);
		layer = obs_scene_add(scene, badge);
		require(base && layer, "添加图层");
		obs_set_output_source(0, obs_scene_get_source(scene));
		obs_set_output_source(1, audio);
		obs_source_set_audio_mixers(audio, 3);
		video_scale_info scale{};
		scale.width = width;
		scale.height = height;
		scale.format = VIDEO_FORMAT_RGBA;
		scale.range = VIDEO_RANGE_FULL;
		scale.colorspace = VIDEO_CS_709;
		obs_add_raw_video_callback(&scale, receive, this);
		obs_add_raw_audio_callback(0, nullptr, receiveAudio, this);
		watching = true;
		obs_sceneitem_set_visible(layer, false);
		log("已准备 · CAM → Scene → PGM");
	}
	static void receive(void *ctx, video_data *frame)
	{
		auto &p = *static_cast<Experiment *>(ctx);
		auto copy = QImage(frame->data[0], width, height, frame->linesize[0], QImage::Format_RGBA8888).copy();
		QMutexLocker guard(&p.mutex);
		p.program = std::move(copy);
	}
	static void receiveAudio(void *ctx, size_t, audio_data *data)
	{
		auto &p = *static_cast<Experiment *>(ctx);
		float level = 0;
		auto *samples = reinterpret_cast<float *>(data->data[0]);
		if (!samples) {
			return;
		}
		for (unsigned i = 0; i < data->frames; i++) {
			level = std::max(level, std::abs(samples[i]));
		}
		int old = p.mixed.load();
		while (old < int(level * 1000) && !p.mixed.compare_exchange_weak(old, int(level * 1000))) {
		}
	}
	void hideExtra()
	{
		if (sample) {
			obs_sceneitem_remove(sample);
		}
		sample = nullptr;
		extra = nullptr;
	}
	void addExtra(const char *id)
	{
		hideExtra();
		extra = obs_source_create_private(id, "Example", config);
		require(extra, "创建示例源");
		sample = obs_scene_add(scene, extra);
		require(sample, "示例源加入场景失败");
	}
	void back()
	{
		take = false;
		endSignal.Disconnect();
		if (item) {
			obs_sceneitem_remove(item);
			item = nullptr;
			log("返回现场 · 已移除回放层");
		}
		player = nullptr;
		ended = false;
		obs_source_set_audio_mixers(audio, 3);
	}
	void drain()
	{
		draining = true;
		back();
		if (record) {
			record->stop();
		}
		if (cache && !waiting) {
			cache->stop();
		}
	}
	~Experiment()
	{
		if (watching) {
			obs_remove_raw_video_callback(receive, this);
			obs_remove_raw_audio_callback(0, receiveAudio, this);
		}
		back();
		obs_set_output_source(0, nullptr);
		obs_set_output_source(1, nullptr);
		if (scene) {
			obs_canvas_scene_remove(scene);
		}
		if (view) {
			if (clean) {
				obs_view_remove(view);
			}
			obs_view_set_source(view, 0, nullptr);
			obs_view_destroy(view);
		}
		sws_freeContext(converter);
	}
	void action(int button);
	void frame(const QImage &input, QByteArray &pcm);
	void outputs();
#include "Activities.inc"
};

void registerDrawing()
{
	obs_source_info info{};
	info.id = "lab_draw";
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW;
	info.get_name = [](void *) {
		return "Drawing";
	};
	info.create = [](obs_data_t *, obs_source_t *) -> void * {
		++creations;
		return new std::atomic_bool(false);
	};
	info.update = [](void *ctx, obs_data_t *data) {
		*static_cast<std::atomic_bool *>(ctx) = obs_data_get_bool(data, "warm");
		++updates;
	};
	info.destroy = [](void *ctx) {
		delete static_cast<std::atomic_bool *>(ctx);
		++destructions;
	};
	info.get_width = [](void *) {
		return 1280u;
	};
	info.get_height = [](void *) {
		return 720u;
	};
	info.video_render = Experiment::draw;
	obs_register_source(&info);
}

void Experiment::action(int button)
{
	switch (lesson) {
	case 1:
		lesson01(button);
		break;
	case 2:
		lesson02(button);
		break;
	case 3:
		lesson03(button);
		break;
	case 4:
		lesson04(button);
		break;
	case 5:
		lesson05(button);
		break;
	case 6:
		lesson06(button);
		break;
	case 7:
		lesson07(button);
		break;
	case 8:
		lesson08(button);
		break;
	case 9:
		lesson09(button);
		break;
	case 10:
		lesson10(button);
		break;
	case 11:
		lesson11(button);
		break;
	case 12:
		lesson12(button);
		break;
	case 13:
		lesson13(button);
		break;
	case 14:
		lesson14(button);
		break;
	case 15:
		lesson15(button);
		break;
	case 16:
		lesson16(button);
		break;
	case 17:
		lesson17(button);
		break;
	case 18:
		lesson18(button);
		break;
	case 19:
		lesson19(button);
		break;
	case 20:
		lesson20(button);
		break;
	case 21:
		lesson21(button);
		break;
	case 22:
		lesson22(button);
		break;
	case 23:
		lesson23(button);
		break;
	}
}

void Experiment::outputs()
{
	now = os_gettime_ns();
	if (record) {
		auto &r = *record;
		if (r.started && !r.notified) {
			r.notified = true;
			log(lesson == 22 ? "Live · 离线模拟" : "Recording · 编码已启动");
		}
		if (r.requested || (r.stopAt && now >= r.stopAt)) {
			r.stop();
		}
		stats = QString("%1 · %2 帧 · %3 KiB · %4 s")
		                .arg(r.stopping     ? "Stopping"
		                     : lesson == 22 ? "离线编码"
		                                    : "录制中")
		                .arg(obs_output_get_total_frames(r.handle))
		                .arg(obs_output_get_total_bytes(r.handle) / 1024)
		                .arg((now - r.since) / 1e9, 0, 'f', 1);
		int code = r.stopped.load();
		if (code != INT_MIN) {
			auto target = r.target;
			record.reset();
			stats = "Stopped";
			if (code) {
				fail(QString("录制停止，OBS 错误 %1").arg(code));
			} else if (lesson == 22) {
				log("Stopped · 模拟结束");
			} else {
				log(QString("保存 %1 · %2 KiB")
				            .arg(QFileInfo(target).fileName())
				            .arg(QFileInfo(target).size() / 1024));
				emit owner.saved(target);
			}
		}
	}
	if (cache) {
		if (cache->stopped.load() != INT_MIN) {
			if (cache->stopped.load()) {
				fail("回放缓存停止 · OBS " + QString::number(cache->stopped.load()));
			}
			cache.reset();
			waiting = false;
			return;
		}
		stats = QString("缓存约 %1 s").arg(std::min(5.0, (now - cache->since) / 1e9), 0, 'f', 1);
		if (waiting) {
			stats += " · 封装中";
			if (cache->saved.exchange(false)) {
				waiting = false;
				const auto path = clips.filePath(QString("take-%1.mp4").arg(++sequence));
				require(QFile::rename(clips.filePath("snapshot.mp4"), path), "回放快照不可用");
				if (take && !draining) {
					play(path);
				}
				take = false;
			} else if (now > deadline) {
				waiting = false;
				take = false;
				fail("等待回放超时，请还原实验");
				cache->stop();
			}
		}
		if (item) {
			auto state = obs_source_media_get_state(player);
			stats += QString(" · 回放 %1 ms").arg(obs_source_media_get_time(player));
			if (state == OBS_MEDIA_STATE_ERROR || now - playStart > 10000 * ms) {
				fail("回放解码失败或超时");
				back();
			} else if (ended || state == OBS_MEDIA_STATE_ENDED || state == OBS_MEDIA_STATE_STOPPED) {
				log(ended ? "media_ended" : "播放器已停止");
				back();
			}
		}
		if (cache->requested || (draining && !waiting)) {
			cache->stop();
		}
	}
}

// 原始输入与节目预览分开取图。所有实验共用同一条音频时间线。
void Experiment::frame(const QImage &input, QByteArray &pcm)
{
	auto cam = capture(input, number);
	if (lesson == 20 && record) {
		cam = capture({}, (now >= record->since ? now - record->since : 0) * fps / 1000000000);
	}
	if (lesson == 6) {
		pixels(cam);
	} else if (lesson == 7) {
		submit(cam);
	} else if (lesson == 12) {
		buffer(cam);
	} else if (lesson == 13) {
		delayed(cam);
	} else {
		sendImage(camera, other ? cam.flipped(Qt::Horizontal) : cam, now);
	}
	if (lesson == 16 && extra) {
		sendImage(extra, cam.flipped(Qt::Horizontal), now);
	}
	if (lesson == 1 || lesson == 14 || lesson == 15) {
		scoreboard();
	}
	if (lesson == 2 || lesson == 5) {
		stats = QString("回调累计 · create %1   update %2   destroy %3   render %4")
		                .arg(creations.load())
		                .arg(updates.load())
		                .arg(destructions.load())
		                .arg(draws.load());
	}
	if (lesson == 20 && !record) {
		encoderInfo();
	}
	QByteArray bytes(sampleRate / fps * sizeof(float), 0);
	auto count = std::min(bytes.size(), pcm.size());
	if (count) {
		memcpy(bytes.data(), pcm.constData(), count);
		pcm.remove(0, count);
	}
	auto *samples = reinterpret_cast<const float *>(bytes.constData());
	for (int i = 0; i < sampleRate / fps; i++) {
		heldPeak = std::max(heldPeak, int(std::abs(samples[i]) * 1000));
	}
	if (lesson == 11) {
		jitter(bytes);
	} else {
		submitAudio(bytes, now);
	}
	QString displayStats = stats;
	if (lesson == 8 || lesson == 10 || lesson == 11 || lesson == 17) {
		displayStats += QString("  ·  MIC %1 %  /  PGM %2 %").arg(heldPeak / 10).arg(mixed.load() / 10);
	}
	if (number % 2 == 0) {
		QMutexLocker lock(&mutex);
		emit owner.display(cam, program, displayStats, heldPeak, mixed.exchange(0));
		heldPeak = 0;
	}
	previous = now;
	number++;
}
Engine::Engine(QString dir) : folder(dir) {}
Engine::~Engine() = default;
void Engine::start()
{
	auto *timer = new QChronoTimer(std::chrono::nanoseconds(1000000000 / fps), this);
	timer->setTimerType(Qt::PreciseTimer);
	connect(timer, &QChronoTimer::timeout, this, &Engine::tick);
	timer->start();
}
void Engine::selectLesson(int id, int value)
{
	if (closing) {
		return;
	}
	pending = id;
	initial = value;
	if (lab) {
		lab->drain();
	}
}
void Engine::run(int id, int button, int value)
{
	if (!lab || lab->draining || id != lab->lesson) {
		return;
	}
	try {
		lab->value = value;
		lab->action(button);
	} catch (const std::exception &e) {
		lab->fail(QString::fromUtf8(e.what()));
	}
}
void Engine::camera(QImage frame)
{
	image = std::move(frame);
	received = image.isNull() ? 0 : os_gettime_ns();
}
void Engine::audio(QByteArray pcm)
{
	if (pcm.isNull()) {
		microphone.clear();
	} else {
		microphone.append(pcm);
		microphone = microphone.right(48000 / 5 * sizeof(float));
	}
}
void Engine::shutdown()
{
	closing = true;
	pending = 0;
	if (lab) {
		lab->drain();
	}
}
void Engine::tick()
{
	try {
		if (lab) {
			lab->outputs();
			if (lab->finished()) {
				lab.reset();
				emit message("回调已注销 · 源与场景已释放");
				if (!pending) {
					microphone.clear();
					emit display({}, {}, "已释放", 0, 0);
				}
			}
		}
		if (!lab) {
			if (closing) {
				thread()->quit();
				return;
			}
			if (!pending) {
				return;
			}
			int id = std::exchange(pending, 0);
			lab = std::make_unique<Experiment>(*this, id, initial, folder);
			lab->setup();
			lab->now = os_gettime_ns();
			lab->previous = lab->now;
			emit ready(id);
		}
		if (lab->lesson == 9) {
			lab->timeInfo(received);
		}
		// 停止请求后不再重复执行可能失败的课程处理，封装停止前继续供帧。
		if (lab->draining) {
			sendImage(lab->camera, capture({}, lab->number++), lab->now);
			lab->submitAudio(QByteArray(sampleRate / fps * sizeof(float), 0), lab->now);
			return;
		}
		lab->frame(image, microphone);
	} catch (const std::exception &e) {
		if (lab) {
			lab->fail(QString::fromUtf8(e.what()));
			lab->drain();
		} else {
			qCritical() << "ERROR" << e.what();
			emit message(QString("ERROR · %1").arg(e.what()));
		}
	}
}
} // namespace lab
