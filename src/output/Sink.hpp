struct Sink {
	OBSEncoderAutoRelease video;
	OBSEncoderAutoRelease audio;
	OBSOutputAutoRelease handle;
	QString target;
	std::atomic_bool started{false};
	std::atomic_bool saved{false};
	std::atomic_int stopped{INT_MIN};
	bool notified = false;
	bool stopping = false;
	bool requested = false;
	uint64_t since = os_gettime_ns();
	uint64_t stopAt = 0;
	// 成员按声明的逆序析构。先断开信号，再销毁回调访问的原子变量和输出对象。
	OBSSignal onStart, onStop, onSaved;

	void stop()
	{
		requested = true;
		if (!stopping && obs_output_active(handle)) {
			stopping = true;
			obs_output_stop(handle);
		}
	}

	// 这里把输入、编码器、输出连起来，之后由 OBS 持续取数据。
	// frames 是借用的视频输出接口，代表一条连续的视频流。它的提供者要比这个 Sink 活得更久。
	void open(bool cache, const QString &path, video_t *frames, int bitrate = 1800, int divisor = 1,
	          bool small = false)
	{
		const char *name = cache ? "replay_buffer" : "mp4_output";
		target = path;
		OBSDataAutoRelease cfg = obs_data_create();
		obs_data_set_int(cfg, "bitrate", bitrate);
		// 目标关键帧间隔为 1 秒。回放要从可独立解码的关键帧起播，所以保存长度未必正好 5 秒。
		obs_data_set_int(cfg, "keyint_sec", 1);
		obs_data_set_string(cfg, "preset", "ultrafast");
		obs_data_set_string(cfg, "tune", "zerolatency");
		video = obs_video_encoder_create("obs_x264", name, cfg, nullptr);
		OBSDataAutoRelease sound = obs_data_create();
		obs_data_set_int(sound, "bitrate", 128);
		// 第四个参数按编号选混音轨。缓存取轨 1 的现场声，录制取轨 0 的节目声。
		// 对照 setup 里的位掩码看，轨 0 对应数值 1，轨 1 对应数值 2。
		audio = obs_audio_encoder_create("ffmpeg_aac", name, sound, cache ? 1 : 0, nullptr);
		require(video && audio, "obs_x264 / ffmpeg_aac");
		obs_encoder_set_video(video, frames);
		if (small) {
			obs_encoder_set_scaled_size(video, 640, 360);
		}
		require(obs_encoder_set_frame_rate_divisor(video, divisor), "设置帧率失败");
		obs_encoder_set_audio(audio, obs_get_audio());

		OBSDataAutoRelease settings = obs_data_create();
		if (cache) {
			// replay_buffer 持续保留近期编码包。请求 save 时，封装助手才把选中的包写成 snapshot.mp4。
			// 缓存已经编码过，单独导出这个片段时无需再走一遍视频编码。
			obs_data_set_string(settings, "directory", path.toUtf8());
			obs_data_set_string(settings, "format", "snapshot");
			obs_data_set_string(settings, "extension", "mp4");
			obs_data_set_int(settings, "max_time_sec", 5);
			obs_data_set_int(settings, "max_size_mb", 0);
		} else {
			obs_data_set_string(settings, "path", path.toUtf8());
		}
		handle = obs_output_create(name, name, settings, nullptr);
		require(handle, name);
		obs_output_set_video_encoder(handle, video);
		obs_output_set_audio_encoder(handle, audio, 0);
		// 信号可能来自 OBS 工作线程。这里只记录状态，让 Qt 媒体线程统一更新按钮并释放资源。
		auto *signalsHandler = obs_output_get_signal_handler(handle);
		onStart.Connect(
		        signalsHandler, "start", [](void *p, calldata_t *) { static_cast<Sink *>(p)->started = true; },
		        this);
		onStop.Connect(
		        signalsHandler, "stop",
		        [](void *p, calldata_t *data) {
			        static_cast<Sink *>(p)->stopped = int(calldata_int(data, "code"));
		        },
		        this);
		if (cache) {
			onSaved.Connect(
			        signalsHandler, "saved",
			        [](void *p, calldata_t *) { static_cast<Sink *>(p)->saved = true; }, this);
		}
		// 先接信号再启动，避免漏掉快速返回的通知。启动请求成功后，还要等 start 信号确认真正开始。
		require(obs_output_start(handle), name);
		qInfo() << "Output requested" << name;
	}
};
