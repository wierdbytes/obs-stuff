#include "stats.hpp"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

#include <unistd.h>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

static int failures = 0;

static void check(const char *what, std::optional<double> got, std::optional<double> want)
{
	if (got.has_value() == want.has_value() && (!got || std::abs(*got - *want) < 0.01))
		return;
	const auto text = [](std::optional<double> v) { return v ? std::to_string(*v) : "none"; };
	std::cerr << "FAIL " << what << ": got " << text(got) << ", want " << text(want) << "\n";
	failures++;
}

static void write(const fs::path &path, const std::string &text)
{
	fs::create_directories(path.parent_path());
	std::ofstream(path) << text;
}

int main()
{
	const fs::path root = fs::temp_directory_path() / ("obs-system-monitor-test-" + std::to_string(getpid()));
	const fs::path stat = root / "proc/stat";
	const fs::path agx = root / "sys/class/drm/card0/device/agx_stats";
	const fs::path hwmon = root / "sys/class/hwmon";
	const Sampler::Clock::time_point start{};

	{
		Sampler sampler(root);
		const Sample s = sampler.sample(start);
		check("no files: cpu load", s.cpuPercent, {});
		check("no files: cpu temp", s.cpuCelsius, {});
		check("no files: gpu load", s.gpuPercent, {});
		check("no files: gpu temp", s.gpuCelsius, {});
	}

	write(hwmon / "hwmon0/name", "nvme\n");
	write(hwmon / "hwmon0/temp1_input", "41850\n");
	write(hwmon / "hwmon1/name", "macsmc_soc_die\n");
	write(hwmon / "hwmon1/temp1_input", "53405\n");
	write(root / "sys/class/drm/card1/device/uevent", "");
	write(stat, "cpu  100 0 100 700 100 0 0 0 50 0\ncpu0 1 1 1 1 1 1 1 1 0 0\n");
	write(agx, "busy_ns 1000000000\njobs 5\ntemperature_raw 10916\ntemperature_scale 4\n");

	Sampler sampler(root);
	Sample s = sampler.sample(start);
	check("first: cpu load", s.cpuPercent, {});
	check("first: cpu temp", s.cpuCelsius, 53.405);
	check("first: gpu load", s.gpuPercent, {});
	check("first: gpu temp", s.gpuCelsius, 42.640625);

	// 100 ticks, 60 of them idle or iowait; guest time is not counted twice.
	// The GPU was busy for 0.5 s of 2 s.
	write(stat, "cpu  130 0 110 750 110 0 0 0 80 0\n");
	write(agx, "busy_ns 1500000000\ntemperature_raw 2761\ntemperature_scale 1\n");
	s = sampler.sample(start + 2s);
	check("second: cpu load", s.cpuPercent, 40.0);
	check("second: gpu load", s.gpuPercent, 25.0);
	check("second: gpu temp", s.gpuCelsius, 43.140625);

	// The firmware's window can be a little longer than ours.
	write(agx, "busy_ns 2600000000\ntemperature_raw unsupported\ntemperature_scale 0\n");
	s = sampler.sample(start + 3s);
	check("over 100%: gpu load", s.gpuPercent, 100.0);
	check("unsupported: gpu temp", s.gpuCelsius, {});

	// The counter restarts with the driver.
	write(agx, "busy_ns 100\n");
	s = sampler.sample(start + 4s);
	check("reset: gpu load", s.gpuPercent, {});
	write(agx, "busy_ns 100000100\n");
	s = sampler.sample(start + 5s);
	check("after reset: gpu load", s.gpuPercent, 10.0);

	// A driver reload renumbers hwmon.
	fs::remove_all(hwmon / "hwmon1");
	check("sensor gone: cpu temp", sampler.sample(start + 6s).cpuCelsius, {});
	write(hwmon / "hwmon7/name", "macsmc_soc_die\n");
	write(hwmon / "hwmon7/temp1_input", "60000\n");
	check("sensor back: cpu temp", sampler.sample(start + 7s).cpuCelsius, 60.0);

	fs::remove_all(root);
	if (failures)
		return EXIT_FAILURE;
	std::cout << "ok\n";
}
