#pragma once

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

#include "Dependencies\glew.h"

enum DrawCallCategory
{
	DRAW_CATEGORY_UNCATEGORIZED,
	DRAW_CATEGORY_TERRAIN,
	DRAW_CATEGORY_ENVIRONMENT,
	DRAW_CATEGORY_CHARACTER,
	DRAW_CATEGORY_ENEMY,
	DRAW_CATEGORY_ITEM,
	DRAW_CATEGORY_EFFECT,
	DRAW_CATEGORY_UI,
	DRAW_CATEGORY_POST_PROCESS,
	DRAW_CATEGORY_COUNT
};

struct RendererProfileSnapshot
{
	unsigned int drawCalls = 0;
	unsigned int externalDrawCalls = 0;
	unsigned int vertices = 0;
	unsigned int triangles = 0;
	unsigned int categoryDrawCalls[DRAW_CATEGORY_COUNT] = {0};
	double gpuFrameTimeMs = 0.0;
	bool gpuTimingAvailable = false;
};

class Renderer
{
  public:
	Renderer(int windowSizeX, int windowSizeY);
	~Renderer();

	bool IsInitialized() const;
	void Resize(int windowSizeX, int windowSizeY);
	void BeginScene();
	void PresentWorld(float timeSeconds, float damageFlash = 0.f);
	void FinishFrame();
	void EndScene(float timeSeconds);
	void DrawSolidRect(float x, float y, float width, float height, float r, float g, float b, float a);
	void DrawSolidTriangle(
	    float x1, float y1, float x2, float y2, float x3, float y3, float r, float g, float b, float a);
	void DrawSolidQuad(float x1,
	                   float y1,
	                   float x2,
	                   float y2,
	                   float x3,
	                   float y3,
	                   float x4,
	                   float y4,
	                   float r,
	                   float g,
	                   float b,
	                   float a);
	void DrawEllipse(float x,
	                 float y,
	                 float radiusX,
	                 float radiusY,
	                 float r,
	                 float g,
	                 float b,
	                 float a,
	                 int segments = 24);
	void DrawFireEffect(float x, float y, float width, float height, float timeSeconds);
	void DrawWaterEffect(float x, float y, float width, float height, float timeSeconds, bool purified);
	void SetDrawCallCategory(DrawCallCategory category);
	void RecordExternalDrawCall();
	void DrawIndexedTriangles(unsigned int indexCount);
	bool LoadFrontierArt();
	void DrawSprite(int atlas,
	                int frame,
	                float x,
	                float y,
	                float width,
	                float height,
	                bool mirror = false,
	                float alpha = 1.f,
	                float flash = 0.f);
	void DrawMeadow(float cameraX,
	                float cameraZ,
	                float time,
	                const float* townCenters,
	                const float* trail,
	                const float* townLit = nullptr);
	void DrawTexturedTriangles(unsigned int texture,
	                           const float* vertices,
	                           int vertexCount,
	                           float red = 1.f,
	                           float green = 1.f,
	                           float blue = 1.f,
	                           bool monochrome = false,
	                           float alpha = 1.f);
	unsigned int GetDrawCallCount() const;
	RendererProfileSnapshot GetProfileSnapshot() const;

  private:
	void Initialize(int windowSizeX, int windowSizeY);
	bool ReadFile(const char* filename, std::string* target);
	bool AddShader(GLuint ShaderProgram, const char* pShaderText, GLenum ShaderType);
	GLuint CompileShaders(const char* filenameVS, const char* filenameFS);
	void CreateVertexBufferObjects();
	bool CreateSceneFramebuffer();
	void DestroySceneFramebuffer();
	void InitializeGpuTiming();
	void BeginGpuFrame();
	void EndGpuFrame();
	void CollectGpuTimingResults();
	void GetGLPosition(float x, float y, float* newX, float* newY);
	void DrawVertices(const float* vertices,
	                  int vertexCount,
	                  float r,
	                  float g,
	                  float b,
	                  float a,
	                  GLenum mode = GL_TRIANGLES);
	void IssueDrawArrays(GLenum mode, GLint first, GLsizei count);
	void DrawEffect(
	    float x, float y, float width, float height, float timeSeconds, int effectType, float state);

	bool m_Initialized = false;

	unsigned int m_WindowSizeX = 0;
	unsigned int m_WindowSizeY = 0;

	GLuint m_VBORect = 0;
	GLuint m_VBODynamic = 0;
	GLuint m_SolidRectShader = 0;
	GLuint m_PostProcessShader = 0;
	GLuint m_EffectShader = 0;
	GLuint m_SpriteShader = 0;
	GLuint m_MeadowShader = 0;
	GLuint m_ArtTextures[5] = {0};
	GLuint m_ArtVerticesVBO = 0;
	float m_SpriteBaselines[5][16] = {};
	GLuint m_SceneFramebuffer = 0;
	GLuint m_SceneTexture = 0;
	GLuint m_SceneDepthBuffer = 0;
	GLuint m_ScreenQuadVBO = 0;
	GLuint m_EffectQuadVBO = 0;
	unsigned int m_DrawCallCount = 0;
	unsigned int m_ExternalDrawCallCount = 0;
	unsigned int m_VertexCount = 0;
	unsigned int m_TriangleCount = 0;
	unsigned int m_CategoryDrawCalls[DRAW_CATEGORY_COUNT] = {0};
	DrawCallCategory m_CurrentDrawCallCategory = DRAW_CATEGORY_UNCATEGORIZED;
	unsigned long long m_FrameCount = 0;
	static const int GPU_QUERY_COUNT = 4;
	GLuint m_GpuTimeQueries[GPU_QUERY_COUNT] = {0};
	bool m_GpuQueryPending[GPU_QUERY_COUNT] = {false};
	int m_ActiveGpuQuery = -1;
	bool m_GpuTimingSupported = false;
	bool m_GpuTimingAvailable = false;
	double m_LastGpuFrameTimeMs = 0.0;
};
