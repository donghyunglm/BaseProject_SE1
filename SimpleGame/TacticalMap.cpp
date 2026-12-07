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
		float x = b.x - a.x;
		float z = b.z - a.z;
		float lenSq = x * x + z * z;
		float t = lenSq > 0.f ? std::max(0.f, std::min(1.f, ((p.x - a.x) * x + (p.z - a.z) * z) / lenSq)) : 0.f;
		return WorldDistance(p, {a.x + x * t, a.z + z * t});
	}

	float Hash2D(int x, int z)
	{
		unsigned int h = static_cast<unsigned int>(x) * 374761393u + static_cast<unsigned int>(z) * 668265263u;
		h = (h ^ (h >> 13)) * 1274126177u;
		return static_cast<float>((h ^ (h >> 16)) & 0xFFFFu) / 65535.f;
	}

	float SmoothNoise(float x, float z)
	{
		int ix = static_cast<int>(floorf(x));
		int iz = static_cast<int>(floorf(z));
		float fx = x - ix;
		float fz = z - iz;
		float ux = fx * fx * (3.f - 2.f * fx);
		float uz = fz * fz * (3.f - 2.f * fz);
		float a = Hash2D(ix, iz);
		float b = Hash2D(ix + 1, iz);
		float c = Hash2D(ix, iz + 1);
		float d = Hash2D(ix + 1, iz + 1);
		return a + (b - a) * ux + (c - a) * uz + (a - b - c + d) * ux * uz;
	}

	float TerrainHeight(float x, float z)
	{
		float n = SmoothNoise(x * 0.024f, z * 0.024f) * 0.56f;
		n += SmoothNoise(x * 0.068f + 19.3f, z * 0.068f - 7.1f) * 0.28f;
		n += SmoothNoise(x * 0.16f - 4.7f, z * 0.16f + 13.5f) * 0.16f;
		return n;
	}

	unsigned char ClampByte(float v)
	{
		return static_cast<unsigned char>(std::max(0.f, std::min(255.f, v)));
	}

	void BlendPixel(std::vector<unsigned char>& pixels,
	                int width,
	                int height,
	                int x,
	                int y,
	                float r,
	                float g,
	                float b,
	                float alpha)
	{
		if (x <= 0 || x >= width - 1 || y <= 0 || y >= height - 1)
		{
			return;
		}
		size_t idx = (static_cast<size_t>(y) * width + x) * 4;
		float inv = 1.f - alpha;
		pixels[idx] = ClampByte(pixels[idx] * inv + r * alpha);
		pixels[idx + 1] = ClampByte(pixels[idx + 1] * inv + g * alpha);
		pixels[idx + 2] = ClampByte(pixels[idx + 2] * inv + b * alpha);
	}
} // namespace

namespace
{
	const float MAP_INV_SQRT2 = 0.70710678f;
} // namespace

WorldPoint TacticalMap::WorldSpan() const
{
	float spanX = std::max(1.f, m_Max.x - m_Min.x);
	float spanZ = std::max(1.f, m_Max.z - m_Min.z);
	// 1:1 Euclidean span covering the screen-aligned (WASD) rotated world without aspect distortion
	float diag = (spanX + spanZ) * MAP_INV_SQRT2 + 16.f;
	return {diag, diag};
}

WorldPoint TacticalMap::Project(WorldPoint p) const
{
	WorldPoint span = WorldSpan();
	float cx = (m_Min.x + m_Max.x) * 0.5f;
	float cz = (m_Min.z + m_Max.z) * 0.5f;
	float dx = p.x - cx;
	float dz = p.z - cz;
	// Screen-aligned Euclidean axes:
	//   D (+x, -z) -> +u (Right), A (-x, +z) -> -u (Left)
	//   W (-x, -z) -> -v (Up),    S (+x, +z) -> +v (Down)
	float rightM = (dx - dz) * MAP_INV_SQRT2;
	float downM = (dx + dz) * MAP_INV_SQRT2;
	return {0.5f + rightM / span.x, 0.5f + downM / span.z};
}

WorldPoint TacticalMap::Unproject(float u, float v) const
{
	WorldPoint span = WorldSpan();
	float cx = (m_Min.x + m_Max.x) * 0.5f;
	float cz = (m_Min.z + m_Max.z) * 0.5f;
	float rightM = (u - 0.5f) * span.x;
	float downM = (v - 0.5f) * span.z;
	return {cx + (downM + rightM) * MAP_INV_SQRT2, cz + (downM - rightM) * MAP_INV_SQRT2};
}

WorldPoint TacticalMap::ScreenToWorldOnMap(float mx,
                                           float my,
                                           float left,
                                           float top,
                                           float width,
                                           float height,
                                           WorldPoint focus,
                                           float zoom) const
{
	zoom = std::max(1.f, std::min(7.f, zoom));
	float aspect = width / std::max(1.f, height);
	float spanV = 1.f / zoom;
	float spanU = spanV * aspect;
	WorldPoint center = Project(focus);
	float u0 = center.x - spanU * 0.5f;
	float v0 = center.z - spanV * 0.5f;
	if (spanU <= 1.f)
	{
		u0 = std::max(0.f, std::min(1.f - spanU, u0));
	}
	else
	{
		u0 = std::max(0.f, std::min(1.f, center.x)) - spanU * 0.5f;
	}
	if (spanV <= 1.f)
	{
		v0 = std::max(0.f, std::min(1.f - spanV, v0));
	}
	else
	{
		v0 = std::max(0.f, std::min(1.f, center.z)) - spanV * 0.5f;
	}
	float u = u0 + (mx - left) / std::max(1.f, width) * spanU;
	float v = v0 + (my - top) / std::max(1.f, height) * spanV;
	WorldPoint p = Unproject(u, v);
	p.x = std::max(m_Min.x + 2.f, std::min(m_Max.x - 2.f, p.x));
	p.z = std::max(m_Min.z + 2.f, std::min(m_Max.z - 2.f, p.z));
	return p;
}

bool TacticalMap::Initialize(const WorldSimulation& world,
                             const std::vector<WorldPoint>& trees,
                             const std::vector<WorldPoint>& landmarks,
                             PerformanceProfiler& profiler)
{
	m_Profiler = &profiler;
	m_Min = world.minimum;
	m_Max = world.maximum;

	m_BasePixels.assign(static_cast<size_t>(WIDTH) * HEIGHT * 4, 255);
	m_DisplayPixels.assign(static_cast<size_t>(WIDTH) * HEIGHT * 4, 255);
	m_Explored.assign(static_cast<size_t>(FOG_SIZE) * FOG_SIZE, 0);

	// Track protected pixels (roads, plazas, water, buildings) so tree canopy never hides them
	std::vector<unsigned char> mask(static_cast<size_t>(WIDTH) * HEIGHT, 0);
	WorldPoint shrine(world.lake.x - 4.f, world.lake.z + 0.8f);

	// 1. Base terrain, regional postwar biomes, topographic contours, settlements, roads, and lake
	for (int y = 0; y < HEIGHT; ++y)
	{
		float v = (static_cast<float>(y) + 0.5f) / HEIGHT;
		for (int x = 0; x < WIDTH; ++x)
		{
			float u = (static_cast<float>(x) + 0.5f) / WIDTH;
			WorldPoint p = Unproject(u, v);
			float wx = p.x;
			float wz = p.z;

			if (wx < m_Min.x || wx > m_Max.x || wz < m_Min.z || wz > m_Max.z)
			{
				size_t idx = (static_cast<size_t>(y) * WIDTH + x) * 4;
				m_BasePixels[idx] = 8;
				m_BasePixels[idx + 1] = 12;
				m_BasePixels[idx + 2] = 16;
				m_BasePixels[idx + 3] = 255;
				mask[static_cast<size_t>(y) * WIDTH + x] = 2;
				continue;
			}

			float h = TerrainHeight(wx, wz);
			unsigned int grain = (static_cast<unsigned int>(x) * 73856093u ^
			                      static_cast<unsigned int>(y) * 19349663u) &
			                     7u;

			// Base dark postwar frontier terrain with subtle biome shifts per region
			float r = 34.f + h * 26.f + grain * 0.7f;
			float g = 49.f + h * 30.f + grain * 0.7f;
			float b = 45.f + h * 22.f + grain * 0.6f;

			// Subtle regional tint toward each frontier sector
			if (world.towns.size() >= 5)
			{
				// East: Iron Garden (oxidized rust-bronze scrapland)
				float ironW = expf(-WorldDistance(p, world.towns[2].center) * 0.017f);
				r += ironW * 22.f;
				g += ironW * 5.f;
				b -= ironW * 6.f;

				// North: Mist Hollow (deep pine-teal highland)
				float mistW = expf(-WorldDistance(p, world.towns[3].center) * 0.017f);
				r -= mistW * 6.f;
				g += mistW * 12.f;
				b += mistW * 16.f;

				// NE: Star Sanctum (obsidian-indigo crater)
				float starW = expf(-WorldDistance(p, world.towns[4].center) * 0.016f);
				r += starW * 6.f;
				g -= starW * 10.f;
				b += starW * 18.f;
			}

			// Topographic contour lines for elevation readability
			float contourPhase = fmodf(h * 7.5f, 1.f);
			if (contourPhase < 0.065f)
			{
				r *= 0.84f;
				g *= 0.86f;
				b *= 0.88f;
			}

			unsigned char cellMask = 0;

			// Settlement courtyard plazas & ring perimeters
			int town = world.TownAt(p);
			if (town >= 0)
			{
				cellMask = 1;
				float dTown = WorldDistance(p, world.towns[town].center);
				float rad = world.towns[town].radius;
				bool tileLine = (fabsf(fmodf(wx + 400.f, 4.f)) < 0.28f) ||
				                (fabsf(fmodf(wz + 400.f, 4.f)) < 0.28f);
				if (dTown > rad - 1.3f)
				{
					// Settlement defensive ring border
					r = 38.f;
					g = 48.f;
					b = 52.f;
				}
				else if (dTown < 5.5f)
				{
					// Central lantern / grace courtyard
					r = 96.f + grain;
					g = 98.f + grain;
					b = 88.f + grain;
				}
				else
				{
					r = 72.f + grain * 0.8f;
					g = 80.f + grain * 0.8f;
					b = 76.f + grain * 0.8f;
				}
				if (tileLine && dTown < rad - 1.3f)
				{
					r -= 8.f;
					g -= 8.f;
					b -= 7.f;
				}
			}

			// Layered road network with dark curbs and weathered deck
			float halfWidth = 3.f;
			float roadDist = world.RoadDistance(p, &halfWidth);
			float lakeRoadDist = SegmentDistance(p, world.towns[0].center, shrine);
			if (lakeRoadDist < roadDist)
			{
				roadDist = lakeRoadDist;
				halfWidth = 2.0f;
			}
			if (roadDist < halfWidth + 1.25f)
			{
				cellMask = 1;
				if (roadDist >= halfWidth - 0.15f)
				{
					// Dark road embankment / shoulder curb
					r = 28.f + grain * 0.5f;
					g = 33.f + grain * 0.5f;
					b = 34.f + grain * 0.5f;
				}
				else
				{
					// Weathered gravel/asphalt road surface
					float centerWear = 1.f - roadDist / std::max(0.5f, halfWidth);
					r = 132.f + centerWear * 26.f + grain * 1.1f;
					g = 122.f + centerWear * 22.f + grain * 1.0f;
					b = 98.f + centerWear * 14.f + grain * 0.9f;
					// Subtle center wear track
					if (roadDist < 0.34f && ((x + y) & 7) < 4)
					{
						r += 16.f;
						g += 14.f;
						b += 10.f;
					}
				}
			}

			// Ash Lake with layered shoreline, shallow water, and deep center
			float lakeDist = WorldDistance(p, world.lake);
			if (lakeDist < 4.8f)
			{
				cellMask = 1;
				if (lakeDist > 3.7f)
				{
					// Rocky/sandy shoreline bank
					r = 88.f + grain;
					g = 94.f + grain;
					b = 84.f + grain;
				}
				else if (lakeDist > 2.3f)
				{
					// Shallow teal coastal ring
					r = 46.f + grain * 0.6f;
					g = 148.f + grain * 0.6f;
					b = 172.f + grain * 0.6f;
				}
				else
				{
					// Deep cyan-blue water
					r = 28.f + grain * 0.5f;
					g = 104.f + grain * 0.5f;
					b = 142.f + grain * 0.5f;
				}
			}

			// Cleansing shrine pad near lake
			if (WorldDistance(p, shrine) < 1.6f)
			{
				cellMask = 1;
				r = 126.f;
				g = 148.f;
				b = 154.f;
			}

			// Subtle coordinate survey grid
			if (x % 64 == 0 || y % 64 == 0)
			{
				r += 5.f;
				g += 7.f;
				b += 8.f;
			}

			size_t idx = (static_cast<size_t>(y) * WIDTH + x) * 4;
			m_BasePixels[idx] = ClampByte(r);
			m_BasePixels[idx + 1] = ClampByte(g);
			m_BasePixels[idx + 2] = ClampByte(b);
			m_BasePixels[idx + 3] = 255;
			mask[static_cast<size_t>(y) * WIDTH + x] = cellMask;
		}
	}

	// 2. Rasterize every actual settlement building footprint with drop shadow & roof ridge
	WorldPoint mapSpan = WorldSpan();
	for (size_t i = 0; i < world.obstacles.size(); ++i)
	{
		const WorldObstacle& obs = world.obstacles[i];
		float radius = sqrtf(obs.halfX * obs.halfX + obs.halfZ * obs.halfZ) + 1.5f;
		WorldPoint uvCenter = Project(obs.position);
		float rU = radius / mapSpan.x;
		float rV = radius / mapSpan.z;
		int x0 = std::max(1, static_cast<int>(floorf((uvCenter.x - rU) * WIDTH)) - 2);
		int x1 = std::min(WIDTH - 2, static_cast<int>(ceilf((uvCenter.x + rU) * WIDTH)) + 4);
		int y0 = std::max(1, static_cast<int>(floorf((uvCenter.z - rV) * HEIGHT)) - 2);
		int y1 = std::min(HEIGHT - 2, static_cast<int>(ceilf((uvCenter.z + rV) * HEIGHT)) + 4);

		float c = cosf(obs.yaw);
		float s = sinf(obs.yaw);
		// Slight color variety across building types
		bool hangar = (obs.halfX * obs.halfZ > 11.f);
		float roofR = hangar ? 124.f : 158.f;
		float roofG = hangar ? 140.f : 126.f;
		float roofB = hangar ? 148.f : 102.f;

		for (int py = y0; py <= y1; ++py)
		{
			for (int px = x0; px <= x1; ++px)
			{
				// Shadow pass (shifted +2px, +2px)
				WorldPoint sp = Unproject((static_cast<float>(px - 2) + 0.5f) / WIDTH,
				                          (static_cast<float>(py - 2) + 0.5f) / HEIGHT);
				float sdx = sp.x - obs.position.x;
				float sdz = sp.z - obs.position.z;
				if (fabsf(c * sdx + s * sdz) <= obs.halfX + 0.25f &&
				    fabsf(-s * sdx + c * sdz) <= obs.halfZ + 0.25f)
				{
					BlendPixel(m_BasePixels, WIDTH, HEIGHT, px, py, 10.f, 14.f, 18.f, 0.55f);
				}

				WorldPoint wp =
				    Unproject((static_cast<float>(px) + 0.5f) / WIDTH, (static_cast<float>(py) + 0.5f) / HEIGHT);
				float dx = wp.x - obs.position.x;
				float dz = wp.z - obs.position.z;
				float lx = fabsf(c * dx + s * dz);
				float lz = fabsf(-s * dx + c * dz);
				if (lx <= obs.halfX && lz <= obs.halfZ)
				{
					mask[static_cast<size_t>(py) * WIDTH + px] = 2;
					bool border = (lx > obs.halfX - 0.42f) || (lz > obs.halfZ - 0.42f);
					bool ridge = (lz < 0.34f);
					float rr = border ? 42.f : (ridge ? roofR + 28.f : roofR);
					float rg = border ? 48.f : (ridge ? roofG + 26.f : roofG);
					float rb = border ? 54.f : (ridge ? roofB + 22.f : roofB);
					size_t idx = (static_cast<size_t>(py) * WIDTH + px) * 4;
					m_BasePixels[idx] = ClampByte(rr);
					m_BasePixels[idx + 1] = ClampByte(rg);
					m_BasePixels[idx + 2] = ClampByte(rb);
				}
			}
		}
	}

	// 3. Field beacon & wreckage landmark silhouettes
	for (const WorldPoint& site : landmarks)
	{
		WorldPoint uv = Project(site);
		int cx = static_cast<int>(uv.x * WIDTH);
		int cy = static_cast<int>(uv.z * HEIGHT);
		for (int dy = -9; dy <= 9; ++dy)
		{
			for (int dx = -9; dx <= 9; ++dx)
			{
				int px = cx + dx;
				int py = cy + dy;
				if (px <= 0 || px >= WIDTH - 1 || py <= 0 || py >= HEIGHT - 1)
				{
					continue;
				}
				float d = sqrtf(static_cast<float>(dx * dx + dy * dy));
				if (d < 8.5f && d > 6.2f)
				{
					BlendPixel(m_BasePixels, WIDTH, HEIGHT, px, py, 168.f, 96.f, 76.f, 0.55f);
					mask[static_cast<size_t>(py) * WIDTH + px] = 1;
				}
				else if (d <= 6.2f)
				{
					BlendPixel(m_BasePixels, WIDTH, HEIGHT, px, py, 64.f, 52.f, 54.f, 0.72f);
					mask[static_cast<size_t>(py) * WIDTH + px] = 1;
				}
			}
		}
	}

	// 4. Organic forest canopies from actual generated trees (with ground shadow, kept off roads/buildings)
	for (const WorldPoint& tree : trees)
	{
		WorldPoint uv = Project(tree);
		int cx = static_cast<int>(uv.x * WIDTH);
		int cy = static_cast<int>(uv.z * HEIGHT);
		for (int dy = -5; dy <= 6; ++dy)
		{
			for (int dx = -5; dx <= 6; ++dx)
			{
				int px = cx + dx;
				int py = cy + dy;
				if (px <= 0 || px >= WIDTH - 1 || py <= 0 || py >= HEIGHT - 1)
				{
					continue;
				}
				if (mask[static_cast<size_t>(py) * WIDTH + px] != 0)
				{
					continue;
				}
				float sd = sqrtf(static_cast<float>((dx - 1) * (dx - 1) + (dy - 1) * (dy - 1)));
				if (sd < 4.2f)
				{
					BlendPixel(m_BasePixels, WIDTH, HEIGHT, px, py, 10.f, 18.f, 16.f, (1.f - sd / 4.2f) * 0.45f);
				}
				float d = sqrtf(static_cast<float>(dx * dx + dy * dy));
				if (d < 3.9f)
				{
					float shade = 1.f - d / 3.9f;
					bool lit = (dx < 0 && dy < 0);
					float tr = lit ? 44.f : 24.f;
					float tg = lit ? 96.f : 66.f;
					float tb = lit ? 68.f : 50.f;
					BlendPixel(m_BasePixels, WIDTH, HEIGHT, px, py, tr, tg, tb, std::min(0.86f, shade * 1.15f));
				}
			}
		}
	}

	glGenTextures(1, &m_Texture);
	glBindTexture(GL_TEXTURE_2D, m_Texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	RebuildDisplayTexture();
	return m_Texture != 0;
}

void TacticalMap::Shutdown()
{
	if (m_Texture)
	{
		glDeleteTextures(1, &m_Texture);
	}
	m_Texture = 0;
	m_BasePixels.clear();
	m_DisplayPixels.clear();
	m_Explored.clear();
}

void TacticalMap::ResetExploration()
{
	if (m_Explored.empty())
	{
		return;
	}
	std::fill(m_Explored.begin(), m_Explored.end(), 0);
	RebuildDisplayTexture();
}

void TacticalMap::RevealAll()
{
	if (m_Explored.empty())
	{
		return;
	}
	std::fill(m_Explored.begin(), m_Explored.end(), 255);
	RebuildDisplayTexture();
}

float TacticalMap::SampleExploration(float u, float v) const
{
	if (m_Explored.empty())
	{
		return 0.f;
	}
	float fx = std::max(0.f, std::min(static_cast<float>(FOG_SIZE - 1), u * (FOG_SIZE - 1)));
	float fy = std::max(0.f, std::min(static_cast<float>(FOG_SIZE - 1), v * (FOG_SIZE - 1)));
	int x0 = static_cast<int>(floorf(fx));
	int y0 = static_cast<int>(floorf(fy));
	int x1 = std::min(FOG_SIZE - 1, x0 + 1);
	int y1 = std::min(FOG_SIZE - 1, y0 + 1);
	float tx = fx - x0;
	float ty = fy - y0;
	float a = m_Explored[static_cast<size_t>(y0) * FOG_SIZE + x0];
	float b = m_Explored[static_cast<size_t>(y0) * FOG_SIZE + x1];
	float c = m_Explored[static_cast<size_t>(y1) * FOG_SIZE + x0];
	float d = m_Explored[static_cast<size_t>(y1) * FOG_SIZE + x1];
	float val = (a * (1.f - tx) + b * tx) * (1.f - ty) + (c * (1.f - tx) + d * tx) * ty;
	return val / 255.f;
}

void TacticalMap::UpdateDisplayRect(int x0, int y0, int x1, int y1, bool uploadToGpu)
{
	x0 = std::max(0, std::min(WIDTH - 1, x0));
	y0 = std::max(0, std::min(HEIGHT - 1, y0));
	x1 = std::max(x0, std::min(WIDTH - 1, x1));
	y1 = std::max(y0, std::min(HEIGHT - 1, y1));

	int subW = x1 - x0 + 1;
	int subH = y1 - y0 + 1;
	std::vector<unsigned char> patch;
	if (uploadToGpu)
	{
		patch.resize(static_cast<size_t>(subW) * subH * 4);
	}

	for (int y = y0; y <= y1; ++y)
	{
		float v = (static_cast<float>(y) + 0.5f) / HEIGHT;
		for (int x = x0; x <= x1; ++x)
		{
			size_t idx = (static_cast<size_t>(y) * WIDTH + x) * 4;
			unsigned char r = 5;
			unsigned char g = 8;
			unsigned char b = 12;

			// Keep 1px outer border pitch-black so GL_CLAMP_TO_EDGE extends dark fog seamlessly
			if (x > 0 && x < WIDTH - 1 && y > 0 && y < HEIGHT - 1)
			{
				float u = (static_cast<float>(x) + 0.5f) / WIDTH;
				float vis = SampleExploration(u, v);
				float fogR = 5.f;
				float fogG = 8.f;
				float fogB = 12.f;
				// Very faint survey grid in unexplored black space
				if (x % 64 == 0 || y % 64 == 0)
				{
					fogR = 11.f;
					fogG = 17.f;
					fogB = 23.f;
				}
				if (vis <= 0.004f)
				{
					r = static_cast<unsigned char>(fogR);
					g = static_cast<unsigned char>(fogG);
					b = static_cast<unsigned char>(fogB);
				}
				else
				{
					// Smooth S-curve transition at the fog edge
					float s = vis * vis * (3.f - 2.f * vis);
					r = ClampByte(fogR * (1.f - s) + m_BasePixels[idx] * s);
					g = ClampByte(fogG * (1.f - s) + m_BasePixels[idx + 1] * s);
					b = ClampByte(fogB * (1.f - s) + m_BasePixels[idx + 2] * s);
				}
			}

			m_DisplayPixels[idx] = r;
			m_DisplayPixels[idx + 1] = g;
			m_DisplayPixels[idx + 2] = b;
			m_DisplayPixels[idx + 3] = 255;

			if (uploadToGpu)
			{
				size_t pIdx = (static_cast<size_t>(y - y0) * subW + (x - x0)) * 4;
				patch[pIdx] = r;
				patch[pIdx + 1] = g;
				patch[pIdx + 2] = b;
				patch[pIdx + 3] = 255;
			}
		}
	}

	if (uploadToGpu && m_Texture != 0)
	{
		glBindTexture(GL_TEXTURE_2D, m_Texture);
		glTexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, subW, subH, GL_RGBA, GL_UNSIGNED_BYTE, patch.data());
	}
}

void TacticalMap::RebuildDisplayTexture()
{
	if (m_BasePixels.empty() || m_DisplayPixels.empty())
	{
		return;
	}
	UpdateDisplayRect(0, 0, WIDTH - 1, HEIGHT - 1, false);
	if (m_Texture != 0)
	{
		glBindTexture(GL_TEXTURE_2D, m_Texture);
		glTexImage2D(
		    GL_TEXTURE_2D, 0, GL_RGBA8, WIDTH, HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, m_DisplayPixels.data());
	}
}

void TacticalMap::RevealArea(WorldPoint center, float radius)
{
	if (m_Explored.empty() || radius <= 0.f)
	{
		return;
	}
	WorldPoint span = WorldSpan();
	WorldPoint uvCenter = Project(center);
	float rU = radius / span.x;
	float rV = radius / span.z;
	int gx0 = std::max(0, static_cast<int>(floorf((uvCenter.x - rU) * (FOG_SIZE - 1))) - 1);
	int gx1 = std::min(FOG_SIZE - 1, static_cast<int>(ceilf((uvCenter.x + rU) * (FOG_SIZE - 1))) + 1);
	int gy0 = std::max(0, static_cast<int>(floorf((uvCenter.z - rV) * (FOG_SIZE - 1))) - 1);
	int gy1 = std::min(FOG_SIZE - 1, static_cast<int>(ceilf((uvCenter.z + rV) * (FOG_SIZE - 1))) + 1);

	float innerRadius = radius * 0.72f;
	bool changed = false;
	for (int gy = gy0; gy <= gy1; ++gy)
	{
		float v = static_cast<float>(gy) / (FOG_SIZE - 1);
		for (int gx = gx0; gx <= gx1; ++gx)
		{
			float u = static_cast<float>(gx) / (FOG_SIZE - 1);
			WorldPoint wp = Unproject(u, v);
			float d = WorldDistance(wp, center);
			if (d >= radius)
			{
				continue;
			}
			float t = (d <= innerRadius) ? 1.f : (1.f - (d - innerRadius) / (radius - innerRadius));
			unsigned char val = ClampByte(t * 255.f);
			size_t idx = static_cast<size_t>(gy) * FOG_SIZE + gx;
			if (val > m_Explored[idx])
			{
				m_Explored[idx] = val;
				changed = true;
			}
		}
	}

	if (changed)
	{
		int px0 = std::max(0, static_cast<int>(floorf(static_cast<float>(gx0 - 1) / (FOG_SIZE - 1) * WIDTH)));
		int px1 =
		    std::min(WIDTH - 1, static_cast<int>(ceilf(static_cast<float>(gx1 + 1) / (FOG_SIZE - 1) * WIDTH)));
		int py0 = std::max(0, static_cast<int>(floorf(static_cast<float>(gy0 - 1) / (FOG_SIZE - 1) * HEIGHT)));
		int py1 =
		    std::min(HEIGHT - 1, static_cast<int>(ceilf(static_cast<float>(gy1 + 1) / (FOG_SIZE - 1) * HEIGHT)));
		UpdateDisplayRect(px0, py0, px1, py1, true);
	}
}

bool TacticalMap::IsExplored(WorldPoint position) const
{
	WorldPoint uv = Project(position);
	if (uv.x < 0.f || uv.x > 1.f || uv.z < 0.f || uv.z > 1.f)
	{
		return false;
	}
	return SampleExploration(uv.x, uv.z) >= 0.25f;
}

int TacticalMap::ExploredPercent() const
{
	if (m_Explored.empty())
	{
		return 0;
	}
	int revealed = 0;
	int totalInWorld = 0;
	for (int gy = 0; gy < FOG_SIZE; ++gy)
	{
		float v = static_cast<float>(gy) / (FOG_SIZE - 1);
		for (int gx = 0; gx < FOG_SIZE; ++gx)
		{
			float u = static_cast<float>(gx) / (FOG_SIZE - 1);
			WorldPoint wp = Unproject(u, v);
			if (wp.x < m_Min.x || wp.x > m_Max.x || wp.z < m_Min.z || wp.z > m_Max.z)
			{
				continue;
			}
			++totalInWorld;
			if (m_Explored[static_cast<size_t>(gy) * FOG_SIZE + gx] >= 96)
			{
				++revealed;
			}
		}
	}
	if (totalInWorld <= 0)
	{
		return 0;
	}
	return std::min(100, (revealed * 100 + totalInWorld / 2) / totalInWorld);
}

std::vector<unsigned int> TacticalMap::ExportExploredBits() const
{
	const size_t total = static_cast<size_t>(FOG_SIZE) * FOG_SIZE;
	std::vector<unsigned int> words((total + 31) / 32, 0u);
	for (size_t i = 0; i < total && i < m_Explored.size(); ++i)
	{
		if (m_Explored[i] >= 96)
		{
			words[i / 32] |= (1u << (i % 32));
		}
	}
	return words;
}

void TacticalMap::ImportExploredBits(const std::vector<unsigned int>& bits)
{
	const size_t total = static_cast<size_t>(FOG_SIZE) * FOG_SIZE;
	if (m_Explored.size() != total)
	{
		m_Explored.assign(total, 0);
	}
	std::vector<unsigned char> raw(total, 0);
	for (size_t i = 0; i < total; ++i)
	{
		size_t w = i / 32;
		if (w < bits.size() && ((bits[w] >> (i % 32)) & 1u) != 0u)
		{
			raw[i] = 255;
		}
	}
	// Light 3x3 feather pass so restored fog borders remain soft
	for (int y = 0; y < FOG_SIZE; ++y)
	{
		for (int x = 0; x < FOG_SIZE; ++x)
		{
			size_t idx = static_cast<size_t>(y) * FOG_SIZE + x;
			if (raw[idx] == 255)
			{
				m_Explored[idx] = 255;
				continue;
			}
			int sum = 0;
			int cnt = 0;
			for (int dy = -1; dy <= 1; ++dy)
			{
				for (int dx = -1; dx <= 1; ++dx)
				{
					int nx = x + dx;
					int ny = y + dy;
					if (nx >= 0 && nx < FOG_SIZE && ny >= 0 && ny < FOG_SIZE)
					{
						sum += raw[static_cast<size_t>(ny) * FOG_SIZE + nx];
						++cnt;
					}
				}
			}
			m_Explored[idx] = static_cast<unsigned char>(sum / std::max(1, cnt));
		}
	}
	RebuildDisplayTexture();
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
                       bool labels,
                       float alpha)
{
	if (!m_Texture)
	{
		return;
	}
	ScopedPerformanceStage mapStage(*m_Profiler, PERFORMANCE_STAGE_MAP_RENDER);
	zoom = std::max(1.f, std::min(7.f, zoom));
	float aspect = width / std::max(1.f, height);
	float spanV = 1.f / zoom;
	float spanU = spanV * aspect;

	WorldPoint center = Project(focus);
	float u0 = center.x - spanU * 0.5f;
	float v0 = center.z - spanV * 0.5f;
	if (spanU <= 1.f)
	{
		u0 = std::max(0.f, std::min(1.f - spanU, u0));
	}
	else
	{
		float cx = std::max(0.f, std::min(1.f, center.x));
		u0 = cx - spanU * 0.5f;
	}
	if (spanV <= 1.f)
	{
		v0 = std::max(0.f, std::min(1.f - spanV, v0));
	}
	else
	{
		float cz = std::max(0.f, std::min(1.f, center.z));
		v0 = cz - spanV * 0.5f;
	}

	float x0 = left * 2.f / windowWidth - 1.f;
	float x1 = (left + width) * 2.f / windowWidth - 1.f;
	float y0 = 1.f - (top + height) * 2.f / windowHeight;
	float y1 = 1.f - top * 2.f / windowHeight;
	float vertices[] = {x0,
	                    y0,
	                    u0,
	                    1.f - v0 - spanV,
	                    x1,
	                    y0,
	                    u0 + spanU,
	                    1.f - v0 - spanV,
	                    x1,
	                    y1,
	                    u0 + spanU,
	                    1.f - v0,
	                    x0,
	                    y0,
	                    u0,
	                    1.f - v0 - spanV,
	                    x1,
	                    y1,
	                    u0 + spanU,
	                    1.f - v0,
	                    x0,
	                    y1,
	                    u0,
	                    1.f - v0};
	renderer.DrawTexturedTriangles(m_Texture, vertices, 6, 1.f, 1.f, 1.f, false, alpha);
	float markerAlpha = std::max(0.55f, std::min(1.f, alpha + 0.35f));

	glEnable(GL_SCISSOR_TEST);
	glScissor(static_cast<int>(left),
	          static_cast<int>(windowHeight - top - height),
	          static_cast<int>(width),
	          static_cast<int>(height));

	for (const auto& marker : markers)
	{
		bool explored = IsExplored(marker.position);
		// Hide undiscovered landmarks, bosses, lakes and unreclaimed outposts in black fog-of-war.
		// Always show player (4), reclaimed settlements (0), active tracked signal (3), and custom pin (6).
		if (!explored && marker.kind != 0 && marker.kind != 3 && marker.kind != 4 && marker.kind != 6)
		{
			continue;
		}

		WorldPoint uv = Project(marker.position);
		float x = left + (uv.x - u0) / spanU * width;
		float y = top + (uv.z - v0) / spanV * height;
		if (x < left + 5.f || x > left + width - 5.f || y < top + 5.f || y > top + height - 5.f)
		{
			continue;
		}
		float sx = x - windowWidth * 0.5f;
		float sy = windowHeight * 0.5f - y;
		float red = 0.56f, green = 0.85f, blue = 0.82f;
		if (marker.kind == 1)
		{
			red = 0.25f;
			green = 0.72f;
			blue = 0.91f;
		}
		else if (marker.kind == 2)
		{
			red = 1.f;
			green = 0.35f;
			blue = 0.27f;
		}
		else if (marker.kind == 5)
		{
			red = 0.98f;
			green = 0.46f;
			blue = 0.28f;
		}
		else if (marker.kind == 3 || marker.kind == 4)
		{
			red = 1.f;
			green = 0.82f;
			blue = 0.32f;
		}
		else if (marker.kind == 6)
		{
			red = 0.34f;
			green = 0.96f;
			blue = 0.98f;
		}

		if (marker.kind == 4)
		{
			// Directional player arrow aligned 1:1 with WASD screen axes:
			//   +arrowX = Right (D), +arrowY = Up (W)
			float arrowX = (marker.facing.x - marker.facing.z) * MAP_INV_SQRT2;
			float arrowY = -(marker.facing.x + marker.facing.z) * MAP_INV_SQRT2;
			float flen = sqrtf(arrowX * arrowX + arrowY * arrowY);
			if (flen > 0.01f)
			{
				arrowX /= flen;
				arrowY /= flen;
			}
			else
			{
				arrowX = 0.f;
				arrowY = -1.f;
			}
			float px = -arrowY;
			float py = arrowX;
			renderer.DrawEllipse(sx, sy, 8.f, 8.f, 0.04f, 0.09f, 0.12f, 0.92f, 16);
			renderer.DrawSolidTriangle(sx + arrowX * 8.5f,
			                           sy + arrowY * 8.5f,
			                           sx - arrowX * 5.f + px * 5.2f,
			                           sy - arrowY * 5.f + py * 5.2f,
			                           sx - arrowX * 5.f - px * 5.2f,
			                           sy - arrowY * 5.f - py * 5.2f,
			                           red,
			                           green,
			                           blue,
			                           1.f);
			continue;
		}

		renderer.DrawEllipse(sx, sy, 7.f, 7.f, 0.04f, 0.09f, 0.12f, 0.92f, 16);
		if (marker.kind == 0)
		{
			renderer.DrawSprite(1, 0, sx, sy, labels ? 44.f : 26.f, labels ? 44.f : 26.f, false, markerAlpha);
			renderer.DrawSolidRect(sx, sy, 7.f, 7.f, red, green, blue, markerAlpha);
		}
		else if (marker.kind == 5)
		{
			renderer.DrawSprite(1, 0, sx, sy, labels ? 36.f : 22.f, labels ? 36.f : 22.f, false, 0.62f * markerAlpha);
			renderer.DrawSolidRect(sx, sy, 7.f, 7.f, red, green, blue, markerAlpha);
		}
		else if (marker.kind == 3)
		{
			if (!explored)
			{
				// Subtle pulsing signal ring for tracked objectives still inside unexplored black fog
				renderer.DrawEllipse(sx, sy, 13.f, 13.f, red, green, blue, 0.24f * markerAlpha, 20);
			}
			renderer.DrawSolidTriangle(
			    sx, sy + 5.f, sx - 5.f, sy - 4.f, sx + 5.f, sy - 4.f, red, green, blue, markerAlpha);
		}
		else if (marker.kind == 6)
		{
			renderer.DrawEllipse(sx, sy, 12.f, 12.f, red, green, blue, 0.28f * markerAlpha, 20);
			renderer.DrawSolidQuad(sx,
			                       sy + 6.5f,
			                       sx + 6.5f,
			                       sy,
			                       sx,
			                       sy - 6.5f,
			                       sx - 6.5f,
			                       sy,
			                       red,
			                       green,
			                       blue,
			                       markerAlpha);
		}
		else
		{
			renderer.DrawEllipse(sx, sy, 4.2f, 4.2f, red, green, blue, markerAlpha, 16);
		}

		if (marker.kind == 0 || marker.kind == 5 || (labels && (zoom >= 1.6f || marker.kind == 3 || marker.kind == 6)))
		{
			int size = labels ? 16 : 12;
			std::wstring text =
			    (!explored && marker.kind == 3) ? (L"미탐사 신호 · " + marker.label) : marker.label;
			float textWidth = font.Measure(text, size, true);
			float tx = x + 11.f;
			float labelScreenY = y;
			if (labels && (marker.kind == 0 || marker.kind == 5))
			{
				// Place settlement names centered above the settlement icon so nearby objective labels never collide
				tx = x - textWidth * 0.5f;
				labelScreenY = y - 26.f;
			}
			else if (labels && (marker.kind == 3 || marker.kind == 6))
			{
				tx = x + 12.f;
				labelScreenY = y + 14.f;
			}
			tx = std::max(left + 6.f, std::min(left + width - textWidth - 6.f, tx));
			labelScreenY = std::max(top + 16.f, std::min(top + height - 10.f, labelScreenY));
			float ty = windowHeight - labelScreenY - 5.f;
			if (labels)
			{
				float pillX = tx + textWidth * 0.5f - windowWidth * 0.5f;
				float pillY = windowHeight * 0.5f - labelScreenY + 1.f;
				renderer.DrawSolidRect(
				    pillX, pillY, textWidth + 12.f, 20.f, 0.03f, 0.06f, 0.09f, 0.80f * alpha);
			}
			font.Draw(renderer,
			          windowWidth,
			          windowHeight,
			          tx + 1.f,
			          ty - 1.f,
			          text,
			          0.02f,
			          0.04f,
			          0.05f,
			          size,
			          true);
			float tr = marker.kind == 6 ? 0.42f : (marker.kind == 3 ? 1.f : (marker.kind == 5 ? 0.98f : 0.92f));
			float tg = marker.kind == 6 ? 0.96f : (marker.kind == 3 ? 0.86f : (marker.kind == 5 ? 0.68f : 0.95f));
			float tb = marker.kind == 6 ? 1.f : (marker.kind == 3 ? 0.44f : (marker.kind == 5 ? 0.48f : 0.87f));
			font.Draw(renderer, windowWidth, windowHeight, tx, ty, text, tr, tg, tb, size, true);
		}
	}

	// Screen-aligned directional indicator matching WASD up axis
	float compassX = left + width - 38.f;
	float compassY = windowHeight - (top + 22.f);
	font.Draw(renderer, windowWidth, windowHeight, compassX, compassY, L"▲ W", 0.45f, 0.86f, 0.90f, 13, true);
	glDisable(GL_SCISSOR_TEST);
}
