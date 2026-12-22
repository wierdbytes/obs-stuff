#pragma once

#include "monitor.hpp"

#include <QWidget>

#include <memory>

// CPU above GPU, each a line of numbers over a graph that fills the space.
class DockView : public QWidget {
	Q_OBJECT

public:
	explicit DockView(std::shared_ptr<Monitor> monitor);

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	std::shared_ptr<Monitor> monitor;
};

// One meter on one line: name, small graph, numbers.
class StatusView : public QWidget {
	Q_OBJECT

public:
	StatusView(std::shared_ptr<Monitor> monitor, const QString &name, const Meter &meter);

	QSize sizeHint() const override;

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	std::shared_ptr<Monitor> monitor;
	QString name;
	const Meter &meter; // in monitor
};
