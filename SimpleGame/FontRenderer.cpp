#include "stdafx.h"
#include "FontRenderer.h"
#include "Renderer.h"
#include "PerformanceProfiler.h"
#include <algorithm>
#include <iostream>
#include <vector>

bool FontRenderer::Initialize(PerformanceProfiler& profiler)
{
	m_Profiler = &profiler;
	m_RegularLoaded = AddFontResourceExW(L"Assets/Fonts/Pretendard-Regular.otf", FR_PRIVATE, NULL) > 0;
	m_BoldLoaded = AddFontResourceExW(L"Assets/Fonts/Pretendard-Bold.otf", FR_PRIVATE, NULL) > 0;
	if (!m_RegularLoaded || !m_BoldLoaded)
	{
		std::cerr << "[font] Pretendard font resources unavailable." << std::endl;
		Shutdown();
		return false;
	}
	m_DC = CreateCompatibleDC(NULL);
	if (!m_DC)
	{
		Shutdown();
		return false;
	}
	m_OriginalFont = GetCurrentObject(m_DC, OBJ_FONT);
	std::vector<unsigned char> empty(ATLAS_SIZE * ATLAS_SIZE, 0);
	glGenTextures(1, &m_Atlas);
	glBindTexture(GL_TEXTURE_2D, m_Atlas);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ATLAS_SIZE, ATLAS_SIZE, 0, GL_RED, GL_UNSIGNED_BYTE, empty.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	if (!m_Atlas || GetGlyph(L'한', 18, false).width == 0)
	{
		std::cerr << "[font] Failed to rasterize Korean glyphs." << std::endl;
		Shutdown();
		return false;
	}
	return true;
}

void FontRenderer::Shutdown()
{
	if (m_DC && m_OriginalFont)
	{
		SelectObject(m_DC, m_OriginalFont);
	}
	for (const auto& font : m_Fonts)
	{
		DeleteObject(font.second);
	}
	m_Fonts.clear();
	m_Glyphs.clear();
	if (m_DC)
	{
		DeleteDC(m_DC);
	}
	m_DC = NULL;
	if (m_Atlas)
	{
		glDeleteTextures(1, &m_Atlas);
	}
	m_Atlas = 0;
	if (m_RegularLoaded)
	{
		RemoveFontResourceExW(L"Assets/Fonts/Pretendard-Regular.otf", FR_PRIVATE, NULL);
	}
	if (m_BoldLoaded)
	{
		RemoveFontResourceExW(L"Assets/Fonts/Pretendard-Bold.otf", FR_PRIVATE, NULL);
	}
	m_RegularLoaded = false;
	m_BoldLoaded = false;
}

const FontRenderer::Glyph& FontRenderer::GetGlyph(wchar_t character, int size, bool bold)
{
	unsigned long long key = static_cast<unsigned long long>(size * 2 + (bold ? 1 : 0)) * 65536 + character;
	auto cached = m_Glyphs.find(key);
	if (cached != m_Glyphs.end())
	{
		return cached->second;
	}
	int fontKey = size * 2 + (bold ? 1 : 0);
	if (m_Fonts.find(fontKey) == m_Fonts.end())
	{
		m_Fonts[fontKey] = CreateFontW(-size,
		                               0,
		                               0,
		                               0,
		                               bold ? FW_BOLD : FW_NORMAL,
		                               FALSE,
		                               FALSE,
		                               FALSE,
		                               DEFAULT_CHARSET,
		                               OUT_TT_PRECIS,
		                               CLIP_DEFAULT_PRECIS,
		                               ANTIALIASED_QUALITY,
		                               DEFAULT_PITCH | FF_DONTCARE,
		                               L"Pretendard");
	}
	SelectObject(m_DC, m_Fonts[fontKey]);
	MAT2 matrix = {};
	matrix.eM11.value = 1;
	matrix.eM22.value = 1;
	GLYPHMETRICS metrics = {};
	DWORD bytes = GetGlyphOutlineW(m_DC, character, GGO_GRAY8_BITMAP, &metrics, 0, NULL, &matrix);
	Glyph glyph;
	glyph.advance = metrics.gmCellIncX;
	if (bytes == GDI_ERROR)
	{
		glyph.advance = size / 2;
		return m_Glyphs.emplace(key, glyph).first->second;
	}
	glyph.width = metrics.gmBlackBoxX;
	glyph.height = metrics.gmBlackBoxY;
	glyph.bearingX = metrics.gmptGlyphOrigin.x;
	glyph.bearingY = metrics.gmptGlyphOrigin.y;
	if (bytes > 0 && glyph.width > 0 && glyph.height > 0)
	{
		if (m_PenX + glyph.width + 2 >= ATLAS_SIZE)
		{
			m_PenX = 2;
			m_PenY += m_RowHeight + 3;
			m_RowHeight = 0;
		}
		if (m_PenY + glyph.height + 2 >= ATLAS_SIZE)
		{
			glyph.width = 0;
			glyph.height = 0;
			return m_Glyphs.emplace(key, glyph).first->second;
		}
		std::vector<unsigned char> source(bytes);
		GetGlyphOutlineW(m_DC, character, GGO_GRAY8_BITMAP, &metrics, bytes, source.data(), &matrix);
		std::vector<unsigned char> coverage(glyph.width * glyph.height);
		int pitch = (glyph.width + 3) & ~3;
		for (int y = 0; y < glyph.height; ++y)
		{
			for (int x = 0; x < glyph.width; ++x)
			{
				coverage[y * glyph.width + x] = static_cast<unsigned char>(source[y * pitch + x] * 255 / 64);
			}
		}
		glyph.x = m_PenX;
		glyph.y = m_PenY;
		glBindTexture(GL_TEXTURE_2D, m_Atlas);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexSubImage2D(GL_TEXTURE_2D,
		                0,
		                glyph.x,
		                glyph.y,
		                glyph.width,
		                glyph.height,
		                GL_RED,
		                GL_UNSIGNED_BYTE,
		                coverage.data());
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
		m_PenX += glyph.width + 3;
		m_RowHeight = std::max(m_RowHeight, glyph.height);
	}
	return m_Glyphs.emplace(key, glyph).first->second;
}

float FontRenderer::Measure(const std::wstring& text, int size, bool bold)
{
	if (!m_DC)
	{
		return 0.f;
	}
	ScopedPerformanceStage fontStage(*m_Profiler, PERFORMANCE_STAGE_FONT_RENDER);
	float width = 0.f;
	for (wchar_t character : text)
	{
		width += GetGlyph(character, size, bold).advance;
	}
	return width;
}

void FontRenderer::Draw(Renderer& renderer,
                        int windowWidth,
                        int windowHeight,
                        float x,
                        float baseline,
                        const std::wstring& text,
                        float red,
                        float green,
                        float blue,
                        int size,
                        bool bold)
{
	if (!m_Atlas || !m_DC)
	{
		return;
	}
	ScopedPerformanceStage fontStage(*m_Profiler, PERFORMANCE_STAGE_FONT_RENDER);
	std::vector<float> vertices;
	vertices.reserve(text.size() * 24);
	for (wchar_t character : text)
	{
		const Glyph& glyph = GetGlyph(character, size, bold);
		if (glyph.width > 0 && glyph.height > 0)
		{
			float left = (x + glyph.bearingX) * 2.f / windowWidth - 1.f;
			float top = (baseline + glyph.bearingY) * 2.f / windowHeight - 1.f;
			float right = left + glyph.width * 2.f / windowWidth;
			float bottom = top - glyph.height * 2.f / windowHeight;
			float u0 = static_cast<float>(glyph.x) / ATLAS_SIZE;
			float v0 = 1.f - static_cast<float>(glyph.y) / ATLAS_SIZE;
			float u1 = static_cast<float>(glyph.x + glyph.width) / ATLAS_SIZE;
			float v1 = 1.f - static_cast<float>(glyph.y + glyph.height) / ATLAS_SIZE;
			float quad[] = {left,
			                bottom,
			                u0,
			                v1,
			                right,
			                bottom,
			                u1,
			                v1,
			                right,
			                top,
			                u1,
			                v0,
			                left,
			                bottom,
			                u0,
			                v1,
			                right,
			                top,
			                u1,
			                v0,
			                left,
			                top,
			                u0,
			                v0};
			vertices.insert(vertices.end(), quad, quad + 24);
		}
		x += glyph.advance;
	}
	if (!vertices.empty())
	{
		renderer.DrawTexturedTriangles(
		    m_Atlas, vertices.data(), static_cast<int>(vertices.size() / 4), red, green, blue, true);
	}
}
