// 13  两台相机能同时看见进球吗？
// 同一输入模拟两个机位。左侧是现在，右侧送出较早的帧。
// 按钮编号　0 延迟 400 ms　1 对齐机位
// 拖动滑块时 button 为 -1，value 表示延迟帧数。
void lesson13(int button)
{
	if (button == 0) {
		value = 12;
	}
	if (button == 1) {
		value = 0;
	}
}
void delayed(const QImage &input)
{
	queue.push_back(input);
	while (int(queue.size()) > value + 1) {
		queue.pop_front();
	}
	sendImage(camera, queue.front(), now);
	stats = QString("模拟 B · 落后 %1 帧 ≈ %2 ms")
	                .arg(queue.size() - 1)
	                .arg((queue.size() - 1) * 1000.0 / fps, 0, 'f', 0);
}
