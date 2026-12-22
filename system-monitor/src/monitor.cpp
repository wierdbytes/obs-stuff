#include "monitor.hpp"

#include <QTimer>

#include <chrono>

using namespace std::chrono_literals;

static constexpr std::size_t maxHistory = 2000; // columns on a very wide dock

static void addTo(Meter &meter, std::optional<double> percent, std::optional<double> celsius)
{
	meter.percent = percent;
	meter.celsius = celsius;
	if (percent)
		meter.history.push_back(*percent);
	if (meter.history.size() > maxHistory)
		meter.history.pop_front();
}

Monitor::Monitor()
{
	connect(this, &Monitor::sampled, this, &Monitor::add);

	// The SMC can take several milliseconds to answer: keep that off the UI thread.
	auto *timer = new QTimer;
	timer->setInterval(1s);
	timer->moveToThread(&thread);
	connect(&thread, &QThread::started, timer, qOverload<>(&QTimer::start));
	connect(&thread, &QThread::finished, timer, &QObject::deleteLater);
	connect(timer, &QTimer::timeout, timer, [this, sampler = Sampler()]() mutable { emit sampled(sampler.sample()); });
	thread.setObjectName("system-monitor");
	thread.start(QThread::LowPriority);
}

Monitor::~Monitor()
{
	thread.quit();
	thread.wait();
}

void Monitor::add(const Sample &sample)
{
	addTo(cpu, sample.cpuPercent, sample.cpuCelsius);
	addTo(gpu, sample.gpuPercent, sample.gpuCelsius);
	emit updated();
}
