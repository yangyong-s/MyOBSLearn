// 08  声音一包有多久？
// 开启麦克风说话。切换提交采样率，观察每包的帧数和波形。
// 按钮编号　0 48 kHz　1 24 kHz　2 16 kHz
void lesson08(int button)
{
	rate = 48000 / (button + 1);
}
void submitAudio(QByteArray bytes, uint64_t pts)
{
	auto *samples = reinterpret_cast<float *>(bytes.data());
	int stride = 48000 / rate;
	for (int i = 0; i < rate / fps; i++) {
		float sum = 0;
		for (int j = 0; j < stride; j++) {
			sum += samples[i * stride + j];
		}
		samples[i] = sum / stride;
	}
	obs_source_audio packet{};
	packet.format = AUDIO_FORMAT_FLOAT_PLANAR;
	packet.speakers = SPEAKERS_MONO;
	packet.samples_per_sec = rate;
	packet.frames = rate / fps;
	packet.timestamp = pts;
	packet.data[0] = reinterpret_cast<uint8_t *>(samples);
	obs_source_output_audio(audio, &packet);
	if (lesson == 8) {
		stats = QString("%1 Hz · %2 帧 / 包 · %3 ms")
		                .arg(rate)
		                .arg(packet.frames)
		                .arg(1000.0 * packet.frames / rate, 0, 'f', 2);
	}
}
