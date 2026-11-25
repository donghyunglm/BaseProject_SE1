#pragma once

#include <memory>
#include <string>
#include "Actor.h"

class Renderer;

// Owns GLB resources once; each actor holds only an asset key and playback state.
class MeshAssets
{
  public:
	MeshAssets();
	~MeshAssets();
	bool Initialize(const std::string& root);
	void Shutdown();
	void Draw(Renderer& renderer,
	          const Actor& actor,
	          float cameraX,
	          float cameraZ,
	          int width,
	          int height,
	          float time,
	          const std::string& clip = "idle",
	          float yaw = 0.f,
	          float playbackRate = 1.f,
	          float flash = 0.f,
	          float triggerTime = -1.f);
	size_t LoadedModelCount() const;

  private:
	struct Implementation;
	std::unique_ptr<Implementation> m_Impl;
};
