#include "views.hpp"

#include <QPainter>

#include <algorithm>
#include <cmath>

namespace {

struct Gradient {
	QColor start, mid, end;

	QColor at(double t) const
	{
		t = std::clamp(t, 0.0, 1.0) * 2.0;
		const QColor &from = t < 1.0 ? start : mid;
		const QColor &to = t < 1.0 ? mid : end;
		const double k = t < 1.0 ? t : t - 1.0;
		return QColor::fromRgbF(float(std::lerp(from.redF(), to.redF(), k)),
					float(std::lerp(from.greenF(), to.greenF(), k)),
					float(std::lerp(from.blueF(), to.blueF(), k)));
	}
};

// cpu_* and temp_* of btop's Tokyo Night theme.
const Gradient loadColors{QColor(0x44, 0x9d, 0xab), QColor(0x7a, 0xa2, 0xf7), QColor(0xad, 0x8e, 0xe6)};
const Gradient tempColors{QColor(0x9e, 0xce, 0x6a), QColor(0xe0, 0xaf, 0x68), QColor(0xf7, 0x76, 0x8e)};

// The graph is a grid of dots, like btop's braille characters.
struct Dots {
	double pitch;
	double size;
};
constexpr Dots dockDots{4.0, 2.8};
constexpr Dots statusDots{2.5, 1.9};
constexpr int statusColumns = 30;

double loadWidth(const QFontMetricsF &metrics)
{
	return metrics.horizontalAdvance("100%");
}

double tempWidth(const QFontMetricsF &metrics)
{
	return metrics.horizontalAdvance("100°C");
}

void drawNumber(QPainter &painter, const QRectF &rect, std::optional<double> number, const char *unit, const Gradient &colors,
		const QPalette &palette)
{
	painter.setPen(number ? colors.at(*number / 100.0) : palette.color(QPalette::Disabled, QPalette::WindowText));
	painter.drawText(rect, Qt::AlignRight | Qt::AlignVCenter,
			 number ? QString::number(std::lround(*number)) + QString::fromUtf8(unit) : QStringLiteral("--"));
}

// Load and temperature at the right end of `line`, in columns of fixed width so
// that they do not move as they change. Returns where they start.
double drawNumbers(QPainter &painter, const QRectF &line, const Meter &meter, const QPalette &palette)
{
	const QFontMetricsF metrics(painter.font());
	const double tempLeft = line.right() - tempWidth(metrics);
	const double loadRight = tempLeft - metrics.horizontalAdvance(' ');
	const double loadLeft = loadRight - loadWidth(metrics);
	drawNumber(painter, QRectF(QPointF(tempLeft, line.top()), line.bottomRight()), meter.celsius, "°C", tempColors, palette);
	drawNumber(painter, QRectF(QPointF(loadLeft, line.top()), QPointF(loadRight, line.bottom())), meter.percent, "%",
		   loadColors, palette);
	return loadLeft;
}

// One column per sample, the newest at the right edge. The top dot of a column
// is as opaque as it is reached, so that small changes show in few rows.
void drawGraph(QPainter &painter, const QRectF &rect, const Dots &dots, const std::deque<double> &history, const QPalette &palette)
{
	const int columns = int(rect.width() / dots.pitch);
	const int rows = int(rect.height() / dots.pitch);
	if (columns < 1 || rows < 1)
		return;

	QColor empty = palette.color(QPalette::WindowText);
	empty.setAlphaF(0.2f);

	painter.setPen(Qt::NoPen);
	for (int age = 0; age < columns; age++) {
		// Even an idle column has its lowest dot; without a sample it is gray.
		const bool sampled = std::size_t(age) < history.size();
		const double level = sampled ? std::max(history[history.size() - 1 - age] / 100.0 * rows, 1.0) : 1.0;
		for (int row = 0; row < level; row++) {
			QColor color = sampled ? loadColors.at(rows > 1 ? double(row) / (rows - 1) : 0.0) : empty;
			if (level < row + 1)
				color.setAlphaF(float(level - row));
			painter.setBrush(color);
			painter.drawEllipse(QRectF(rect.right() - age * dots.pitch - dots.size,
						   rect.bottom() - row * dots.pitch - dots.size, dots.size, dots.size));
		}
	}
}

} // namespace

DockView::DockView(std::shared_ptr<Monitor> monitor_) : monitor(std::move(monitor_))
{
	connect(monitor.get(), &Monitor::updated, this, qOverload<>(&QWidget::update));
}

QSize DockView::sizeHint() const
{
	return {260, 180};
}

QSize DockView::minimumSizeHint() const
{
	return {150, 90};
}

void DockView::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	QFont bold = font();
	bold.setBold(true);
	painter.setFont(bold);
	const double lineHeight = QFontMetricsF(bold).height();

	constexpr double margin = 8.0;
	const QRectF area = QRectF(rect()).adjusted(margin, margin, -margin, -margin);
	const double height = (area.height() - margin) / 2.0;

	const auto draw = [&](double top, const QString &name, const Meter &meter) {
		const QRectF line(area.left(), top, area.width(), lineHeight);
		painter.setPen(palette().color(QPalette::WindowText));
		painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, name);
		drawNumbers(painter, line, meter, palette());
		drawGraph(painter, QRectF(area.left(), top, area.width(), height).adjusted(0, lineHeight + 4.0, 0, 0), dockDots,
			  meter.history, palette());
	};
	draw(area.top(), "CPU", monitor->cpu);
	draw(area.bottom() - height, "GPU", monitor->gpu);
}

StatusView::StatusView(std::shared_ptr<Monitor> monitor_, const QString &name_, const Meter &meter_)
	: monitor(std::move(monitor_)),
	  name(name_),
	  meter(meter_)
{
	// Taller than a line of text if the bar is: that is room for the graph.
	setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
	connect(monitor.get(), &Monitor::updated, this, qOverload<>(&QWidget::update));
}

QSize StatusView::sizeHint() const
{
	const QFontMetricsF metrics(font());
	const double width = metrics.horizontalAdvance(name) + metrics.horizontalAdvance(' ') * 2 + statusColumns * statusDots.pitch +
			     loadWidth(metrics) + metrics.horizontalAdvance(' ') + tempWidth(metrics);
	return {int(std::ceil(width)), int(std::ceil(metrics.height()))};
}

void StatusView::paintEvent(QPaintEvent *)
{
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing);
	const QFontMetricsF metrics(font());
	// On whole pixels, as Qt places the labels next to this.
	const int textHeight = int(std::ceil(metrics.height()));
	const QRectF line(0, (height() - textHeight) / 2, width(), textHeight);

	painter.setPen(palette().color(QPalette::WindowText));
	painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, name);
	drawNumbers(painter, line, meter, palette());

	// Stands on the baseline of the text and is as tall as the line allows.
	const double baseline = line.top() + metrics.ascent();
	const double left = metrics.horizontalAdvance(name) + metrics.horizontalAdvance(' ');
	drawGraph(painter, QRectF(left, 0, statusColumns * statusDots.pitch, baseline), statusDots, meter.history, palette());
}
