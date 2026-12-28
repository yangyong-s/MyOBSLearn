// 03  改变场景项的位置
// 拖动滑块，观察同一个输入如何同时出现在两个位置。旋转只改变副画面。
// 按钮编号　0 添加副画面　1 旋转 15°　2 移除副画面
// 拖动滑块时 button 为 -1，value 表示横向位置。
void lesson03(int button)
{
	if (button == 2) {
		hideExtra();
		return;
	}
	if (!sample) {
		sample = obs_scene_add(scene, camera);
	}
	require(sample, "添加画中画");
	vec2 size{}, position{};
	vec2_set(&size, 0.33f, 0.33f);
	vec2_set(&position, float(value), 290);
	obs_sceneitem_set_scale(sample, &size);
	obs_sceneitem_set_pos(sample, &position);
	if (button == 1) {
		obs_sceneitem_set_rot(sample, obs_sceneitem_get_rot(sample) + 15);
	}
}
