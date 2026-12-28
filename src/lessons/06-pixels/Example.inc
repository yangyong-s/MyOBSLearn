// 06  拆开一帧像素
// 选择 NV12 或 I420 比较平面步长。Y、U、V 按钮把对应分量放大为灰度图。
// 按钮编号　0 RGBA　1 NV12　2 I420　3 查看 Y　4 查看 U　5 查看 V
void lesson06(int button)
{
	mode = button;
}
// 转换后直接提交 YUV，灰度观察模式单独抽取平面。
void pixels(QImage input)
{
	if (!mode) {
		sendImage(camera, input, now);
		stats = "RGBA · 5120 B / 行";
		return;
	}
	input = input.convertToFormat(QImage::Format_RGBA8888);
	bool nv = mode == 1;
	converter = sws_getCachedContext(converter, width, height, AV_PIX_FMT_RGBA, width, height,
	                                 nv ? AV_PIX_FMT_NV12 : AV_PIX_FMT_YUV420P, SWS_BILINEAR, nullptr, nullptr,
	                                 nullptr);
	require(converter, "初始化 YUV 转换");
	QByteArray storage(width * height * 3 / 2 + 64, 0);
	auto *y = reinterpret_cast<uint8_t *>(storage.data());
	auto *u = y + width * height;
	uint8_t *planes[] = {y, u, nv ? nullptr : u + width * height / 4, nullptr};
	int strides[] = {width, nv ? width : width / 2, nv ? 0 : width / 2, 0};
	const uint8_t *src[] = {input.constBits()};
	int pitch[] = {int(input.bytesPerLine())};
	require(sws_scale(converter, src, pitch, 0, height, planes, strides) == height, "转换像素失败");
	if (mode >= 3) {
		int i = mode - 3;
		QImage gray(planes[i], strides[i], i ? height / 2 : height, strides[i], QImage::Format_Grayscale8);
		sendImage(camera, gray.scaled(width, height), now);
		stats = QString("分量 %1 · %2 × %3").arg(QString("YUV").at(i)).arg(gray.width()).arg(gray.height());
		return;
	}
	obs_source_frame frame{};
	frame.width = width;
	frame.height = height;
	frame.timestamp = now;
	frame.format = nv ? VIDEO_FORMAT_NV12 : VIDEO_FORMAT_I420;
	for (int i = 0; i < 3; i++) {
		frame.data[i] = planes[i];
		frame.linesize[i] = strides[i];
	}
	video_format_get_parameters(VIDEO_CS_601, VIDEO_RANGE_PARTIAL, frame.color_matrix, frame.color_range_min,
	                            frame.color_range_max);
	obs_source_output_video(camera, &frame);
	stats = nv ? "NV12 · 步长 1280 / 1280" : "I420 · 步长 1280 / 640 / 640";
}
