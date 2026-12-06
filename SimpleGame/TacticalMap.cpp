#include "stdafx.h"
#include "TacticalMap.h"
#include "FontRenderer.h"
#include "Renderer.h"
#include "PerformanceProfiler.h"
#include <algorithm>
#include <cmath>

namespace
{
	float SegmentDistance(WorldPoint p, WorldPoint a, WorldPoint b)
	{
		float x = b.x - a.x, z = b.z - a.z;
		float t = std::max(0.f, std::min(1.f, ((p.x - a.x) * x + (p.z - a.z) * z) / (x * x + z * z)));
		return WorldDistance(p, {a.x + x * t, a.z + z * t});
	}
} // namespace

WorldPoint TacticalMap::Project(WorldPoint p)
{
	return {0.5f + (p.x - p.z) * 1.1f / WIDTH, 0.5f + (p.x + p.z) * 0.55f / HEIGHT};
}

bool TacticalMap::Initialize(const WorldSimulation& world,
                             const std::vector<WorldPoint>& trees,
                             PerformanceProfiler& profiler)
{
	m_Profiler = &profiler;
	std::vector<unsigned char> pixels(WIDTH * HEIGHT * 4, 255);
	for (int y = 0; y < HEIGHT; ++y)
	{
		for (int x = 0; x < WIDTH; ++x)
		{
			float a = (x - WIDTH * 0.5f) / 1.1f, b = (y - HEIGHT * 0.5f) / 0.55f;
			WorldPoint p((a + b) * 0.5f, (b - a) * 0.5f);
			int red = 21, green = 34, blue = 41;
			if (p.x >= world.minimum.x && p.x <= world.maximum.x && p.z >= world.minimum.z &&
			    p.z <= world.maximum.z)
			{
				unsigned int grain = (x * 73856093u ^ y * 19349663u) & 7;
				red = 64 + grain;
				green = 84 + grain;
				blue = 71 + grain;
				int town = world.TownAt(p);
				if (town >= 0)
				{
					red = 107 + grain;
					green = 115 + grain;
					blue = 94 + grain;
				}
				WorldPoint shrine(world.lake.x - 4.f, world.lake.z + 0.8f);
				if (world.OnRoad(p) || SegmentDistance(p, world.towns[0].center, shrine) < 1.8f)
				{
					red = 174 + grain;
					green = 155 + grain;
					blue = 111 + grain;
				}
				if (!world.Walkable(p, 0.f))
				{
					red = 147;
					green = 155;
					blue = 147;
				}
				if (WorldDistance(p, world.lake) < 3.5f)
				{
					red = 61;
					green = 158;
					blue = 178;
				}
			}
			if (x % 48 == 0 || y % 48 == 0)
			{
				red += 4;
				green += 5;
				blue += 5;
			}
			size_t pixel = (y * WIDTH + x) * 4;
			pixels[pixel] = static_cast<unsigned char>(red);
			pixels[pixel + 1] = static_cast<unsigned char>(green);
			pixels[pixel + 2] = static_cast<unsigned char>(blue);
		}
	}
	// Soft canopy density follows the actual generated trees and keeps roads legible.
	std::vector<float> canopy(WIDTH * HEIGHT, 0.f);
	for (const auto& tree : trees)
	{
		WorldPoint uv = Project(tree);
		int cx = static_cast<int>(uv.x * WIDTH), cy = static_cast<int>(uv.z * HEIGHT);
		for (int y = -4; y <= 4; ++y)
		{
			for (int x = -7; x <= 7; ++x)
			{
				int px = cx + x, py = cy + y;
				if (px < 0 || px >= WIDTH || py < 0 || py >= HEIGHT)
				{
					continue;
				}
				float falloff = expf(-x * x / 19.f - y * y / 7.f);
				canopy[py * WIDTH + px] += falloff;
			}
		}
	}
	for (int i = 0; i < WIDTH * HEIGHT; ++i)
	{
		if (pixels[i * 4] < 50 || pixels[i * 4] > 100)
		{
			continue;
		}
		float shade = std::min(0.78f, canopy[i] * 0.55f);
		const float forest[] = {31.f, 65.f, 52.f};
		for (int channel = 0; channel < 3; ++channel)
		{
			pixels[i * 4 + channel] =
			    static_cast<unsigned char>(pixels[i * 4 + channel] * (1.f - shade) + forest[channel] * shade);
		}
	}
	glGenTextures(1, &m_Texture);
	glBindTexture(GL_TEXTURE_2D, m_Texture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, WIDTH, HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	return m_Texture != 0;
}

void TacticalMap::Shutdown()
{
	if (m_Texture)
	{
		glDeleteTextures(1, &m_Texture);
	}
	m_Texture = 0;
}

void TacticalMap::Draw(Renderer& renderer,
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
                       bool labels)
{
	if (!m_Texture)
	{
		return;
	}
	ScopedPerformanceStage mapStage(*m_Profiler, PERFORMANCE_STAGE_MAP_RENDER);
	zoom = std::max(1.f, std::min(5.f, zoom));
	WorldPoint center = Project(focus);
	float span = 1.f / zoom;
	float u0 = std::max(0.f, std::min(1.f - span, center.x - span * 0.5f));
	float v0 = std::max(0.f, std::min(1.f - span, center.z - span * 0.5f));
	float x0 = left * 2.f / windowWidth - 1.f;
	float x1 = (left + width) * 2.f / windowWidth - 1.f;
	float y0 = 1.f - (top + height) * 2.f / windowHeight;
	float y1 = 1.f - top * 2.f / windowHeight;
	float vertices[] = {x0,
	                    y0,
	                    u0,
	                    1.f - v0 - span,
	                    x1,
	                    y0,
	                    u0 + span,
	                    1.f - v0 - span,
	                    x1,
	                    y1,
	                    u0 + span,
	                    1.f - v0,
	                    x0,
	                    y0,
	                    u0,
	                    1.f - v0 - span,
	                    x1,
	                    y1,
	                    u0 + span,
	                    1.f - v0,
	                    x0,
	                    y1,
	                    u0,
	                    1.f - v0};
	renderer.DrawTexturedTriangles(m_Texture, vertices, 6);
	glEnable(GL_SCISSOR_TEST);
	glScissor(static_cast<int>(left),
	          static_cast<int>(windowHeight - top - height),
	          static_cast<int>(width),
	          static_cast<int>(height));
	for (const auto& marker : markers)
	{
		WorldPoint uv = Project(marker.position);
		float x = left + (uv.x - u0) / span * width;
		float y = top + (uv.z - v0) / span * height;
		if (x < left + 5.f || x > left + width - 5.f || y < top + 5.f || y > top + height - 5.f)
		{
			continue;
		}
		float sx = x - windowWidth * 0.5f, sy = windowHeight * 0.5f - y;
		float red = 0.56f, green = 0.85f, blue = 0.82f;
		if (marker.kind == 1)
		{
			red = 0.25f;
			green = 0.72f;
			blue = 0.91f;
		}
		if (marker.kind == 2)
		{
			red = 1.f;
			green = 0.35f;
			blue = 0.27f;
		}
		if (marker.kind == 5)
		{
			red = 0.98f;
			green = 0.46f;
			blue = 0.28f;
		}
		if (marker.kind == 3 || marker.kind == 4)
		{
			red = 1.f;
			green = 0.79f;
			blue = 0.31f;
		}
		renderer.DrawEllipse(sx,
		                     sy,
		                     marker.kind == 4 ? 6.f : 7.f,
		                     marker.kind == 4 ? 6.f : 7.f,
		                     0.04f,
		                     0.09f,
		                     0.12f,
		                     0.95f,
		                     16);
		if (marker.kind == 0)
		{
			renderer.DrawSprite(1, 0, sx, sy, labels ? 48.f : 26.f, labels ? 48.f : 26.f);
			renderer.DrawSolidRect(sx, sy, 7.f, 7.f, red, green, blue, 1.f);
		}
		else if (marker.kind == 5)
		{
			renderer.DrawSprite(1, 0, sx, sy, labels ? 40.f : 22.f, labels ? 40.f : 22.f, false, 0.55f);
			renderer.DrawSolidRect(sx, sy, 7.f, 7.f, red, green, blue, 1.f);
		}
		else if (marker.kind == 3)
		{
			renderer.DrawSolidTriangle(
			    sx, sy + 5.f, sx - 5.f, sy - 4.f, sx + 5.f, sy - 4.f, red, green, blue, 1.f);
		}
		else
		{
			renderer.DrawEllipse(sx, sy, 4.f, 4.f, red, green, blue, 1.f, 16);
		}
		if (marker.kind == 0 || marker.kind == 5 || (labels && zoom >= 2.f && marker.kind != 4))
		{
			int size = labels ? 17 : 13;
			float textWidth = font.Measure(marker.label, size, true);
			float tx = std::max(left + 5.f, std::min(left + width - textWidth - 5.f, x + 11.f));
			float ty = windowHeight - y - 5.f;
			font.Draw(renderer,
			          windowWidth,
			          windowHeight,
			          tx + 1.f,
			          ty - 1.f,
			          marker.label,
			          0.02f,
			          0.04f,
			          0.05f,
			          size,
			          true);
			font.Draw(
			    renderer, windowWidth, windowHeight, tx, ty, marker.label, 0.92f, 0.95f, 0.87f, size, true);
		}
	}
	glDisable(GL_SCISSOR_TEST);
}
