// 04  弱引用还能找到源吗？
// 依次持有、移出、提升。然后释放并再次提升。两次结果记录在日志中。
// 按钮编号　0 持有强引用　1 移出场景　2 释放强引用　3 尝试提升
void lesson04(int button)
{
	if (button == 0) {
		addExtra("lab_draw");
		weak = obs_source_get_weak_source(extra);
	}
	if (button == 1 && sample) {
		obs_sceneitem_remove(sample);
		sample = nullptr;
	}
	if (button == 2) {
		extra = nullptr;
	}
	OBSSourceAutoRelease test = weak ? obs_weak_source_get_source(weak) : nullptr;
	stats = test ? "提升成功 · 仍有强引用" : "提升失败 · 源已释放或未创建";
	log(stats);
}
