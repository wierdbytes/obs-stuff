#include "stats.hpp"

#include <algorithm>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace {

// The file `name` in the first entry of `dir` that `matches`, or an empty path.
template<typename Match> fs::path findIn(const fs::path &dir, const char *name, Match matches)
{
	std::error_code ec;
	for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
		if (matches(it->path()))
			return it->path() / name;
	}
	return {};
}

} // namespace

Sampler::Sampler(fs::path root_) : root(std::move(root_)) {}

Sample Sampler::sample(Clock::time_point now)
{
	Sample out;
	sampleCpu(out);
	sampleGpu(out, now);
	return out;
}

void Sampler::sampleCpu(Sample &out)
{
	// user nice system idle iowait irq softirq steal. The guest fields after
	// them are already part of user and nice.
	std::ifstream stat(root / "proc/stat");
	std::string label;
	std::uint64_t fields[8] = {};
	stat >> label;
	for (auto &field : fields)
		stat >> field;

	if (stat && label == "cpu") {
		CpuTimes cur{0, fields[3] + fields[4]};
		for (auto field : fields)
			cur.total += field;
		if (lastCpu && cur.total > lastCpu->total) {
			const double total = double(cur.total - lastCpu->total);
			// iowait may go backwards.
			const double idle = double(cur.idle) - double(lastCpu->idle);
			out.cpuPercent = std::clamp(100.0 * (1.0 - idle / total), 0.0, 100.0);
		}
		lastCpu = cur;
	}

	// hwmon numbers change when a driver reloads, so look again after a failure.
	if (cpuTempFile.empty()) {
		cpuTempFile = findIn(root / "sys/class/hwmon", "temp1_input", [](const fs::path &dir) {
			std::string name;
			std::ifstream(dir / "name") >> name;
			return name == "macsmc_soc_die";
		});
	}
	double millidegrees;
	if (std::ifstream(cpuTempFile) >> millidegrees)
		out.cpuCelsius = millidegrees / 1000.0;
	else
		cpuTempFile.clear();
}

void Sampler::sampleGpu(Sample &out, Clock::time_point now)
{
	if (gpuStatsFile.empty()) {
		gpuStatsFile = findIn(root / "sys/class/drm", "device/agx_stats", [](const fs::path &dir) {
			std::error_code ec;
			return fs::exists(dir / "device/agx_stats", ec);
		});
	}

	std::ifstream stats(gpuStatsFile);
	if (!stats) {
		gpuStatsFile.clear();
		lastGpu.reset();
		return;
	}

	// "key value" lines; a value the driver does not have is a word.
	std::optional<std::uint64_t> busyNs, tempRaw, tempScale;
	std::string key, value;
	while (stats >> key >> value) {
		auto *field = key == "busy_ns"             ? &busyNs
			      : key == "temperature_raw"   ? &tempRaw
			      : key == "temperature_scale" ? &tempScale
							   : nullptr;
		if (field && value.find_first_not_of("0123456789") == std::string::npos)
			*field = std::stoull(value);
	}

	if (busyNs) {
		if (lastGpu && *busyNs >= lastGpu->busyNs && now > lastGpu->at) {
			const std::chrono::duration<double, std::nano> elapsed = now - lastGpu->at;
			out.gpuPercent = std::min(100.0 * double(*busyNs - lastGpu->busyNs) / elapsed.count(), 100.0);
		}
		lastGpu = GpuBusy{*busyNs, now};
	}

	// The firmware sums `scale` readings in 1/64 degree (m1n1: StatsMsg_Temp).
	if (tempRaw && tempScale && *tempRaw > 0 && *tempScale > 0)
		out.gpuCelsius = double(*tempRaw) / double(*tempScale) / 64.0;
}
