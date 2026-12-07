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
	// 0 reclaimed settlement, 1 lake, 2 boss/beacon, 3 tracked objective, 4 player,
	// 5 unreclaimed settlement, 6 custom user pin
	int kind = 0;
	WorldPoint facing = {0.f, 1.f};
};

class TacticalMap
{
  public:
	bool Initialize(const WorldSimulation& world,
	                const std::vector<WorldPoint>& trees,
	                const std::vector<WorldPoint>& landmarks,
	                PerformanceProfiler& profiler);
	void Shutdown();
	void ResetExploration();
	void RevealArea(WorldPoint center, float radius);
	void RevealAll();
	bool IsExplored(WorldPoint position) const;
	int ExploredPercent() const;
	std::vector<unsigned int> ExportExploredBits() const;
	void ImportExploredBits(const std::vector<unsigned int>& bits);
	WorldPoint WorldSpan() const;
	WorldPoint Project(WorldPoint position) const;
	WorldPoint Unproject(float u, float v) const;
	WorldPoint ScreenToWorldOnMap(float mx,
	                              float my,
	                              float left,
	                              float top,
	                              float width,
	                              float height,
	                              WorldPoint focus,
	                              float zoom) const;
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
	          bool labels,
	          float alpha = 1.f);

  private:
	float SampleExploration(float u, float v) const;
	void UpdateDisplayRect(int x0, int y0, int x1, int y1, bool uploadToGpu);
	void RebuildDisplayTexture();

	unsigned int m_Texture = 0;
	PerformanceProfiler* m_Profiler = NULL;
	WorldPoint m_Min = {-150.f, -150.f};
	WorldPoint m_Max = {150.f, 150.f};
	std::vector<unsigned char> m_BasePixels;
	std::vector<unsigned char> m_DisplayPixels;
	std::vector<unsigned char> m_Explored;
	static const int WIDTH = 1024;
	static const int HEIGHT = 1024;
	static const int FOG_SIZE = 160;
};
