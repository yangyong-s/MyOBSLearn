// 15  给球场加比分牌
// 点加分，拖动透明度。左侧原图不会被改写。
// 按钮编号　0 显示比分　1 主队 +1　2 隐藏比分
// 拖动滑块时 button 为 -1，value 表示不透明度 %。
void lesson15(int button)
{
	overlay = button != 2;
	if (button == 1) {
		++score;
	}
	caption = "HOME";
}
void scoreboard()
{
	obs_sceneitem_set_visible(layer, overlay);
	if (!overlay) {
		return;
	}
	QImage card(width, height, QImage::Format_RGBA8888);
	card.fill(Qt::transparent);
	QPainter paint(&card);
	paint.setOpacity(lesson == 15 ? value / 100.0 : 1);
	paint.fillRect(68, 550, 660, 98, QColor("#061a28"));
	paint.fillRect(68, 550, 12, 98, QColor("#48edbc"));
	paint.setPen(Qt::white);
	paint.setFont(QFont("Menlo", 32, QFont::Bold));
	paint.drawText(110, 615, lesson == 14 ? caption : QString("%1   %2 : 0   AWAY").arg(caption).arg(score));
	paint.end();
	sendImage(badge, card, now);
}
