// 23  资源释放与重新初始化
// 先打开摄像头再停止。观察预览清空与释放日志。重新初始化后可以再次开启设备。
// 按钮编号　0 停止并释放　1 重新初始化
void lesson23(int button)
{
	if (button == 0) {
		log("停止采集 → 解除订阅 → 释放场景");
		drain();
	}
}
// 媒体线程等到输出完全停止后才析构实验，重新初始化走 Engine::selectLesson。
bool finished() const
{
	return draining && !cache && !record;
}
