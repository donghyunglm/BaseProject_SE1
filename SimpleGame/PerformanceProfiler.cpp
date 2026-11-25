#include "stdafx.h"
#include "PerformanceProfiler.h"
#include <Windows.h>
#include <Psapi.h>
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <direct.h>
#include <iomanip>
#include <iostream>
#include <sstream>

#pragma comment(lib, "Psapi.lib")

namespace
{
	const double TARGET_FRAME_TIME_MS = 1000.0 / 60.0;
	const double DRAW_CALL_WARNING_THRESHOLD = 2000.0;
	const double DRAW_CALL_CRITICAL_THRESHOLD = 5000.0;
	const double GPU_WARNING_THRESHOLD_MS = 12.0;
	const double UPDATE_WARNING_THRESHOLD_MS = 4.0;
	const double RENDER_WARNING_THRESHOLD_MS = 10.0;

	const char* PERFORMANCE_STAGE_NAMES[PERFORMANCE_STAGE_COUNT] = {"update_total_ms",
	                                                                "enemy_ai_ms",
	                                                                "projectile_update_ms",
	                                                                "actor_sync_ms",
	                                                                "monitoring_snapshot_ms",
	                                                                "render_total_ms",
	                                                                "render_queue_build_ms",
	                                                                "terrain_render_ms",
	                                                                "environment_render_ms",
	                                                                "character_render_ms",
	                                                                "enemy_render_ms",
	                                                                "item_render_ms",
	                                                                "effect_render_ms",
	                                                                "ui_render_ms",
	                                                                "post_process_cpu_ms",
	                                                                "swap_wait_ms",
	                                                                "world_simulation_ms",
	                                                                "skeletal_mesh_render_ms",
	                                                                "font_render_ms",
	                                                                "map_render_ms"};

	const char* DRAW_CATEGORY_NAMES[DRAW_CATEGORY_COUNT] = {"uncategorized",
	                                                        "terrain",
	                                                        "environment",
	                                                        "character",
	                                                        "enemy",
	                                                        "item",
	                                                        "effect",
	                                                        "ui",
	                                                        "post_process"};

	struct NumericStatistics
	{
		double average = 0.0;
		double maximum = 0.0;
		double percentile50 = 0.0;
		double percentile95 = 0.0;
		double percentile99 = 0.0;
	};

	unsigned long long FileTimeToTicks(const FILETIME& fileTime)
	{
		ULARGE_INTEGER value;
		value.LowPart = fileTime.dwLowDateTime;
		value.HighPart = fileTime.dwHighDateTime;
		return value.QuadPart;
	}

	unsigned long long GetProcessCpuTicks()
	{
		FILETIME creationTime;
		FILETIME exitTime;
		FILETIME kernelTime;
		FILETIME userTime;

		if (!GetProcessTimes(GetCurrentProcess(), &creationTime, &exitTime, &kernelTime, &userTime))
		{
			return 0;
		}

		return FileTimeToTicks(kernelTime) + FileTimeToTicks(userTime);
	}

	double CalculatePercentile(const std::vector<double>& sortedValues, double percentile)
	{
		if (sortedValues.empty())
		{
			return 0.0;
		}

		double position = percentile * static_cast<double>(sortedValues.size() - 1);
		size_t lowerIndex = static_cast<size_t>(position);
		size_t upperIndex = (std::min)(lowerIndex + 1, sortedValues.size() - 1);
		double fraction = position - static_cast<double>(lowerIndex);
		return sortedValues[lowerIndex] * (1.0 - fraction) + sortedValues[upperIndex] * fraction;
	}

	NumericStatistics CalculateStatistics(const std::vector<double>& values)
	{
		NumericStatistics statistics;

		if (values.empty())
		{
			return statistics;
		}

		std::vector<double> sortedValues = values;
		std::sort(sortedValues.begin(), sortedValues.end());
		double total = 0.0;

		for (size_t index = 0; index < sortedValues.size(); ++index)
		{
			total += sortedValues[index];
		}

		statistics.average = total / static_cast<double>(sortedValues.size());
		statistics.maximum = sortedValues.back();
		statistics.percentile50 = CalculatePercentile(sortedValues, 0.50);
		statistics.percentile95 = CalculatePercentile(sortedValues, 0.95);
		statistics.percentile99 = CalculatePercentile(sortedValues, 0.99);
		return statistics;
	}

	std::string CreateSessionId()
	{
		time_t currentTime = time(NULL);
		tm localTime;
		localtime_s(&localTime, &currentTime);
		char buffer[32] = {0};
		strftime(buffer, sizeof(buffer), "%Y%m%d_%H%M%S", &localTime);
		return buffer;
	}

	std::string ToJsonArray(const std::vector<std::string>& values)
	{
		std::ostringstream json;
		json << "[";

		for (size_t index = 0; index < values.size(); ++index)
		{
			if (index > 0)
			{
				json << ",";
			}

			json << "\"" << values[index] << "\"";
		}

		json << "]";
		return json.str();
	}
} // namespace

PerformanceProfiler::PerformanceProfiler()
{
}

PerformanceProfiler::~PerformanceProfiler()
{
	Shutdown();
}

bool PerformanceProfiler::Initialize(const std::string& logDirectory, int windowWidth, int windowHeight)
{
	Shutdown();
	_mkdir("./Logs");

	if (_mkdir(logDirectory.c_str()) != 0 && errno != EEXIST)
	{
		std::cerr << "성능 로그 디렉터리를 만들지 못했습니다: " << logDirectory << std::endl;
		return false;
	}

	m_SessionId = CreateSessionId();
	m_LogPath = logDirectory + "/performance_" + m_SessionId + ".jsonl";
	m_Log.open(m_LogPath.c_str(), std::ios::out | std::ios::trunc);

	if (!m_Log)
	{
		std::cerr << "성능 로그 파일을 열지 못했습니다: " << m_LogPath << std::endl;
		return false;
	}

	m_WindowWidth = windowWidth;
	m_WindowHeight = windowHeight;
	m_FrameIndex = 0;
	m_IntervalIndex = 0;
	m_IntervalSamples.clear();
	m_SessionStartTime = std::chrono::steady_clock::now();
	m_IntervalStartTime = m_SessionStartTime;
	m_LastFrameTime = m_SessionStartTime;
	m_PreviousProcessCpuTicks = GetProcessCpuTicks();
	m_Initialized = true;
	WriteSessionStart();
	std::cout << "성능 프로파일 로그: " << m_LogPath << std::endl;
	return true;
}

void PerformanceProfiler::Shutdown()
{
	if (!m_Initialized)
	{
		return;
	}

	if (!m_IntervalSamples.empty())
	{
		WriteIntervalSummary();
	}

	WriteSessionEnd();
	m_Log.close();
	m_Initialized = false;
	std::cout << std::endl;
}

bool PerformanceProfiler::IsInitialized() const
{
	return m_Initialized;
}

void PerformanceProfiler::BeginFrame()
{
	for (int index = 0; index < PERFORMANCE_STAGE_COUNT; ++index)
	{
		m_CurrentStageMilliseconds[index] = 0.0;
	}
}

void PerformanceProfiler::SetResolution(int windowWidth, int windowHeight)
{
	m_WindowWidth = windowWidth;
	m_WindowHeight = windowHeight;
}

void PerformanceProfiler::AddStageDuration(PerformanceStage stage, double milliseconds)
{
	if (stage < PERFORMANCE_STAGE_UPDATE_TOTAL || stage >= PERFORMANCE_STAGE_COUNT)
	{
		return;
	}

	m_CurrentStageMilliseconds[stage] += milliseconds;
}

void PerformanceProfiler::SubmitFrame(const RendererProfileSnapshot& rendererSnapshot,
                                      const PerformanceFrameContext& context)
{
	if (!m_Initialized)
	{
		return;
	}

	std::chrono::steady_clock::time_point currentTime = std::chrono::steady_clock::now();
	++m_FrameIndex;

	FrameSample sample;
	sample.frameIndex = m_FrameIndex;
	sample.frameTimeMs = std::chrono::duration<double, std::milli>(currentTime - m_LastFrameTime).count();
	sample.renderer = rendererSnapshot;
	sample.context = context;

	for (int index = 0; index < PERFORMANCE_STAGE_COUNT; ++index)
	{
		sample.stageMilliseconds[index] = m_CurrentStageMilliseconds[index];
	}

	m_LastFrameTime = currentTime;
	m_IntervalSamples.push_back(sample);

	double intervalSeconds = std::chrono::duration<double>(currentTime - m_IntervalStartTime).count();

	if (intervalSeconds >= 1.0)
	{
		WriteIntervalSummary();
	}
}

void PerformanceProfiler::WriteSessionStart()
{
#ifdef _DEBUG
	const char* buildConfiguration = "debug";
#else
	const char* buildConfiguration = "release";
#endif

	m_Log << "{\"record_type\":\"performance_session_start\","
	      << "\"schema_version\":\"1.0\","
	      << "\"session_id\":\"" << m_SessionId << "\","
	      << "\"build_configuration\":\"" << buildConfiguration << "\","
	      << "\"resolution\":{\"width\":" << m_WindowWidth << ",\"height\":" << m_WindowHeight << "},"
	      << "\"target\":{\"fps\":60,\"frame_time_budget_ms\":" << std::fixed << std::setprecision(3)
	      << TARGET_FRAME_TIME_MS << ",\"draw_call_warning_threshold\":" << DRAW_CALL_WARNING_THRESHOLD
	      << "},"
	      << "\"collection\":{\"interval_seconds\":1.0,\"gpu_timer_query\":true,"
	      << "\"units_are_explicit\":true}}" << std::endl;
	m_Log.flush();
}

void PerformanceProfiler::WriteIntervalSummary()
{
	if (m_IntervalSamples.empty())
	{
		return;
	}

	std::chrono::steady_clock::time_point currentTime = std::chrono::steady_clock::now();
	double intervalSeconds = std::chrono::duration<double>(currentTime - m_IntervalStartTime).count();
	double sessionSeconds = std::chrono::duration<double>(currentTime - m_SessionStartTime).count();
	std::vector<double> frameTimes;
	std::vector<double> stageValues[PERFORMANCE_STAGE_COUNT];
	std::vector<double> gpuTimes;
	double totalDrawCalls = 0.0;
	double totalExternalDrawCalls = 0.0;
	double totalVertices = 0.0;
	double totalTriangles = 0.0;
	double maximumDrawCalls = 0.0;
	double categoryDrawCallTotals[DRAW_CATEGORY_COUNT] = {0.0};
	double totalSceneNodes = 0.0;
	double totalActors = 0.0;
	double totalActiveActors = 0.0;
	double totalRenderQueueActors = 0.0;
	double totalActorsOutsideView = 0.0;

	for (size_t sampleIndex = 0; sampleIndex < m_IntervalSamples.size(); ++sampleIndex)
	{
		const FrameSample& sample = m_IntervalSamples[sampleIndex];
		frameTimes.push_back(sample.frameTimeMs);

		for (int stageIndex = 0; stageIndex < PERFORMANCE_STAGE_COUNT; ++stageIndex)
		{
			stageValues[stageIndex].push_back(sample.stageMilliseconds[stageIndex]);
		}

		if (sample.renderer.gpuTimingAvailable)
		{
			gpuTimes.push_back(sample.renderer.gpuFrameTimeMs);
		}

		totalDrawCalls += sample.renderer.drawCalls;
		totalExternalDrawCalls += sample.renderer.externalDrawCalls;
		totalVertices += sample.renderer.vertices;
		totalTriangles += sample.renderer.triangles;
		maximumDrawCalls = (std::max)(maximumDrawCalls, static_cast<double>(sample.renderer.drawCalls));

		for (int categoryIndex = 0; categoryIndex < DRAW_CATEGORY_COUNT; ++categoryIndex)
		{
			categoryDrawCallTotals[categoryIndex] += sample.renderer.categoryDrawCalls[categoryIndex];
		}

		totalSceneNodes += static_cast<double>(sample.context.sceneNodesTotal);
		totalActors += static_cast<double>(sample.context.actorsTotal);
		totalActiveActors += static_cast<double>(sample.context.actorsActive);
		totalRenderQueueActors += static_cast<double>(sample.context.renderQueueActors);
		totalActorsOutsideView += static_cast<double>(sample.context.actorsOutsideView);
	}

	NumericStatistics frameStatistics = CalculateStatistics(frameTimes);
	NumericStatistics gpuStatistics = CalculateStatistics(gpuTimes);
	NumericStatistics stageStatistics[PERFORMANCE_STAGE_COUNT];

	for (int stageIndex = 0; stageIndex < PERFORMANCE_STAGE_COUNT; ++stageIndex)
	{
		stageStatistics[stageIndex] = CalculateStatistics(stageValues[stageIndex]);
	}

	double sampleCount = static_cast<double>(m_IntervalSamples.size());
	double averageDrawCalls = totalDrawCalls / sampleCount;
	double averageExternalDrawCalls = totalExternalDrawCalls / sampleCount;
	double averageVertices = totalVertices / sampleCount;
	double averageTriangles = totalTriangles / sampleCount;
	double averageActorsOutsideView = totalActorsOutsideView / sampleCount;
	double averageFps = intervalSeconds > 0.0 ? sampleCount / intervalSeconds : 0.0;

	unsigned long long currentCpuTicks = GetProcessCpuTicks();
	double processCpuSeconds = static_cast<double>(currentCpuTicks - m_PreviousProcessCpuTicks) / 10000000.0;
	double cpuPercentOneCore = intervalSeconds > 0.0 ? processCpuSeconds / intervalSeconds * 100.0 : 0.0;
	SYSTEM_INFO systemInfo;
	GetSystemInfo(&systemInfo);
	double processorCount = (std::max)(1.0, static_cast<double>(systemInfo.dwNumberOfProcessors));
	double cpuPercentTotalCapacity = cpuPercentOneCore / processorCount;

	PROCESS_MEMORY_COUNTERS_EX memoryCounters = {};
	memoryCounters.cb = sizeof(memoryCounters);
	GetProcessMemoryInfo(GetCurrentProcess(),
	                     reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memoryCounters),
	                     sizeof(memoryCounters));
	double workingSetMegabytes = static_cast<double>(memoryCounters.WorkingSetSize) / (1024.0 * 1024.0);
	double privateMemoryMegabytes = static_cast<double>(memoryCounters.PrivateUsage) / (1024.0 * 1024.0);

	std::vector<std::string> signals;
	std::vector<std::string> recommendations;

	if (frameStatistics.percentile95 > TARGET_FRAME_TIME_MS)
	{
		signals.push_back("frame_time_p95_over_budget");
	}
	if (averageDrawCalls > DRAW_CALL_WARNING_THRESHOLD)
	{
		signals.push_back("draw_calls_high");
		recommendations.push_back("batch_geometry_and_reuse_static_meshes");
		recommendations.push_back("merge_ellipse_triangles_into_single_draw");
		recommendations.push_back("cache_uniform_and_attribute_locations");
	}
	if (averageExternalDrawCalls > 300.0)
	{
		signals.push_back("external_text_draw_calls_high");
		recommendations.push_back("replace_glyph_display_lists_with_text_atlas_batching");
	}
	if (gpuStatistics.average > GPU_WARNING_THRESHOLD_MS)
	{
		signals.push_back("gpu_frame_time_high");
		recommendations.push_back("inspect_shader_cost_and_transparent_overdraw");
	}
	if (stageStatistics[PERFORMANCE_STAGE_UPDATE_TOTAL].average > UPDATE_WARNING_THRESHOLD_MS)
	{
		signals.push_back("cpu_update_time_high");
		recommendations.push_back("reduce_ai_and_world_update_frequency_by_distance");
	}
	if (stageStatistics[PERFORMANCE_STAGE_RENDER_TOTAL].average > RENDER_WARNING_THRESHOLD_MS)
	{
		signals.push_back("cpu_render_submission_time_high");
	}
	if (stageStatistics[PERFORMANCE_STAGE_SWAP_WAIT].average > 5.0)
	{
		signals.push_back("swap_or_vsync_wait_high");
	}
	if (averageActorsOutsideView > 0.5)
	{
		signals.push_back("actors_outside_view_submitted");
		recommendations.push_back("move_view_culling_into_scene_graph_render_queue");
	}

	std::string primaryBottleneck = "none_detected";
	if (averageDrawCalls > DRAW_CALL_WARNING_THRESHOLD)
	{
		primaryBottleneck = "draw_submission";
	}
	else if (gpuStatistics.average > GPU_WARNING_THRESHOLD_MS)
	{
		primaryBottleneck = "gpu_rendering";
	}
	else if (stageStatistics[PERFORMANCE_STAGE_UPDATE_TOTAL].average > UPDATE_WARNING_THRESHOLD_MS)
	{
		primaryBottleneck = "cpu_update";
	}
	else if (stageStatistics[PERFORMANCE_STAGE_SWAP_WAIT].average > 5.0)
	{
		primaryBottleneck = "presentation_wait";
	}

	std::string severity = "normal";
	if (averageDrawCalls > DRAW_CALL_CRITICAL_THRESHOLD || frameStatistics.percentile95 > 33.333)
	{
		severity = "critical";
	}
	else if (!signals.empty())
	{
		severity = "warning";
	}

	++m_IntervalIndex;
	m_Log << std::fixed << std::setprecision(3) << "{\"record_type\":\"performance_interval\","
	      << "\"schema_version\":\"1.0\","
	      << "\"session_id\":\"" << m_SessionId << "\","
	      << "\"interval_index\":" << m_IntervalIndex << ","
	      << "\"time_since_start_s\":" << sessionSeconds << ","
	      << "\"sampled_frames\":" << m_IntervalSamples.size() << ","
	      << "\"resolution\":{\"width\":" << m_WindowWidth << ",\"height\":" << m_WindowHeight << "},"
	      << "\"frame\":{\"fps_avg\":" << averageFps << ",\"time_ms_avg\":" << frameStatistics.average
	      << ",\"time_ms_p50\":" << frameStatistics.percentile50
	      << ",\"time_ms_p95\":" << frameStatistics.percentile95
	      << ",\"time_ms_p99\":" << frameStatistics.percentile99
	      << ",\"time_ms_max\":" << frameStatistics.maximum << "},"
	      << "\"cpu_stage_ms\":{";

	for (int stageIndex = 0; stageIndex < PERFORMANCE_STAGE_COUNT; ++stageIndex)
	{
		if (stageIndex > 0)
		{
			m_Log << ",";
		}

		m_Log << "\"" << PERFORMANCE_STAGE_NAMES[stageIndex]
		      << "\":{\"avg\":" << stageStatistics[stageIndex].average
		      << ",\"max\":" << stageStatistics[stageIndex].maximum << "}";
	}

	m_Log << "},"
	      << "\"gpu\":{\"timing_available\":" << (!gpuTimes.empty() ? "true" : "false")
	      << ",\"frame_ms_avg\":" << gpuStatistics.average << ",\"frame_ms_max\":" << gpuStatistics.maximum
	      << "},"
	      << "\"render\":{\"draw_calls_avg\":" << averageDrawCalls
	      << ",\"draw_calls_max\":" << maximumDrawCalls
	      << ",\"external_draw_calls_avg\":" << averageExternalDrawCalls
	      << ",\"vertices_avg\":" << averageVertices << ",\"triangles_avg\":" << averageTriangles
	      << ",\"draw_calls_by_category_avg\":{";

	for (int categoryIndex = 0; categoryIndex < DRAW_CATEGORY_COUNT; ++categoryIndex)
	{
		if (categoryIndex > 0)
		{
			m_Log << ",";
		}

		m_Log << "\"" << DRAW_CATEGORY_NAMES[categoryIndex]
		      << "\":" << categoryDrawCallTotals[categoryIndex] / sampleCount;
	}

	m_Log << "}},"
	      << "\"scene\":{\"nodes_total_avg\":" << totalSceneNodes / sampleCount
	      << ",\"actors_total_avg\":" << totalActors / sampleCount
	      << ",\"actors_active_avg\":" << totalActiveActors / sampleCount
	      << ",\"render_queue_actors_avg\":" << totalRenderQueueActors / sampleCount
	      << ",\"actors_outside_view_avg\":" << averageActorsOutsideView << "},"
	      << "\"process\":{\"cpu_percent_one_core\":" << cpuPercentOneCore
	      << ",\"cpu_percent_total_capacity\":" << cpuPercentTotalCapacity << "},"
	      << "\"memory\":{\"working_set_mb\":" << workingSetMegabytes
	      << ",\"private_mb\":" << privateMemoryMegabytes << "},"
	      << "\"diagnostics\":{\"severity\":\"" << severity << "\",\"primary_bottleneck\":\""
	      << primaryBottleneck << "\",\"signals\":" << ToJsonArray(signals)
	      << ",\"recommendations\":" << ToJsonArray(recommendations) << "}}" << std::endl;
	m_Log.flush();

	std::cout << std::endl
	          << "[PERF] fps_avg=" << std::setprecision(1) << averageFps
	          << " frame_p95_ms=" << frameStatistics.percentile95 << " gpu_avg_ms=" << gpuStatistics.average
	          << " draw_calls_avg=" << averageDrawCalls << " actors_avg=" << totalActiveActors / sampleCount
	          << " bottleneck=" << primaryBottleneck << std::endl;

	m_IntervalSamples.clear();
	m_IntervalStartTime = currentTime;
	m_PreviousProcessCpuTicks = currentCpuTicks;
}

void PerformanceProfiler::WriteSessionEnd()
{
	double sessionSeconds =
	    std::chrono::duration<double>(std::chrono::steady_clock::now() - m_SessionStartTime).count();
	m_Log << std::fixed << std::setprecision(3) << "{\"record_type\":\"performance_session_end\","
	      << "\"schema_version\":\"1.0\","
	      << "\"session_id\":\"" << m_SessionId << "\","
	      << "\"duration_s\":" << sessionSeconds << ",\"frames\":" << m_FrameIndex << "}" << std::endl;
	m_Log.flush();
}

ScopedPerformanceStage::ScopedPerformanceStage(PerformanceProfiler& profiler, PerformanceStage stage)
    : m_Profiler(profiler)
    , m_Stage(stage)
    , m_StartTime(std::chrono::steady_clock::now())
{
}

ScopedPerformanceStage::~ScopedPerformanceStage()
{
	double elapsedMilliseconds =
	    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_StartTime).count();
	m_Profiler.AddStageDuration(m_Stage, elapsedMilliseconds);
}
