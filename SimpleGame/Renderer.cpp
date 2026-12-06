#include "stdafx.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Renderer.h"
#include <algorithm>
#include <climits>
#include <cstring>
#include <vector>
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

void Renderer::DrawIndexedTriangles(unsigned int indexCount)
{
	glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, NULL);
	++m_DrawCallCount;
	++m_CategoryDrawCalls[m_CurrentDrawCallCategory];
	m_VertexCount += indexCount;
	m_TriangleCount += indexCount / 3;
}

Renderer::Renderer(int windowSizeX, int windowSizeY)
{
	Initialize(windowSizeX, windowSizeY);
}

Renderer::~Renderer()
{
	glDeleteTextures(5, m_ArtTextures);
	if (m_ArtVerticesVBO != 0)
	{
		glDeleteBuffers(1, &m_ArtVerticesVBO);
	}
	if (m_SpriteShader != 0)
	{
		glDeleteProgram(m_SpriteShader);
	}
	if (m_MeadowShader != 0)
	{
		glDeleteProgram(m_MeadowShader);
	}
	if (m_GpuTimingSupported)
	{
		glDeleteQueries(GPU_QUERY_COUNT, m_GpuTimeQueries);
	}

	DestroySceneFramebuffer();
	if (m_VBORect != 0)
	{
		glDeleteBuffers(1, &m_VBORect);
	}
	if (m_VBODynamic != 0)
	{
		glDeleteBuffers(1, &m_VBODynamic);
	}
	if (m_ScreenQuadVBO != 0)
	{
		glDeleteBuffers(1, &m_ScreenQuadVBO);
	}
	if (m_EffectQuadVBO != 0)
	{
		glDeleteBuffers(1, &m_EffectQuadVBO);
	}
	if (m_SolidRectShader != 0)
	{
		glDeleteProgram(m_SolidRectShader);
	}
	if (m_PostProcessShader != 0)
	{
		glDeleteProgram(m_PostProcessShader);
	}
	if (m_EffectShader != 0)
	{
		glDeleteProgram(m_EffectShader);
	}
}

void Renderer::Initialize(int windowSizeX, int windowSizeY)
{
	m_WindowSizeX = windowSizeX;
	m_WindowSizeY = windowSizeY;
	m_SolidRectShader = CompileShaders("./Shaders/SolidRect.vs", "./Shaders/SolidRect.fs");
	m_PostProcessShader = CompileShaders("./Shaders/PostProcess.vs", "./Shaders/PostProcess.fs");
	m_EffectShader = CompileShaders("./Shaders/Effect.vs", "./Shaders/Effect.fs");
	m_SpriteShader = CompileShaders("./Shaders/Sprite.vs", "./Shaders/Sprite.fs");
	m_MeadowShader = CompileShaders("./Shaders/Effect.vs", "./Shaders/Meadow.fs");
	glGenBuffers(1, &m_ArtVerticesVBO);
	CreateVertexBufferObjects();
	bool framebufferReady = CreateSceneFramebuffer();
	InitializeGpuTiming();
	m_Initialized = m_SolidRectShader != 0 && m_PostProcessShader != 0 && m_EffectShader != 0 &&
	                m_VBORect != 0 && m_VBODynamic != 0 && m_ScreenQuadVBO != 0 && m_EffectQuadVBO != 0 &&
	                framebufferReady && m_SpriteShader != 0 && m_MeadowShader != 0;
}

bool Renderer::LoadFrontierArt()
{
	const wchar_t* paths[] = {L"Assets/Frontier2D/characters.png",
	                          L"Assets/Frontier2D/environment.png",
	                          L"Assets/Frontier2D/meadow.png",
	                          L"Assets/Frontier2D/cores.png",
	                          L"Assets/Frontier2D/player_dirs.png"};
	HRESULT comResult = CoInitializeEx(NULL, COINIT_MULTITHREADED);
	if (FAILED(comResult) && comResult != RPC_E_CHANGED_MODE)
	{
		return false;
	}
	bool loaded = true;
	for (int index = 0; index < 5 && loaded; ++index)
	{
		IWICImagingFactory* factory = NULL;
		IWICBitmapDecoder* decoder = NULL;
		IWICBitmapFrameDecode* frame = NULL;
		IWICFormatConverter* converter = NULL;
		HRESULT result =
		    CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
		if (SUCCEEDED(result))
		{
			result = factory->CreateDecoderFromFilename(
			    paths[index], NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
		}
		if (SUCCEEDED(result))
		{
			result = decoder->GetFrame(0, &frame);
		}
		if (SUCCEEDED(result))
		{
			result = factory->CreateFormatConverter(&converter);
		}
		if (SUCCEEDED(result))
		{
			result = converter->Initialize(frame,
			                               GUID_WICPixelFormat32bppRGBA,
			                               WICBitmapDitherTypeNone,
			                               NULL,
			                               0.0,
			                               WICBitmapPaletteTypeCustom);
		}
		UINT width = 0, height = 0;
		if (SUCCEEDED(result))
		{
			result = converter->GetSize(&width, &height);
		}
		if (SUCCEEDED(result) && width > 0 && height > 0 && width <= 4096 && height <= 4096)
		{
			std::vector<unsigned char> pixels(width * height * 4);
			result = converter->CopyPixels(NULL, width * 4, static_cast<UINT>(pixels.size()), pixels.data());
			if (SUCCEEDED(result))
			{
				if (index != 2)
				{
					for (int cell = 0; cell < 16; ++cell)
					{
						UINT x0 = width * (cell % 4) / 4;
						UINT x1 = width * (cell % 4 + 1) / 4;
						UINT y0 = height * (cell / 4) / 4;
						UINT y1 = height * (cell / 4 + 1) / 4;
						UINT foot = y0;
						for (UINT y = y0; y < y1; ++y)
						{
							UINT opaque = 0;
							for (UINT x = x0; x < x1; ++x)
							{
								opaque += pixels[(y * width + x) * 4 + 3] > 160 ? 1 : 0;
							}
							if (opaque > (x1 - x0) / 40)
							{
								foot = y + 1;
							}
						}
						m_SpriteBaselines[index][cell] = static_cast<float>(foot - y0) / (y1 - y0);
					}
				}
				glGenTextures(1, &m_ArtTextures[index]);
				glBindTexture(GL_TEXTURE_2D, m_ArtTextures[index]);
				glTexImage2D(
				    GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, index == 2 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, index == 2 ? GL_REPEAT : GL_CLAMP_TO_EDGE);
			}
		}
		loaded = SUCCEEDED(result) && m_ArtTextures[index] != 0;
		if (converter)
		{
			converter->Release();
		}
		if (frame)
		{
			frame->Release();
		}
		if (decoder)
		{
			decoder->Release();
		}
		if (factory)
		{
			factory->Release();
		}
	}
	if (SUCCEEDED(comResult))
	{
		CoUninitialize();
	}
	if (!loaded)
	{
		std::cerr << "[art] Failed to load frontier PNG atlases." << std::endl;
	}
	return loaded;
}

void Renderer::DrawSprite(
    int atlas, int frame, float x, float y, float width, float height, bool mirror, float alpha, float flash)
{
	if (atlas < 0 || atlas == 2 || atlas > 4 || frame < 0 || frame >= 16 || m_ArtTextures[atlas] == 0)
	{
		return;
	}
	glDisable(GL_DEPTH_TEST);
	glUseProgram(m_SpriteShader);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_ArtTextures[atlas]);
	glUniform1i(glGetUniformLocation(m_SpriteShader, "u_Atlas"), 0);
	glUniform1i(glGetUniformLocation(m_SpriteShader, "u_Monochrome"), 0);
	glUniform2f(glGetUniformLocation(m_SpriteShader, "u_Center"),
	            2.f * x / m_WindowSizeX,
	            2.f * (y + height * (m_SpriteBaselines[atlas][frame] - 0.5f)) / m_WindowSizeY);
	glUniform2f(
	    glGetUniformLocation(m_SpriteShader, "u_Size"), width / m_WindowSizeX, height / m_WindowSizeY);
	float u = static_cast<float>(frame % 4) * 0.25f;
	float v = static_cast<float>(frame / 4) * 0.25f;
	glUniform4f(glGetUniformLocation(m_SpriteShader, "u_UvRect"),
	            u + (mirror ? 0.25f - 0.0005f : 0.0005f),
	            v + 0.0005f,
	            mirror ? -0.249f : 0.249f,
	            0.249f);
	glUniform1f(glGetUniformLocation(m_SpriteShader, "u_Alpha"), alpha);
	glUniform1f(glGetUniformLocation(m_SpriteShader, "u_Flash"), flash);
	int position = glGetAttribLocation(m_SpriteShader, "a_Position");
	int uv = glGetAttribLocation(m_SpriteShader, "a_TexCoord");
	glBindBuffer(GL_ARRAY_BUFFER, m_ScreenQuadVBO);
	glEnableVertexAttribArray(position);
	glEnableVertexAttribArray(uv);
	glVertexAttribPointer(position, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, NULL);
	glVertexAttribPointer(
	    uv, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, reinterpret_cast<void*>(sizeof(float) * 2));
	IssueDrawArrays(GL_TRIANGLES, 0, 6);
	glDisableVertexAttribArray(position);
	glDisableVertexAttribArray(uv);
}

void Renderer::DrawMeadow(float cameraX,
                          float cameraZ,
                          float time,
                          const float* townCenters,
                          const float* trail,
                          const float* townLit)
{
	static const float DEFAULT_LIT[5] = {1.f, 0.f, 0.f, 0.f, 0.f};
	glDisable(GL_DEPTH_TEST);
	glUseProgram(m_MeadowShader);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_ArtTextures[2]);
	glUniform1i(glGetUniformLocation(m_MeadowShader, "u_Grass"), 0);
	glUniform2f(glGetUniformLocation(m_MeadowShader, "u_Camera"), cameraX, cameraZ);
	glUniform2f(glGetUniformLocation(m_MeadowShader, "u_Resolution"),
	            static_cast<float>(m_WindowSizeX),
	            static_cast<float>(m_WindowSizeY));
	glUniform2f(glGetUniformLocation(m_MeadowShader, "u_Center"), 0.f, 0.f);
	glUniform2f(glGetUniformLocation(m_MeadowShader, "u_Size"), 1.f, 1.f);
	glUniform2fv(glGetUniformLocation(m_MeadowShader, "u_Trail"), 5, trail);
	glUniform2fv(glGetUniformLocation(m_MeadowShader, "u_Towns"), 5, townCenters);
	glUniform1fv(glGetUniformLocation(m_MeadowShader, "u_TownLit"), 5, townLit ? townLit : DEFAULT_LIT);
	glUniform1f(glGetUniformLocation(m_MeadowShader, "u_Time"), time);
	int position = glGetAttribLocation(m_MeadowShader, "a_Position");
	int uv = glGetAttribLocation(m_MeadowShader, "a_TexCoord");
	glBindBuffer(GL_ARRAY_BUFFER, m_ScreenQuadVBO);
	glEnableVertexAttribArray(position);
	glEnableVertexAttribArray(uv);
	glVertexAttribPointer(position, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, NULL);
	glVertexAttribPointer(
	    uv, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, reinterpret_cast<void*>(sizeof(float) * 2));
	IssueDrawArrays(GL_TRIANGLES, 0, 6);
	glDisableVertexAttribArray(position);
	glDisableVertexAttribArray(uv);
}

void Renderer::DrawTexturedTriangles(unsigned int texture,
                                     const float* vertices,
                                     int vertexCount,
                                     float red,
                                     float green,
                                     float blue,
                                     bool monochrome,
                                     float alpha)
{
	glDisable(GL_DEPTH_TEST);
	glUseProgram(m_SpriteShader);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, texture);
	glUniform1i(glGetUniformLocation(m_SpriteShader, "u_Atlas"), 0);
	glUniform1i(glGetUniformLocation(m_SpriteShader, "u_Monochrome"), monochrome ? 1 : 0);
	glUniform3f(glGetUniformLocation(m_SpriteShader, "u_Color"), red, green, blue);
	glUniform2f(glGetUniformLocation(m_SpriteShader, "u_Center"), 0.f, 0.f);
	glUniform2f(glGetUniformLocation(m_SpriteShader, "u_Size"), 1.f, 1.f);
	glUniform4f(glGetUniformLocation(m_SpriteShader, "u_UvRect"), 0.f, 0.f, 1.f, 1.f);
	glUniform1f(glGetUniformLocation(m_SpriteShader, "u_Alpha"), alpha);
	glUniform1f(glGetUniformLocation(m_SpriteShader, "u_Flash"), 0.f);
	int position = glGetAttribLocation(m_SpriteShader, "a_Position");
	int uv = glGetAttribLocation(m_SpriteShader, "a_TexCoord");
	glBindBuffer(GL_ARRAY_BUFFER, m_ArtVerticesVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(float) * vertexCount * 4, vertices, GL_STREAM_DRAW);
	glEnableVertexAttribArray(position);
	glEnableVertexAttribArray(uv);
	glVertexAttribPointer(position, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, NULL);
	glVertexAttribPointer(
	    uv, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, reinterpret_cast<void*>(sizeof(float) * 2));
	IssueDrawArrays(GL_TRIANGLES, 0, vertexCount);
	glDisableVertexAttribArray(position);
	glDisableVertexAttribArray(uv);
}

bool Renderer::IsInitialized() const
{
	return m_Initialized;
}

void Renderer::CreateVertexBufferObjects()
{
	float rect[] = {-1.f / m_WindowSizeX,
	                -1.f / m_WindowSizeY,
	                0.f,
	                -1.f / m_WindowSizeX,
	                1.f / m_WindowSizeY,
	                0.f,
	                1.f / m_WindowSizeX,
	                1.f / m_WindowSizeY,
	                0.f,
	                -1.f / m_WindowSizeX,
	                -1.f / m_WindowSizeY,
	                0.f,
	                1.f / m_WindowSizeX,
	                1.f / m_WindowSizeY,
	                0.f,
	                1.f / m_WindowSizeX,
	                -1.f / m_WindowSizeY,
	                0.f};
	glGenBuffers(1, &m_VBORect);
	glBindBuffer(GL_ARRAY_BUFFER, m_VBORect);
	glBufferData(GL_ARRAY_BUFFER, sizeof(rect), rect, GL_STATIC_DRAW);
	glGenBuffers(1, &m_VBODynamic);
	glBindBuffer(GL_ARRAY_BUFFER, m_VBODynamic);
	glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 18, NULL, GL_DYNAMIC_DRAW);

	float screenQuad[] = {-1.f,
	                      -1.f,
	                      0.f,
	                      0.f,
	                      1.f,
	                      -1.f,
	                      1.f,
	                      0.f,
	                      1.f,
	                      1.f,
	                      1.f,
	                      1.f,
	                      -1.f,
	                      -1.f,
	                      0.f,
	                      0.f,
	                      1.f,
	                      1.f,
	                      1.f,
	                      1.f,
	                      -1.f,
	                      1.f,
	                      0.f,
	                      1.f};
	glGenBuffers(1, &m_ScreenQuadVBO);
	glBindBuffer(GL_ARRAY_BUFFER, m_ScreenQuadVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(screenQuad), screenQuad, GL_STATIC_DRAW);

	glGenBuffers(1, &m_EffectQuadVBO);
	glBindBuffer(GL_ARRAY_BUFFER, m_EffectQuadVBO);
	glBufferData(GL_ARRAY_BUFFER, sizeof(screenQuad), screenQuad, GL_STATIC_DRAW);
}

bool Renderer::CreateSceneFramebuffer()
{
	DestroySceneFramebuffer();
	glGenFramebuffers(1, &m_SceneFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, m_SceneFramebuffer);

	glGenTextures(1, &m_SceneTexture);
	glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
	glTexImage2D(
	    GL_TEXTURE_2D, 0, GL_RGBA8, m_WindowSizeX, m_WindowSizeY, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_SceneTexture, 0);

	glGenRenderbuffers(1, &m_SceneDepthBuffer);
	glBindRenderbuffer(GL_RENDERBUFFER, m_SceneDepthBuffer);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, m_WindowSizeX, m_WindowSizeY);
	glFramebufferRenderbuffer(
	    GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_SceneDepthBuffer);

	bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return complete;
}

void Renderer::DestroySceneFramebuffer()
{
	if (m_SceneDepthBuffer != 0)
	{
		glDeleteRenderbuffers(1, &m_SceneDepthBuffer);
	}
	if (m_SceneTexture != 0)
	{
		glDeleteTextures(1, &m_SceneTexture);
	}
	if (m_SceneFramebuffer != 0)
	{
		glDeleteFramebuffers(1, &m_SceneFramebuffer);
	}
	m_SceneDepthBuffer = 0;
	m_SceneTexture = 0;
	m_SceneFramebuffer = 0;
}

bool Renderer::AddShader(GLuint program, const char* source, GLenum type)
{
	GLuint shader = glCreateShader(type);
	if (shader == 0)
	{
		return false;
	}
	size_t sourceLength = strlen(source);
	if (sourceLength > INT_MAX)
	{
		glDeleteShader(shader);
		return false;
	}
	const GLchar* sources[] = {source};
	GLint lengths[] = {static_cast<GLint>(sourceLength)};
	glShaderSource(shader, 1, sources, lengths);
	glCompileShader(shader);
	GLint success = GL_FALSE;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
	if (success == GL_FALSE)
	{
		GLchar log[1024] = {0};
		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		std::cerr << "셰이더 컴파일 오류: " << log << std::endl;
		glDeleteShader(shader);
		return false;
	}
	glAttachShader(program, shader);
	glDeleteShader(shader);
	return true;
}

bool Renderer::ReadFile(const char* filename, std::string* target)
{
	std::ifstream file(filename);
	if (!file)
	{
		std::cerr << filename << " 파일을 불러오지 못했습니다." << std::endl;
		return false;
	}
	std::string line;
	while (getline(file, line))
	{
		target->append(line);
		target->append("\n");
	}
	return true;
}

GLuint Renderer::CompileShaders(const char* vertexFile, const char* fragmentFile)
{
	std::string vertexSource;
	std::string fragmentSource;
	if (!ReadFile(vertexFile, &vertexSource) || !ReadFile(fragmentFile, &fragmentSource))
	{
		return 0;
	}
	GLuint program = glCreateProgram();
	if (program == 0)
	{
		return 0;
	}
	if (!AddShader(program, vertexSource.c_str(), GL_VERTEX_SHADER) ||
	    !AddShader(program, fragmentSource.c_str(), GL_FRAGMENT_SHADER))
	{
		glDeleteProgram(program);
		return 0;
	}
	glLinkProgram(program);
	GLint success = GL_FALSE;
	glGetProgramiv(program, GL_LINK_STATUS, &success);
	if (success == GL_FALSE)
	{
		GLchar log[1024] = {0};
		glGetProgramInfoLog(program, sizeof(log), NULL, log);
		std::cerr << "셰이더 연결 오류: " << log << std::endl;
		glDeleteProgram(program);
		return 0;
	}
	return program;
}

void Renderer::Resize(int windowSizeX, int windowSizeY)
{
	if (windowSizeX <= 0 || windowSizeY <= 0)
	{
		return;
	}
	m_WindowSizeX = windowSizeX;
	m_WindowSizeY = windowSizeY;
	float rect[] = {-1.f / m_WindowSizeX,
	                -1.f / m_WindowSizeY,
	                0.f,
	                -1.f / m_WindowSizeX,
	                1.f / m_WindowSizeY,
	                0.f,
	                1.f / m_WindowSizeX,
	                1.f / m_WindowSizeY,
	                0.f,
	                -1.f / m_WindowSizeX,
	                -1.f / m_WindowSizeY,
	                0.f,
	                1.f / m_WindowSizeX,
	                1.f / m_WindowSizeY,
	                0.f,
	                1.f / m_WindowSizeX,
	                -1.f / m_WindowSizeY,
	                0.f};
	glBindBuffer(GL_ARRAY_BUFFER, m_VBORect);
	glBufferData(GL_ARRAY_BUFFER, sizeof(rect), rect, GL_STATIC_DRAW);
	CreateSceneFramebuffer();
}

void Renderer::BeginScene()
{
	m_DrawCallCount = 0;
	m_ExternalDrawCallCount = 0;
	m_VertexCount = 0;
	m_TriangleCount = 0;
	memset(m_CategoryDrawCalls, 0, sizeof(m_CategoryDrawCalls));
	m_CurrentDrawCallCategory = DRAW_CATEGORY_UNCATEGORIZED;
	CollectGpuTimingResults();
	BeginGpuFrame();
	glBindFramebuffer(GL_FRAMEBUFFER, m_SceneFramebuffer);
	glViewport(0, 0, m_WindowSizeX, m_WindowSizeY);
}

void Renderer::PresentWorld(float timeSeconds, float damageFlash)
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, m_WindowSizeX, m_WindowSizeY);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	glClear(GL_COLOR_BUFFER_BIT);
	glUseProgram(m_PostProcessShader);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
	glUniform1i(glGetUniformLocation(m_PostProcessShader, "u_Scene"), 0);
	glUniform1f(glGetUniformLocation(m_PostProcessShader, "u_Time"), timeSeconds);
	glUniform2f(glGetUniformLocation(m_PostProcessShader, "u_Resolution"),
	            static_cast<float>(m_WindowSizeX),
	            static_cast<float>(m_WindowSizeY));
	glUniform1f(glGetUniformLocation(m_PostProcessShader, "u_DamageFlash"), damageFlash);

	int position = glGetAttribLocation(m_PostProcessShader, "a_Position");
	int texCoord = glGetAttribLocation(m_PostProcessShader, "a_TexCoord");
	glBindBuffer(GL_ARRAY_BUFFER, m_ScreenQuadVBO);
	glEnableVertexAttribArray(position);
	glEnableVertexAttribArray(texCoord);
	glVertexAttribPointer(position, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, 0);
	glVertexAttribPointer(
	    texCoord, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, reinterpret_cast<void*>(sizeof(float) * 2));
	SetDrawCallCategory(DRAW_CATEGORY_POST_PROCESS);
	IssueDrawArrays(GL_TRIANGLES, 0, 6);
	glDisableVertexAttribArray(position);
	glDisableVertexAttribArray(texCoord);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Renderer::FinishFrame()
{
	EndGpuFrame();
	++m_FrameCount;
	std::cout << "\rFrame " << m_FrameCount << " | Draw Calls: " << m_DrawCallCount << "   " << std::flush;
}

void Renderer::EndScene(float timeSeconds)
{
	PresentWorld(timeSeconds, 0.f);
	FinishFrame();
}

void Renderer::DrawSolidRect(float x, float y, float width, float height, float r, float g, float b, float a)
{
	float glX = 0.f;
	float glY = 0.f;
	GetGLPosition(x, y, &glX, &glY);
	glUseProgram(m_SolidRectShader);
	glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Trans"), glX, glY, width, height);
	glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Color"), r, g, b, a);
	int position = glGetAttribLocation(m_SolidRectShader, "a_Position");
	glEnableVertexAttribArray(position);
	glBindBuffer(GL_ARRAY_BUFFER, m_VBORect);
	glVertexAttribPointer(position, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 3, 0);
	IssueDrawArrays(GL_TRIANGLES, 0, 6);
	glDisableVertexAttribArray(position);
}

void Renderer::DrawVertices(
    const float* vertices, int vertexCount, float r, float g, float b, float a, GLenum mode)
{
	glUseProgram(m_SolidRectShader);
	glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Trans"), 0.f, 0.f, 1.f, 1.f);
	glUniform4f(glGetUniformLocation(m_SolidRectShader, "u_Color"), r, g, b, a);
	int position = glGetAttribLocation(m_SolidRectShader, "a_Position");
	glEnableVertexAttribArray(position);
	glBindBuffer(GL_ARRAY_BUFFER, m_VBODynamic);
	glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 3 * vertexCount, vertices, GL_DYNAMIC_DRAW);
	glVertexAttribPointer(position, 3, GL_FLOAT, GL_FALSE, sizeof(float) * 3, 0);
	IssueDrawArrays(mode, 0, vertexCount);
	glDisableVertexAttribArray(position);
}

void Renderer::DrawSolidTriangle(
    float x1, float y1, float x2, float y2, float x3, float y3, float r, float g, float b, float a)
{
	float vertices[] = {x1 * 2.f / m_WindowSizeX,
	                    y1 * 2.f / m_WindowSizeY,
	                    0.f,
	                    x2 * 2.f / m_WindowSizeX,
	                    y2 * 2.f / m_WindowSizeY,
	                    0.f,
	                    x3 * 2.f / m_WindowSizeX,
	                    y3 * 2.f / m_WindowSizeY,
	                    0.f};
	DrawVertices(vertices, 3, r, g, b, a);
}

void Renderer::DrawSolidQuad(float x1,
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
                             float a)
{
	float vertices[] = {x1 * 2.f / m_WindowSizeX,
	                    y1 * 2.f / m_WindowSizeY,
	                    0.f,
	                    x2 * 2.f / m_WindowSizeX,
	                    y2 * 2.f / m_WindowSizeY,
	                    0.f,
	                    x3 * 2.f / m_WindowSizeX,
	                    y3 * 2.f / m_WindowSizeY,
	                    0.f,
	                    x1 * 2.f / m_WindowSizeX,
	                    y1 * 2.f / m_WindowSizeY,
	                    0.f,
	                    x3 * 2.f / m_WindowSizeX,
	                    y3 * 2.f / m_WindowSizeY,
	                    0.f,
	                    x4 * 2.f / m_WindowSizeX,
	                    y4 * 2.f / m_WindowSizeY,
	                    0.f};
	DrawVertices(vertices, 6, r, g, b, a);
}

void Renderer::DrawEllipse(
    float x, float y, float radiusX, float radiusY, float r, float g, float b, float a, int segments)
{
	if (segments < 8)
	{
		segments = 8;
	}

	const float pi = 3.14159265359f;
	std::vector<float> vertices;
	vertices.reserve(static_cast<size_t>(segments + 2) * 3);
	vertices.push_back(x * 2.f / m_WindowSizeX);
	vertices.push_back(y * 2.f / m_WindowSizeY);
	vertices.push_back(0.f);

	for (int index = 0; index <= segments; ++index)
	{
		float angle = static_cast<float>(index) * 2.f * pi / segments;
		vertices.push_back((x + cosf(angle) * radiusX) * 2.f / m_WindowSizeX);
		vertices.push_back((y + sinf(angle) * radiusY) * 2.f / m_WindowSizeY);
		vertices.push_back(0.f);
	}

	DrawVertices(vertices.data(), static_cast<int>(vertices.size() / 3), r, g, b, a, GL_TRIANGLE_FAN);
}

void Renderer::DrawFireEffect(float x, float y, float width, float height, float timeSeconds)
{
	DrawEffect(x, y, width, height, timeSeconds, 0, 0.f);
}

void Renderer::DrawWaterEffect(float x, float y, float width, float height, float timeSeconds, bool purified)
{
	DrawEffect(x, y, width, height, timeSeconds, 1, purified ? 1.f : 0.f);
}

void Renderer::DrawEffect(
    float x, float y, float width, float height, float timeSeconds, int effectType, float state)
{
	glUseProgram(m_EffectShader);
	glUniform2f(
	    glGetUniformLocation(m_EffectShader, "u_Center"), x * 2.f / m_WindowSizeX, y * 2.f / m_WindowSizeY);
	glUniform2f(
	    glGetUniformLocation(m_EffectShader, "u_Size"), width / m_WindowSizeX, height / m_WindowSizeY);
	glUniform1f(glGetUniformLocation(m_EffectShader, "u_Time"), timeSeconds);
	glUniform1i(glGetUniformLocation(m_EffectShader, "u_EffectType"), effectType);
	glUniform1f(glGetUniformLocation(m_EffectShader, "u_State"), state);

	int position = glGetAttribLocation(m_EffectShader, "a_Position");
	int texCoord = glGetAttribLocation(m_EffectShader, "a_TexCoord");
	glBindBuffer(GL_ARRAY_BUFFER, m_EffectQuadVBO);
	glEnableVertexAttribArray(position);
	glEnableVertexAttribArray(texCoord);
	glVertexAttribPointer(position, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, 0);
	glVertexAttribPointer(
	    texCoord, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, reinterpret_cast<void*>(sizeof(float) * 2));
	IssueDrawArrays(GL_TRIANGLES, 0, 6);
	glDisableVertexAttribArray(position);
	glDisableVertexAttribArray(texCoord);
}

void Renderer::IssueDrawArrays(GLenum mode, GLint first, GLsizei count)
{
	glDrawArrays(mode, first, count);
	++m_DrawCallCount;
	++m_CategoryDrawCalls[m_CurrentDrawCallCategory];
	m_VertexCount += static_cast<unsigned int>(std::max(0, count));

	if (mode == GL_TRIANGLES)
	{
		m_TriangleCount += static_cast<unsigned int>(std::max(0, count / 3));
	}
	else if (mode == GL_TRIANGLE_STRIP || mode == GL_TRIANGLE_FAN)
	{
		m_TriangleCount += static_cast<unsigned int>(std::max(0, count - 2));
	}
}

void Renderer::SetDrawCallCategory(DrawCallCategory category)
{
	if (category < DRAW_CATEGORY_UNCATEGORIZED || category >= DRAW_CATEGORY_COUNT)
	{
		m_CurrentDrawCallCategory = DRAW_CATEGORY_UNCATEGORIZED;
		return;
	}

	m_CurrentDrawCallCategory = category;
}

void Renderer::RecordExternalDrawCall()
{
	++m_DrawCallCount;
	++m_ExternalDrawCallCount;
	++m_CategoryDrawCalls[m_CurrentDrawCallCategory];
}

unsigned int Renderer::GetDrawCallCount() const
{
	return m_DrawCallCount;
}

RendererProfileSnapshot Renderer::GetProfileSnapshot() const
{
	RendererProfileSnapshot snapshot;
	snapshot.drawCalls = m_DrawCallCount;
	snapshot.externalDrawCalls = m_ExternalDrawCallCount;
	snapshot.vertices = m_VertexCount;
	snapshot.triangles = m_TriangleCount;
	snapshot.gpuFrameTimeMs = m_LastGpuFrameTimeMs;
	snapshot.gpuTimingAvailable = m_GpuTimingAvailable;

	for (int index = 0; index < DRAW_CATEGORY_COUNT; ++index)
	{
		snapshot.categoryDrawCalls[index] = m_CategoryDrawCalls[index];
	}

	return snapshot;
}

void Renderer::InitializeGpuTiming()
{
	m_GpuTimingSupported = (GLEW_VERSION_3_3 || GLEW_ARB_timer_query) && glGetQueryObjectui64v != NULL;

	if (m_GpuTimingSupported)
	{
		glGenQueries(GPU_QUERY_COUNT, m_GpuTimeQueries);
	}
}

void Renderer::CollectGpuTimingResults()
{
	if (!m_GpuTimingSupported)
	{
		return;
	}

	for (int index = 0; index < GPU_QUERY_COUNT; ++index)
	{
		if (!m_GpuQueryPending[index])
		{
			continue;
		}

		GLint resultAvailable = GL_FALSE;
		glGetQueryObjectiv(m_GpuTimeQueries[index], GL_QUERY_RESULT_AVAILABLE, &resultAvailable);

		if (resultAvailable == GL_FALSE)
		{
			continue;
		}

		GLuint64 elapsedNanoseconds = 0;
		glGetQueryObjectui64v(m_GpuTimeQueries[index], GL_QUERY_RESULT, &elapsedNanoseconds);
		m_LastGpuFrameTimeMs = static_cast<double>(elapsedNanoseconds) / 1000000.0;
		m_GpuTimingAvailable = true;
		m_GpuQueryPending[index] = false;
	}
}

void Renderer::BeginGpuFrame()
{
	m_ActiveGpuQuery = -1;

	if (!m_GpuTimingSupported)
	{
		return;
	}

	for (int index = 0; index < GPU_QUERY_COUNT; ++index)
	{
		if (!m_GpuQueryPending[index])
		{
			m_ActiveGpuQuery = index;
			glBeginQuery(GL_TIME_ELAPSED, m_GpuTimeQueries[index]);
			return;
		}
	}
}

void Renderer::EndGpuFrame()
{
	if (m_ActiveGpuQuery < 0)
	{
		return;
	}

	glEndQuery(GL_TIME_ELAPSED);
	m_GpuQueryPending[m_ActiveGpuQuery] = true;
	m_ActiveGpuQuery = -1;
}

void Renderer::GetGLPosition(float x, float y, float* newX, float* newY)
{
	*newX = x * 2.f / m_WindowSizeX;
	*newY = y * 2.f / m_WindowSizeY;
}
