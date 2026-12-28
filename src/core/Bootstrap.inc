constexpr int width = 1280;
constexpr int height = 720;
constexpr int sampleRate = 48000;
constexpr int fps = 30;

void require(bool ok, const char *step)
{
	if (!ok) {
		qCritical() << "ERROR" << step;
		throw std::runtime_error(step);
	}
}

// 先看左侧 CAM。真实设备经 Qt 送来像素，测试模式在这里画球场，两条路径都已是原始图像。
// 这里没有压缩包需要解码。要看回放解码，请跳到第 19 节的 ffmpeg_source。
QImage capture(QImage image, int64_t number)
{
	const bool simulated = image.isNull();
	if (simulated) {
		image = QImage(width, height, QImage::Format_RGBA8888);
		image.fill(QColor("#10263a"));
	} else {
		// 按比例放大到能盖住整块画布，再居中裁掉多余部分。例如 4:3 画面会裁上下，球仍然是圆的。
		image = image.scaled(width, height, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
		image = image.copy((image.width() - width) / 2, (image.height() - height) / 2, width, height);
	}
	QPainter pen(&image);
	pen.scale(2, 2);
	pen.setRenderHint(QPainter::Antialiasing);
	if (simulated) {
		pen.setPen(QPen(QColor("#32546b"), 2));
		pen.drawRect(28, 24, 584, 312);
		pen.drawLine(320, 24, 320, 336);
		pen.drawEllipse(QPoint(320, 180), 61, 61);
		for (int x : {28, 526}) {
			pen.drawRect(x, 97, 86, 166);
		}
		const double t = number / double(fps);
		pen.setPen(Qt::NoPen);
		pen.setBrush(QColor("#ffe08b"));
		pen.drawEllipse(QPointF(320 + 258 * std::sin(t), 180 + 108 * std::sin(1.7 * t)), 13, 13);
	}
	pen.fillRect(40, 36, 207, 40, QColor(6, 17, 30, 215));
	pen.setPen(QColor("#6ff1c2"));
	pen.setFont(QFont("Menlo", 16, QFont::Bold));
	pen.drawText(52, 62, QString("CAM  %1 s").arg(number / double(fps), 7, 'f', 2));
	return image;
}

// 这两类输入都由 Qt 主动推送，OBS 保存帧副本。create 返回借用的 source，destroy 无需释放它。
static std::atomic_uint64_t cameraDiscards{0};
void registerInput(const char *id, uint32_t flags)
{
	obs_source_info info{};
	info.id = id;
	info.type = OBS_SOURCE_TYPE_INPUT;
	info.output_flags = flags;
	info.get_name = [](void *) {
		return "Lab Input";
	};
	info.create = [](obs_data_t *, obs_source_t *source) -> void * {
		// 这两个接口只能在 create 回调内设置。用静态计数器避免异步销毁访问旧实验。
		const char *name = obs_source_get_name(source);
		if (name && std::strcmp(name, "CAM") == 0) {
			constexpr uint64_t nsPerMs = 1000000;
			obs_source_set_async_buffering_config(source, 5 * nsPerMs, 16 * nsPerMs, 120 * nsPerMs,
			                                      150 * nsPerMs, 0);
			obs_source_set_async_video_discard_callback(
			        source, [](void *, uint64_t count) { cameraDiscards.fetch_add(count); }, nullptr);
		}
		return source;
	};
	info.destroy = [](void *) {
	};
	obs_register_source(&info);
}

void sendImage(obs_source_t *source, QImage image, uint64_t timestamp)
{
	// 统一通道顺序后再描述内存。linesize 表示走到下一行要跨过的字节数，可能包含对齐填充。
	// 1280×720 的 RGBA 图通常每行 5120 字节，整帧约 3.52 MiB。这里传给 OBS 的仍是像素。
	image = image.convertToFormat(QImage::Format_RGBA8888);
	obs_source_frame frame{};
	frame.data[0] = image.bits();
	frame.linesize[0] = uint32_t(image.bytesPerLine());
	frame.width = width;
	frame.height = height;
	frame.format = VIDEO_FORMAT_RGBA;
	// 异步视频源以纳秒标记采集时间。稍后交给音频源的也是同一个时间基准，不能拿帧序号填这里。
	frame.timestamp = timestamp;
	frame.full_range = true;
	obs_source_output_video(source, &frame);
}

bool bootObs()
{
	// OBS 网络模块可能在日志中包含地址。只在教学程序内记录操作名及错误码。
	base_set_log_handler(
	        [](int level, const char *format, va_list args, void *) {
		        if (level <= LOG_WARNING) {
			        const QString line = QString::vasprintf(format, args);
			        if (!line.contains("rtmp", Qt::CaseInsensitive) && !line.contains("://")) {
				        qWarning().noquote() << line;
			        }
		        }
	        },
	        nullptr);
	if (!obs_startup("en-US", nullptr, nullptr)) {
		qCritical("ERROR obs_startup");
		return false;
	}
	try {
		// 全局混音输出设为双声道。tick 提交的单声道 PCM 会由 OBS 转换到混音器的声道布局。
		obs_audio_info audio{};
		audio.samples_per_sec = sampleRate;
		audio.speakers = SPEAKERS_STEREO;
		require(obs_reset_audio(&audio), "obs_reset_audio");

		// 本例 将节目尺寸、帧率、色彩空间一次性交给 Metal 视频管线。
		obs_video_info video{};
		video.graphics_module = OBS_CONTENTS "/Frameworks/libobs-metal.dylib";
		video.base_width = video.output_width = width;
		video.base_height = video.output_height = height;
		video.fps_num = fps;
		video.fps_den = 1;
		// 注意三个位置的像素格式。输入图层用 RGBA 保留透明度，节目输出用 NV12 供编码，
		// 右侧预览再单独请求 RGBA。NV12 仍是原始像素，经过 x264 编码才成为 H.264 码流。
		video.output_format = VIDEO_FORMAT_NV12;
		video.colorspace = VIDEO_CS_709;
		video.range = VIDEO_RANGE_PARTIAL;
		video.gpu_conversion = true;
		const int result = obs_reset_video(&video);
		if (result != OBS_VIDEO_SUCCESS) {
			qCritical() << "ERROR obs_reset_video" << result;
			throw std::runtime_error("Metal");
		}
		// 仅加载本示例需要的三个模块，不初始化正式 Studio 的账户、设备或用户配置。
		for (const char *name : {"obs-outputs", "obs-x264", "obs-ffmpeg"}) {
			const QByteArray root = QByteArray(OBS_CONTENTS "/PlugIns/") + name + ".plugin/Contents/";
			obs_module_t *module = nullptr;
			require(obs_open_module(&module, root + "MacOS/" + name, root + "Resources") ==
			                        MODULE_SUCCESS &&
			                obs_init_module(module),
			        name);
		}
		// 插件提供后面创建对象时使用的类型 ID，例如 obs_x264、ffmpeg_source。
		// 下面再注册两种由本程序喂数据的输入类型。此时还没创建具体相机，实例在 Pipeline 中创建。
		obs_post_load_modules();
		registerInput("lab_video", OBS_SOURCE_ASYNC_VIDEO);
		registerInput("lab_audio", OBS_SOURCE_AUDIO);
		registerDrawing();
		return true;
	} catch (const std::exception &e) {
		qCritical() << "ERROR OBS initialization" << e.what();
		obs_shutdown();
		return false;
	}
}

void stopObs()
{
	// 最后一次 release 可能只把销毁工作排入 OBS 队列。等这些任务结束，才能安全卸载插件。
	obs_wait_for_destroy_queue();
	obs_shutdown();
}
