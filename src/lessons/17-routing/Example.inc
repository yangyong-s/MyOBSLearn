// 17  切镜时声音跟着谁？
// 打开麦克风，开启跟随，再切到没有麦克风的模拟 B。比较输入和节目电平。
// 按钮编号　0 静音 / 恢复　1 切换 A/B　2 切换跟随
// 拖动滑块时 button 为 -1，value 表示麦克风增益 %。
void lesson17(int button)
{
	if (button == 0) {
		muted = !muted;
	}
	if (button == 1) {
		other = !other;
	}
	if (button == 2) {
		follow = !follow;
	}
	obs_source_set_muted(audio, muted);
	obs_source_set_volume(audio, value / 100.f);
	obs_source_set_audio_mixers(audio, follow && other ? 2 : 3);
	stats = QString("机位 %1 · 跟随 %2 · %3 · mixers=%4")
	                .arg(other ? "B" : "A")
	                .arg(follow ? "开" : "关")
	                .arg(muted ? "已静音" : "正常")
	                .arg(obs_source_get_audio_mixers(audio));
}
