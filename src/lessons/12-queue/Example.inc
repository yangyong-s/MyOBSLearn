// 12  缓冲越大越好吗？
// 模拟每秒停取半秒。比较容量 1 和 12 时的延迟、积压与丢弃数。
// 按钮编号　0 模拟卡顿　1 正常消费
// 拖动滑块时 button 为 -1，value 表示容量（帧）。
void lesson12(int button)
{
	if (button >= 0) {
		mode = button == 0;
	}
}
void buffer(const QImage &input)
{
	queue.push_back(input);
	while (int(queue.size()) > value) {
		queue.pop_front();
		++skipped;
	}
	if (!mode || number % fps >= fps / 2) {
		sendImage(camera, queue.front(), now);
		queue.pop_front();
	}
	stats = QString("教学队列 %1 / %2 帧 · 主动丢弃 %3 帧 · OBS 丢弃 %4 帧")
	                .arg(queue.size())
	                .arg(value)
	                .arg(skipped)
	                .arg(cameraDiscards.load() - originalDiscards);
}
