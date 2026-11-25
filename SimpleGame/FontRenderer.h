#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <map>
#include <string>
#include "Dependencies/glew.h"

class Renderer;
class PerformanceProfiler;

class FontRenderer
{
  public:
	bool Initialize(PerformanceProfiler& profiler);
	void Shutdown();
	float Measure(const std::wstring& text, int size = 18, bool bold = false);
	void Draw(Renderer& renderer,
	          int windowWidth,
	          int windowHeight,
	          float x,
	          float baseline,
	          const std::wstring& text,
	          float red,
	          float green,
	          float blue,
	          int size = 18,
	          bool bold = false);

  private:
	struct Glyph
	{
		int x = 0, y = 0, width = 0, height = 0, bearingX = 0, bearingY = 0, advance = 0;
	};

	const Glyph& GetGlyph(wchar_t character, int size, bool bold);
	std::map<unsigned long long, Glyph> m_Glyphs;
	std::map<int, HFONT> m_Fonts;
	HDC m_DC = NULL;
	HGDIOBJ m_OriginalFont = NULL;
	GLuint m_Atlas = 0;
	PerformanceProfiler* m_Profiler = NULL;
	int m_PenX = 2, m_PenY = 2, m_RowHeight = 0;
	bool m_RegularLoaded = false, m_BoldLoaded = false;
	static const int ATLAS_SIZE = 2048;
};
