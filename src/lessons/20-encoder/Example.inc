// 20  码率、分辨率和帧率
// 每次录制重播同一段程序绘制的球场素材。录两次不同设置，到录像目录比较 MP4 大小与细节。
// 按钮编号　0 切换 720/360p　1 切换 30/15fps　2 录同一素材 5 秒
// 拖动滑块时 button 为 -1，value 表示码率 kbps。
void lesson20(int button)
{
	if (record) {
		log("正在编码，下一次录制才会使用新参数");
		return;
	}
	if (button == 0) {
		small = !small;
	}
	if (button == 1) {
		half = !half;
	}
	if (button == 2) {
		beginRecording(5);
	}
}
void encoderInfo()
{
	stats = QString("下一次 · %1 kbps · %2p · %3 fps").arg(value).arg(small ? 360 : 720).arg(half ? 15 : 30);
}
