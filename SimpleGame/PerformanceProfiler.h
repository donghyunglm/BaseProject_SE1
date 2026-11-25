#pragma once

#include <chrono>
#include <fstream>
#include <string>
#include <vector>
#include "Renderer.h"

enum PerformanceStage
{
	PERFORMANCE_STAGE_UPDATE_TOTAL,
	PERFORMANCE_STAGE_ENEMY_AI,
	PERFORMANCE_STAGE_PROJECTILE_UPDATE,
	PERFORMANCE_STAGE_ACTOR_SYNC,
	PERFORMANCE_STAGE_MONITORING_SNAPSHOT,
	PERFORMANCE_STAGE_RENDER_TOTAL,
	PERFORMANCE_STAGE_RENDER_QUEUE_BUILD,
	PERFORMANCE_STAGE_TERRAIN_RENDER,
	PERFORMANCE_STAGE_ENVIRONMENT_RENDER,
	PERFORMANCE_STAGE_CHARACTER_RENDER,
	PERFORMANCE_STAGE_ENEMY_RENDER,
	PERFORMANCE_STAGE_ITEM_RENDER,
	PERFORMANCE_STAGE_EFFECT_RENDER,
	PERFORMANCE_STAGE_UI_RENDER,
	PERFORMANCE_STAGE_POST_PROCESS_CPU,
	PERFORMANCE_STAGE_SWAP_WAIT,
	PERFORMANCE_STAGE_WORLD_SIMULATION,
	PERFORMANCE_STAGE_MESH_RENDER,
	PERFORMANCE_STAGE_FONT_RENDER,
	PERFORMANCE_STAGE_MAP_RENDER,
	PERFORMANCE_STAGE_COUNT
};

struct PerformanceFrameContext
{
	size_t sceneNodesTotal = 0;
	size_t actorsTotal = 0;
	size_t actorsActive = 0;
	size_t renderQueueActors = 0;
	size_t actorsOutsideView = 0;
};

class PerformanceProfiler
{
  public:
	PerformanceProfiler();
	~PerformanceProfiler();

	bool Initialize(const std::string& logDirectory, int windowWidth, int windowHeight);
	void Shutdown();
	bool IsInitialized() const;

	void BeginFrame();
	void SetResolution(int windowWidth, int windowHeight);
	void AddStageDuration(PerformanceStage stage, double milliseconds);
	void SubmitFrame(const RendererProfileSnapshot& rendererSnapshot, const PerformanceFrameContext& context);

  private:
	struct FrameSample
	{
		unsigned long long frameIndex = 0;
		double frameTimeMs = 0.0;
		double stageMilliseconds[PERFORMANCE_STAGE_COUNT] = {0.0};
		RendererProfileSnapshot renderer;
		PerformanceFrameContext context;
	};

	void WriteSessionStart();
	void WriteIntervalSummary();
	void WriteSessionEnd();

	std::ofstream m_Log;
	std::string m_LogPath;
	std::string m_SessionId;
	bool m_Initialized = false;
	int m_WindowWidth = 0;
	int m_WindowHeight = 0;
	unsigned long long m_FrameIndex = 0;
	unsigned long long m_IntervalIndex = 0;
	double m_CurrentStageMilliseconds[PERFORMANCE_STAGE_COUNT] = {0.0};
	std::vector<FrameSample> m_IntervalSamples;
	std::chrono::steady_clock::time_point m_SessionStartTime;
	std::chrono::steady_clock::time_point m_IntervalStartTime;
	std::chrono::steady_clock::time_point m_LastFrameTime;
	unsigned long long m_PreviousProcessCpuTicks = 0;
};

class ScopedPerformanceStage
{
  public:
	ScopedPerformanceStage(PerformanceProfiler& profiler, PerformanceStage stage);
	~ScopedPerformanceStage();

	ScopedPerformanceStage(const ScopedPerformanceStage&) = delete;
	ScopedPerformanceStage& operator=(const ScopedPerformanceStage&) = delete;

  private:
	PerformanceProfiler& m_Profiler;
	PerformanceStage m_Stage;
	std::chrono::steady_clock::time_point m_StartTime;
};
