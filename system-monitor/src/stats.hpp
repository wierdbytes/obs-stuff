#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>

struct Sample {
	std::optional<double> cpuPercent;
	std::optional<double> cpuCelsius;
	std::optional<double> gpuPercent;
	std::optional<double> gpuCelsius;
};

// Reads the CPU and GPU numbers of an Apple Silicon machine from /proc and
// /sys. Loads are averages since the previous call, so the first has none.
class Sampler {
public:
	using Clock = std::chrono::steady_clock;

	explicit Sampler(std::filesystem::path root = "/");

	Sample sample(Clock::time_point now = Clock::now());

private:
	struct CpuTimes {
		std::uint64_t total;
		std::uint64_t idle;
	};
	struct GpuBusy {
		std::uint64_t busyNs;
		Clock::time_point at;
	};

	void sampleCpu(Sample &out);
	void sampleGpu(Sample &out, Clock::time_point now);

	std::filesystem::path root;
	std::filesystem::path cpuTempFile;
	std::filesystem::path gpuStatsFile;
	std::optional<CpuTimes> lastCpu;
	std::optional<GpuBusy> lastGpu;
};
