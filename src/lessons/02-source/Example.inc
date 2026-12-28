// 02  创建、更新和销毁源
// 创建会用动态色块盖住现场。更新颜色后看回调计数，销毁后看原画面恢复。
// 按钮编号　0 创建图形源　1 更新颜色　2 销毁源
void lesson02(int button)
{
	if (button == 0) {
		addExtra("lab_draw");
	}
	if (button == 1 && extra) {
		obs_data_set_bool(config, "warm", !obs_data_get_bool(config, "warm"));
		obs_source_update(extra, config);
	}
	if (button == 1 && !extra) {
		log("先创建图形源");
	}
	if (button == 2) {
		hideExtra();
	}
}
