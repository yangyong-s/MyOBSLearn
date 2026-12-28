// 18  回看刚才的进球
// 先开启缓存，等待约 6 秒再点回放。右侧会跳回过去，左侧继续向前。
// 按钮编号　0 开启缓存　1 回放最近 5 秒　2 回到现场
void lesson18(int button)
{
	if (button == 0) {
		startCache();
		return;
	}
	if (button == 2) {
		back();
		return;
	}
	if (!cache || !cache->started || now < cache->since + 2000 * ms) {
		log("先开启缓存并等待至少 2 秒，建议 6 秒");
		return;
	}
	if (waiting) {
		return;
	}
	back();
	cache->saved = false;
	require(proc_handler_call(obs_output_get_proc_handler(cache->handle), "save", nullptr), "请求快照");
	waiting = take = true;
	deadline = now + 8000 * ms;
	log("等待 saved 信号");
}
void startCache()
{
	if (cache) {
		return;
	}
	if (!view) {
		view = obs_view_create();
		require(view, "创建独立视图");
		obs_view_set_source(view, 0, camera);
		clean = obs_view_add(view);
	}
	require(clean, "独立视图输出");
	auto sink = std::make_unique<Sink>();
	sink->open(true, clips.path(), clean);
	cache = std::move(sink);
}
