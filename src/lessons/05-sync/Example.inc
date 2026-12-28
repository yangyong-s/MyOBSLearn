// 05  同步绘制与异步送帧
// 来回切换，观察同步源的绘制计数和相机帧号。
// 按钮编号　0 同步绘制　1 异步相机
void lesson05(int button)
{
	if (button == 0) {
		addExtra("lab_draw");
		obs_sceneitem_set_visible(base, false);
	} else {
		hideExtra();
		obs_sceneitem_set_visible(base, true);
	}
}
// video_render 在 OBS 图形线程运行，只读原子状态。
static void draw(void *context, gs_effect_t *)
{
	float wave = 0.35f + 0.25f * std::sin(++draws * 0.045);
	bool warm = static_cast<std::atomic_bool *>(context)->load();
	vec4 color{};
	vec4_set(&color, warm ? 0.9f : 0.035f, wave, warm ? 0.12f : 0.75f, 1);
	auto *effect = obs_get_base_effect(OBS_EFFECT_SOLID);
	gs_effect_set_vec4(gs_effect_get_param_by_name(effect, "color"), &color);
	while (gs_effect_loop(effect, "Solid")) {
		gs_draw_sprite(nullptr, 0, width, height);
	}
}
