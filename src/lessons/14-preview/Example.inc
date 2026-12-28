// 14  原始输入与节目画面
// 观察右边多出的角标。即使没录制，OBS 也在合成右侧画面。
// 按钮编号　0 加节目角标　1 只看现场
void lesson14(int button)
{
	overlay = button == 0;
	caption = "PGM · LIVE";
	obs_sceneitem_set_visible(layer, overlay);
}
