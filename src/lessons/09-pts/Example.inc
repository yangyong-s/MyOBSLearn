// 09  一帧里的三种时间
// 对比左上角时间与下面的提交时间。冻结不影响送帧。
// 按钮编号　0 纳秒　1 微秒　2 毫秒　3 冻结读数
void lesson09(int button)
{
	mode = button;
}
void timeInfo(uint64_t received)
{
	if (mode == 3) {
		return;
	}
	uint64_t scale = mode == 0 ? 1 : mode == 1 ? 1000 : ms;
	stats = QString("Qt 到达 %1  ·  提交 PTS %2 %3  ·  Δ %4 ms")
	                .arg(received ? QString::number(received / scale) : "测试帧")
	                .arg(now / scale)
	                .arg(mode == 0   ? "ns"
	                     : mode == 1 ? "µs"
	                                 : "ms")
	                .arg((now - previous) / 1e6, 0, 'f', 1);
}
