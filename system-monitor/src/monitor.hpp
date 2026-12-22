#pragma once

#include "stats.hpp"

#include <QObject>
#include <QThread>

#include <deque>
#include <optional>

struct Meter {
	std::optional<double> percent;
	std::optional<double> celsius;
	std::deque<double> history; // percent, one per sample, oldest first
};

// Samples once a second for as long as it exists. The dock and the status bar
// share one.
class Monitor : public QObject {
	Q_OBJECT

public:
	Monitor();
	~Monitor() override;

	Meter cpu;
	Meter gpu;

signals:
	void updated();
	void sampled(const Sample &sample); // from the sampling thread

private:
	void add(const Sample &sample);

	QThread thread;
};
