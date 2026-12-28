// 10  拍手声与画面对齐了吗？
// 打开摄像头和麦克风，调整偏移后等一秒再录制并拍手。用「回看文件」检查。波形展示实际输入和节目峰值。
// 按钮编号　0 晚 200 ms　1 对齐设置　2 录制 5 秒　3 停止录制
// 拖动滑块时 button 为 -1，value 表示声音偏移 ms。
void lesson10(int button)
{
	if (button == 0) {
		value = 200;
	}
	if (button == 1) {
		value = 0;
	}
	if (button < 2) {
		obs_source_set_sync_offset(audio, int64_t(value) * 1000000);
		stats = QString("设置 %1 ms · OBS 读回 %2 ns").arg(value).arg(obs_source_get_sync_offset(audio));
	}
	if (button == 2) {
		beginRecording(5);
	}
	if (button == 3 && record) {
		record->stop();
	}
}
