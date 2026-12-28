#include "Window.hpp"
#include "Engine.hpp"
#include "Catalog.hpp"
#include "Devices.hpp"
#include <XButton.h>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QSettings>
#include <QSlider>
#include <QSyntaxHighlighter>
#include <QTabWidget>
#include <QThread>
#include <QTimer>
#include <QTime>
#include <QUrl>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QProcess>

class Highlight final : public QSyntaxHighlighter {
public:
	using QSyntaxHighlighter::QSyntaxHighlighter;
	void highlightBlock(const QString &line) override
	{
		static const QRegularExpression match(
		        R"rx(//.*|"[^"]*"|\b(?:obs_\w+|gs_\w+|if|else|return|void|auto|bool|int|const|static|for|while|true|false)\b)rx");
		auto hits = match.globalMatch(line);
		while (hits.hasNext()) {
			auto token = hits.next();
			QString word = token.captured();
			setFormat(int(token.capturedStart()), int(token.capturedLength()),
			          QColor(word.startsWith("//")  ? "#86a8af"
			                 : word.startsWith('"') ? "#ffcb80"
			                 : word.contains('_')   ? "#60e4ca"
			                                        : "#9baeff"));
		}
	}
};

class Scope final : public QWidget {
	QList<QPoint> levels;

public:
	Scope() { setFixedHeight(48); }
	void clear()
	{
		levels.clear();
		update();
	}
	void append(int a, int b)
	{
		levels.append({a, b});
		if (levels.size() > 120) {
			levels.removeFirst();
		}
		update();
	}
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.fillRect(rect(), QColor("#0c141d"));
		for (int i = 0; i < 2; i++) {
			int y = 12 + i * 24;
			p.setPen(QColor(i ? "#ffd486" : "#62e2bd"));
			p.drawText(8, y + 4, i ? "PGM" : "MIC");
			for (int n = 0; n < levels.size(); n++) {
				int h = std::min(11, int(11 * std::sqrt((i ? levels[n].y() : levels[n].x()) / 1000.0)));
				int x = width() - 5 - (int(levels.size()) - n) * (width() - 52) / 120;
				p.drawLine(x, y - h, x, y + h);
			}
		}
	}
};
namespace lab {
using xbotgo::XButton;
using xbotgo::ButtonColor;
class Window final : public QWidget {
	Q_OBJECT
	QString folder, lastFile;
	bool demo = false, quitting = false, finished = false;
	int id = 0;
	QSettings progress;
	QThread media;
	Devices devices;
	QListWidget *list = new QListWidget;
	QLineEdit *search = new QLineEdit;
	QLabel *title = new QLabel, *hint = new QLabel, *stats = new QLabel, *status = new QLabel,
	       *valueText = new QLabel, *counter = new QLabel;
	QLabel *cam = new QLabel, *pgm = new QLabel, *theory = new QLabel;
	QSlider *slider = new QSlider(Qt::Horizontal);
	QTabWidget *tabs = new QTabWidget;
	QPlainTextEdit *code = new QPlainTextEdit, *logs = new QPlainTextEdit;
	QComboBox *files = new QComboBox;
	Scope *scope = new Scope;
	QWidget *controls = new QWidget;
	QHBoxLayout *actions = new QHBoxLayout;
	QList<XButton *> buttons;
	XButton *cameraButton, *micButton, *done;
	int seen = 0;
	bool hasProgram = false;
	static XButton *button(QString text, bool main = false)
	{
		auto *b = new XButton(text, main ? ButtonColor::Blue : ButtonColor::Gray);
		b->setMinimumWidth(92);
		b->setFixedHeight(34);
		return b;
	}
	void report(QString text)
	{
		status->setText(text.left(90));
		status->setToolTip(text);
		logs->appendPlainText(QTime::currentTime().toString("hh:mm:ss.zzz") + "   " + text);
	}
	void reveal(QString file)
	{
		if (!QFileInfo::exists(file) || !QProcess::startDetached("/usr/bin/open", {"-R", file})) {
			qCritical() << "ERROR reveal" << file;
			report("无法定位文件 · " + file);
		}
	}
	void open(QString file)
	{
		if (!QFileInfo::exists(file) || !QDesktopServices::openUrl(QUrl::fromLocalFile(file))) {
			qCritical() << "ERROR open" << file;
			report("无法打开 · " + file);
		}
	}
	void updateMarks()
	{
		int count = 0;
		for (int i = 1; i <= 23; i++) {
			bool checked = !demo && progress.value(QString::number(i)).toBool();
			count += checked;
			list->item(i - 1)->setText(QString("%1  %2%3")
			                                   .arg(i, 2, 10, QChar('0'))
			                                   .arg(checked ? "✓ " : "")
			                                   .arg(lessons[i - 1].title));
			if (i == id) {
				done->setButtonText(checked ? "已学完 · 撤销" : "标记学完");
			}
		}
		counter->setText(QString("已完成    %1  /  23").arg(count));
	}
	void source()
	{
		QFile file(":/" + files->currentText());
		if (!file.open(QIODevice::ReadOnly)) {
			qCritical() << "ERROR resource" << file.fileName();
			report("代码资源不可用");
			return;
		}
		code->setPlainText(QString::fromUtf8(file.readAll()));
	}
	void load(int row)
	{
		if (row < 0) {
			return;
		}
		id = row + 1;
		if (!demo) {
			progress.setValue("current", id);
		}
		const auto &lesson = lessons[row];
		const QStringList groups = {"基础对象",   "音视频输入", "音画同步与缓冲",
		                            "预览与合成", "导播与回放", "编码与输出"};
		title->setText(QString("%1   /   %2")
		                       .arg(groups[id <= 4    ? 0
		                                   : id <= 8  ? 1
		                                   : id <= 13 ? 2
		                                   : id <= 16 ? 3
		                                   : id <= 19 ? 4
		                                              : 5],
		                            lesson.title));
		hint->setText(lesson.how);
		theory->setText(lesson.why + "\n\n项目对照　plugins/xbotgo/" + lesson.where + "\n\n" + lesson.how);
		controls->setEnabled(false);
		scope->clear();
		cam->clear();
		pgm->clear();
		scope->setVisible((id >= 8 && id <= 11) || id == 17);
		for (auto *b : buttons) {
			actions->removeWidget(b);
			b->hide();
			b->deleteLater();
		}
		buttons.clear();
		int index = 0;
		for (const auto &name : lesson.buttons.split('|')) {
			auto *b = button(name, index == 0);
			actions->insertWidget(index, b);
			buttons.append(b);
			connect(b, &XButton::clicked, this, [this, index, name] {
				report("执行 · " + name);
				if (demo) {
					qInfo() << "CLICK" << id << index;
				}
				if (id == 23) {
					if (index == 1) {
						load(22);
						return;
					}
					devices.camera(false);
					devices.microphone(false);
				}
				if (id == 10 && index < 2) {
					QSignalBlocker guard(slider);
					slider->setValue(index ? 0 : 200);
					labelValue();
				}
				if (id == 13 && index < 2) {
					QSignalBlocker guard(slider);
					slider->setValue(index ? 0 : 12);
					labelValue();
				}
				emit run(id, index, slider->value());
			});
			++index;
		}
		auto range = lesson.range.split(',');
		bool adjustable = range.size() == 4;
		slider->setVisible(adjustable);
		valueText->setVisible(adjustable);
		{
			QSignalBlocker guard(slider);
			slider->setRange(range.value(1).toInt(), range.value(2).toInt());
			slider->setValue(range.value(3).toInt());
			labelValue();
		}
		{
			QSignalBlocker guard(files);
			files->clear();
			files->addItems({lesson.path, "core/Engine.cpp", "core/Bootstrap.inc", "output/Sink.hpp",
			                 "capture/Devices.cpp"});
		}
		source();
		updateMarks();
		stats->clear();
		report("正在准备 · " + lesson.title);
		emit choose(id, slider->value());
	}
	void labelValue()
	{
		valueText->setText(lessons[id - 1].range.section(',', 0, 0) + "   " + QString::number(slider->value()));
		valueText->setMinimumWidth(170);
	}
	void closeEvent(QCloseEvent *event) override
	{
		if (finished) {
			return;
		}
		event->ignore();
		if (quitting) {
			return;
		}
		quitting = true;
		setEnabled(false);
		devices.camera(false);
		devices.microphone(false);
		report("正在关闭媒体输出…");
		emit stop();
	}

signals:
	void choose(int id, int value);
	void run(int id, int button, int value);
	void stop();

public:
	Window(QString path, bool test) : folder(path), demo(test)
	{
		setWindowTitle("OBS Learning Lab   /   XBotGo");
		resize(1290, 842);
		setMinimumSize(1040, 700);
		setStyleSheet(R"(
			QWidget {color:#e8eef6;font:14px "PingFang SC";background:#111a25;}
			QLabel {background:transparent;}
			QListWidget,QLineEdit,QPlainTextEdit,QComboBox{background:#0c141e;border:1px solid #293848;border-radius:8px;padding:6px;}
			QListWidget::item{padding:8px 3px;color:#b9c9d9;border-radius:5px;}
			QListWidget::item:selected{background:#1d4749;color:#92f5d9;}
			QListWidget::item:hover{background:#23384a;}
			QPushButton{background:#28384b;border-radius:6px;padding:0 12px;}
			QPushButton[buttonColor=blue]{background:#14756e;}
			QPushButton:hover{background:#396079;}
			QPushButton:checked{background:#087766;}
			QPushButton:disabled{background:#192535;color:#8995a1;}
			QTabWidget::pane{border:0;}
			QTabBar::tab{padding:8px 16px;color:#90a5bc;}
			QTabBar::tab:selected{border-bottom:2px solid #68e7c4;color:#82f2d3;}
			QPlainTextEdit{font:14px "Menlo";color:#c7d6e8;}
			QSlider::groove:horizontal{height:5px;background:#365165;border-radius:2px;}
			QSlider::sub-page:horizontal{background:#4fd1b3;}
			QSlider::handle:horizontal{width:15px;margin:-5px 0;background:#86f1d6;border-radius:7px;}
		)");
		auto *root = new QHBoxLayout(this);
		root->setContentsMargins(18, 16, 18, 16);
		root->setSpacing(20);
		auto *side = new QVBoxLayout;
		auto *logo = new QLabel("◈   OBS Learning Lab");
		logo->setStyleSheet("font: bold 20px 'Helvetica Neue'; color:#67e6c3;padding:6px;");
		side->addWidget(logo);
		search->setPlaceholderText("搜索课程、函数或文件");
		search->setClearButtonEnabled(true);
		side->addWidget(search);
		list->setFixedWidth(255);
		list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		for (auto &lesson : lessons) {
			list->addItem(lesson.title);
		}
		side->addWidget(list, 1);
		side->addWidget(counter);
		root->addLayout(side);
		auto *main = new QVBoxLayout;
		main->setSpacing(10);
		root->addLayout(main, 1);
		auto *top = new QHBoxLayout;
		title->setStyleSheet("font-size:19px;font-weight:600;");
		top->addWidget(title, 1);
		cameraButton = button("打开摄像头");
		micButton = button("打开麦克风");
		for (auto *b : {cameraButton, micButton}) {
			top->addWidget(b);
			b->setCheckable(true);
			connect(b, &XButton::clicked, this, [this, b](bool enabled) {
				b->setEnabled(false);
				if (b == cameraButton) {
					devices.camera(enabled);
				} else {
					devices.microphone(enabled);
				}
			});
		}
		main->addLayout(top);
		hint->setWordWrap(true);
		hint->setStyleSheet("color:#aec3d6;");
		main->addWidget(hint);
		auto *monitors = new QHBoxLayout;
		for (auto *panel : {cam, pgm}) {
			auto *box = new QVBoxLayout;
			auto *name =
			        new QLabel(panel == cam ? "●   CAM     /     输入预览" : "●   PGM     /     OBS 合成");
			name->setStyleSheet(panel == cam ? "color:#65e1be; font:bold 13px;"
			                                 : "color:#ffca82; font:bold 13px;");
			box->addWidget(name);
			panel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
			panel->setMinimumHeight(146);
			panel->setAlignment(Qt::AlignCenter);
			panel->setStyleSheet("background:#060c12;border-radius:8px;");
			box->addWidget(panel, 1);
			monitors->addLayout(box, 1);
		}
		main->addLayout(monitors, 5);
		stats->setStyleSheet("color:#80dce2; font:13px Menlo;");
		main->addWidget(stats);
		main->addWidget(scope);
		auto *tools = new QVBoxLayout(controls);
		tools->setContentsMargins(0, 0, 0, 0);
		auto *row = new QHBoxLayout;
		row->addWidget(valueText);
		row->addWidget(slider, 1);
		tools->addLayout(row);
		actions->addStretch();
		auto *reset = button("还原实验");
		actions->addWidget(reset);
		tools->addLayout(actions);
		main->addWidget(controls);
		auto *reading = new QWidget;
		auto *readBox = new QVBoxLayout(reading);
		readBox->setContentsMargins(0, 6, 0, 0);
		auto *paths = new QHBoxLayout;
		auto *local = button("定位源码"), *repo = button("项目对照");
		paths->addWidget(files, 1);
		paths->addWidget(local);
		paths->addWidget(repo);
		readBox->addLayout(paths);
		code->setReadOnly(true);
		code->setTabStopDistance(32);
		new Highlight(code->document());
		readBox->addWidget(code);
		tabs->addTab(reading, "运行源码");
		theory->setAlignment(Qt::AlignTop);
		theory->setWordWrap(true);
		theory->setMargin(14);
		theory->setTextInteractionFlags(Qt::TextSelectableByMouse);
		auto *scroll = new QScrollArea;
		scroll->setWidget(theory);
		scroll->setWidgetResizable(true);
		tabs->addTab(scroll, "底层原理");
		logs->setReadOnly(true);
		logs->setMaximumBlockCount(400);
		tabs->addTab(logs, "运行日志");
		main->addWidget(tabs, 4);
		status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		status->setStyleSheet("color:#a1b7c9;");
		main->addWidget(status);
		auto *bottom = new QHBoxLayout;
		auto *prev = button("← 上一节"), *next = button("下一节 →"), *play = button("回看文件"),
		     *openFolder = button("录像目录");
		done = button("标记学完", true);
		bottom->addWidget(play);
		bottom->addWidget(openFolder);
		bottom->addStretch();
		bottom->addWidget(prev);
		bottom->addWidget(done);
		bottom->addWidget(next);
		main->addLayout(bottom);
		connect(local, &XButton::clicked, this,
		        [this] { reveal(QString(LAB_ROOT "/src/") + files->currentText()); });
		connect(repo, &XButton::clicked, this,
		        [this] { reveal(QString(REPO_ROOT "/plugins/xbotgo/") + lessons[id - 1].where); });
		connect(play, &XButton::clicked, this, [this] {
			if (lastFile.isEmpty()) {
				report("请先录制一个视频");
			} else {
				open(lastFile);
			}
		});
		connect(openFolder, &XButton::clicked, this, [this] {
			QDir().mkpath(folder);
			open(folder);
		});
		connect(reset, &XButton::clicked, this, [this] { load(id - 1); });
		connect(files, &QComboBox::currentIndexChanged, this, [this] { source(); });
		connect(slider, &QSlider::valueChanged, this, [this](int value) {
			labelValue();
			emit run(id, -1, value);
		});
		connect(list, &QListWidget::currentRowChanged, this, &Window::load);
		connect(done, &XButton::clicked, this, [this] {
			if (!demo) {
				QString key = QString::number(id);
				progress.setValue(key, !progress.value(key).toBool());
				updateMarks();
			}
		});
		connect(prev, &XButton::clicked, this, [this] {
			search->clear();
			list->setCurrentRow(std::max(0, id - 2));
		});
		connect(next, &XButton::clicked, this, [this] {
			search->clear();
			list->setCurrentRow(std::min(22, id));
		});
		connect(search, &QLineEdit::textChanged, this, [this](QString term) {
			for (int i = 0; i < 23; i++) {
				const auto &lesson = lessons[i];
				QFile file(":/" + lesson.path);
				QString text = lesson.title + lesson.where + lesson.how + lesson.why;
				if (file.open(QIODevice::ReadOnly)) {
					text += QString::fromUtf8(file.readAll());
				}
				list->item(i)->setHidden(!text.contains(term.trimmed(), Qt::CaseInsensitive));
			}
		});
		auto *worker = new Engine(folder);
		worker->moveToThread(&media);
		connect(&media, &QThread::started, worker, &Engine::start);
		connect(&media, &QThread::finished, worker, &QObject::deleteLater);
		connect(&media, &QThread::finished, this, [this] {
			finished = true;
			close();
		});
		connect(this, &Window::choose, worker, &Engine::selectLesson);
		connect(this, &Window::run, worker, &Engine::run);
		connect(this, &Window::stop, worker, &Engine::shutdown);
		connect(&devices, &Devices::video, worker, &Engine::camera);
		connect(&devices, &Devices::audio, worker, &Engine::audio);
		connect(&devices, &Devices::result, this, [this](bool cam, bool enabled, QString error) {
			auto *b = cam ? cameraButton : micButton;
			b->setChecked(enabled);
			b->setEnabled(true);
			QString name = cam ? "摄像头" : "麦克风";
			b->setButtonText((enabled ? "关闭" : "打开") + name);
			if (!error.isEmpty()) {
				qCritical() << "ERROR" << error;
			}
			report(error.isEmpty() ? name + (enabled ? "已请求采集" : "已关闭") : error);
		});
		connect(worker, &Engine::message, this, &Window::report);
		connect(worker, &Engine::ready, this, [this](int n) {
			if (id == n) {
				controls->setEnabled(true);
				++seen;
			}
		});
		connect(worker, &Engine::saved, this, [this](QString file) { lastFile = file; });
		connect(worker, &Engine::display, this, [this](QImage a, QImage b, QString text, int input, int output) {
			auto showFrame = [](QLabel *label, const QImage &frame) {
				if (frame.isNull()) {
					label->clear();
					return;
				}
				label->setPixmap(QPixmap::fromImage(frame).scaled(label->size(), Qt::KeepAspectRatio,
				                                                  Qt::SmoothTransformation));
			};
			showFrame(cam, a);
			showFrame(pgm, b);
			if (demo && !b.isNull() && b.pixelColor(80, 80).value() > 0) {
				hasProgram = true;
			}
			stats->setText(text.isEmpty() ? "1280 × 720    /    30 FPS    ·    RGBA → OBS → NV12" : text);
			scope->append(input, output);
		});
		media.start();
		list->setCurrentRow(demo ? 0 : std::clamp(progress.value("current", 1).toInt(), 1, 23) - 1);
		if (demo) {
			automate();
		}
	}
	void automate();
};

void Window::automate()
{
	int at = 700;
	for (int i = 1; i <= 23; i++) {
		QTimer::singleShot(at, Qt::PreciseTimer, this, [this, i] { list->setCurrentRow(i - 1); });
		at += 500;
		if (i == 3 || i == 12 || i == 20) {
			QTimer::singleShot(at - 100, Qt::PreciseTimer, this, [this, i] {
				slider->setValue(i == 3 ? 120 : i == 12 ? 8 : 950);
			});
		}
		if (i == 10 || i == 15 || i == 1 || i == 18) {
			QTimer::singleShot(at + (i == 18 ? 7100 : 396), Qt::PreciseTimer, this,
			                   [this, i] { grab().save(folder + QString("/screen%1.png").arg(i)); });
		}
		auto click = [&](int action, int wait) {
			QTimer::singleShot(at, Qt::PreciseTimer, this, [this, i, action] {
				if (id != i || !controls->isEnabled() || code->toPlainText().isEmpty() ||
				    !buttons.at(action)->isVisible()) {
					qCritical() << "ERROR test lesson" << i << action;
					return;
				}
				buttons.at(action)->click();
			});
			at += wait;
		};
		if (i == 10) {
			click(1, 200);
			click(0, 200);
			click(2, 5750);
			click(3, 200);
		} else if (i == 18 || i == 19) {
			click(0, 6000);
			click(1, i == 18 ? 6500 : 1600);
			if (i == 18) {
				click(2, 200);
			}
			if (i == 19) {
				click(1, 1400);
				click(2, 300);
			}
		} else if (i == 20) {
			click(2, 5700);
			click(0, 200);
			click(1, 200);
			QTimer::singleShot(at - 50, Qt::PreciseTimer, this, [this] { slider->setValue(450); });
			click(2, 5700);
		} else if (i == 21) {
			click(0, 2400);
			click(1, 600);
		} else if (i == 22) {
			click(0, 1300);
			click(1, 600);
			click(0, 1000);
			click(2, 600);
		} else {
			for (int j = 0; j < lessons[i - 1].buttons.count('|') + 1; j++) {
				click(j, 240);
			}
		}
	}
	QTimer::singleShot(at + 500, Qt::PreciseTimer, this, [this] {
		qInfo() << "TEST completed" << seen << "PGM" << hasProgram;
		close();
	});
}
QWidget *makeWindow(QString path, bool demo)
{
	return new Window(path, demo);
}
} // namespace lab
#include "Window.moc"
