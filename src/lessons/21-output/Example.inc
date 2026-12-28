// 21  从编码器写到 MP4
// 开始后观察帧数和字节数。点停止，等文件写完再点回看文件。
// 按钮编号　0 开始录制　1 停止录制
void lesson21(int button)
{
	if (button == 0) {
		beginRecording(0);
	}
	if (button == 1 && record) {
		record->stop();
	}
}
void beginRecording(int seconds)
{
	if (record) {
		return;
	}
	require(QDir().mkpath(folder), "无法创建录像目录");
	QString name = QString("L%1-%2").arg(lesson).arg(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz"));
	if (lesson == 20) {
		name += QString("-%1k-%2p-%3fps").arg(value).arg(small ? 360 : 720).arg(half ? 15 : 30);
	}
	const QString path = QDir(folder).filePath(name + ".mp4");
	require(!QFile::exists(path), "文件已存在");
	auto sink = std::make_unique<Sink>();
	sink->open(false, path, obs_get_video(), lesson == 20 ? value : 1800, half ? 2 : 1, small);
	if (seconds) {
		sink->stopAt = os_gettime_ns() + seconds * 1000 * ms;
	}
	record = std::move(sink);
	log("启动请求已提交 · " + name);
}
