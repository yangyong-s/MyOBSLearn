// 16  谁盖住了谁？
// 画中画采用水平翻转的同一画面。置底后小窗被铺满画布的现场遮住。
// 按钮编号　0 画中画　1 置底　2 置顶　3 隐藏　4 显示
// 拖动滑块时 button 为 -1，value 表示小窗比例 %。
void lesson16(int button)
{
	if (!sample) {
		addExtra("lab_video");
	}
	vec2 pos{}, scale{};
	vec2_set(&pos, width * (1 - value / 100.f) - 32, 38);
	vec2_set(&scale, value / 100.f, value / 100.f);
	obs_sceneitem_set_pos(sample, &pos);
	obs_sceneitem_set_scale(sample, &scale);
	if (button == 1) {
		obs_sceneitem_set_order(sample, OBS_ORDER_MOVE_BOTTOM);
	}
	if (button == 0 || button == 2) {
		obs_sceneitem_set_order(sample, OBS_ORDER_MOVE_TOP);
	}
	if (button == 3 || button == 4 || button == 0) {
		obs_sceneitem_set_visible(sample, button != 3);
	}
}
