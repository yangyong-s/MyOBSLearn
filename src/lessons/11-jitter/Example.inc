// 11  音频包为什么会迟到？
// 打开麦克风后注入抖动。看实际交付间隔怎样偏离 33.3 ms。
// 按钮编号　0 注入抖动　1 恢复正常
// 拖动滑块时 button 为 -1，value 表示最大等待 ms。
void lesson11(int button)
{
	if (button >= 0) {
		mode = button == 0;
	}
}
void jitter(QByteArray bytes)
{
	packets.emplace_back(now, bytes);
	int count = 0;
	while (!packets.empty()) {
		auto &front = packets.front();
		uint64_t wait = mode ? ((front.first / ms) % 4) * value * ms / 3 : 0;
		if (now - front.first < wait) {
			break;
		}
		submitAudio(front.second, front.first);
		stats = QString("相邻交付 %1 ms · 实际等待 %2 ms · 本轮 %3 包")
		                .arg(lastDelivery ? (now - lastDelivery) / 1e6 : 0, 0, 'f', 1)
		                .arg((now - front.first) / 1e6, 0, 'f', 1)
		                .arg(++count);
		lastDelivery = now;
		packets.pop_front();
	}
}
