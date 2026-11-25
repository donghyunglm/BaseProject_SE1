#pragma once
#include "WorldSimulation.h"
#include <string>
#include <vector>

class Renderer;
class FontRenderer;
class PerformanceProfiler;

struct MapMarker
{
	WorldPoint position;
	std::wstring label;
	int kind = 0; // 0 settlement, 1 lake, 2 boss, 3 tracked objective, 4 player
};

class TacticalMap
{
  public:
	bool Initialize(const WorldSimulation& world,
	                const std::vector<WorldPoint>& trees,
	                PerformanceProfiler& profiler);
	void Shutdown();
	void Draw(Renderer& renderer,
	          FontRenderer& font,
	          int windowWidth,
	          int windowHeight,
	          float left,
	          float top,
	          float width,
	          float height,
	          WorldPoint focus,
	          float zoom,
	          const std::vector<MapMarker>& markers,
	          bool labels);
	static WorldPoint Project(WorldPoint position);

  private:
	unsigned int m_Texture = 0;
	PerformanceProfiler* m_Profiler = NULL;
	static const int WIDTH = 768;
	static const int HEIGHT = 512;
};
