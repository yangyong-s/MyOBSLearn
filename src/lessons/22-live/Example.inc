// 22  直播状态机 · 离线模拟
// 点连接，等真实编码开始后观察输出统计。点失败或停止，等待本地编码收尾。
// 按钮编号　0 模拟连接　1 模拟失败　2 停止
void lesson22(int button)
{
	if (button == 0 && !record) {
		log("Starting · 仅本地编码");
		auto sink = std::make_unique<Sink>();
		sink->open(false, clips.filePath(QString("local-%1.mp4").arg(++sequence)), obs_get_video());
		record = std::move(sink);
	}
	if (button == 1) {
		log("Failed · 模拟网络中断，无真实连接");
	}
	if (button > 0 && record) {
		log("Stopping · 收尾");
		record->stop();
	}
}
