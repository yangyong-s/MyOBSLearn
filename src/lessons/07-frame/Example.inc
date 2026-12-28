// 07  送出一帧视频
// 暂停后左边继续变化。每点一次单帧，右边只更新一次。
// 按钮编号　0 暂停送帧　1 单帧　2 连续送帧
void lesson07(int button)
{
	paused = button != 2;
	single = button == 1;
}
void submit(const QImage &input)
{
	if (paused && !single) {
		return;
	}
	QImage rgba = input.convertToFormat(QImage::Format_RGBA8888);
	obs_source_frame frame{};
	frame.data[0] = rgba.bits();
	frame.linesize[0] = uint32_t(rgba.bytesPerLine());
	frame.width = rgba.width();
	frame.height = rgba.height();
	frame.format = VIDEO_FORMAT_RGBA;
	frame.full_range = true;
	frame.timestamp = now;
	obs_source_output_video(camera, &frame);
	stats = QString("已送出第 %1 帧 · %2").arg(number).arg(paused ? "暂停" : "连续");
	single = false;
}
