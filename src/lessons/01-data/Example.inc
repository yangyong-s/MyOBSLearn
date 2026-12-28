// 01  配置如何传给源？
// 点创建，再拖动比分。画面上的数字来自 obs_data_get_int。点读取可在日志里看到完整 JSON。
// 按钮编号　0 创建配置　1 修改比分　2 读取 JSON
// 拖动滑块时 button 为 -1，value 表示主队比分。
void lesson01(int button)
{
	if (button == 0 || !overlay) {
		config = obs_data_create();
		obs_data_set_string(config, "team", "HOME");
	}
	if (button != 2) {
		obs_data_set_int(config, "goals", value);
	}
	score = int(obs_data_get_int(config, "goals"));
	caption = QString::fromUtf8(obs_data_get_string(config, "team"));
	overlay = true;
	log(QString::fromUtf8(obs_data_get_json(config)));
}
