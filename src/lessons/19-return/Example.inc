// 19  旧回放结束时怎样安全返回？
// 开启缓存后等 6 秒。播放中再点重新回放，观察新的 UUID。也可以等待自然结束。
// 按钮编号　0 开启缓存　1 重新回放　2 手动返回
void lesson19(int button)
{
	lesson18(button);
}
void play(const QString &path)
{
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, "local_file", path.toUtf8());
	obs_data_set_bool(settings, "is_local_file", true);
	obs_data_set_bool(settings, "looping", false);
	player = obs_source_create_private("ffmpeg_source", "Replay", settings);
	require(player, "打开回放文件");
	endSignal.Connect(
	        obs_source_get_signal_handler(player), "media_ended",
	        [](void *ctx, calldata_t *) { static_cast<Experiment *>(ctx)->ended = true; }, this);
	obs_source_set_audio_mixers(player, 1);
	item = obs_scene_add(scene, player);
	require(item, "回放加入场景");
	obs_source_set_audio_mixers(audio, 2);
	playStart = now;
	log("回放开始 · UUID " + QString::fromUtf8(obs_source_get_uuid(player)));
}
