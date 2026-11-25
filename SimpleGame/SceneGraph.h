#pragma once

#include <memory>
#include <string>
#include <vector>
#include "Actor.h"

class SceneGraph
{
  public:
	SceneGraph();

	Actor* GetRoot() const;
	Actor* CreateActor(const std::string& name, ActorType type, Actor* parent = NULL);
	Actor* FindActor(unsigned int id) const;
	size_t GetNodeCount() const;
	size_t GetActorCount() const;
	size_t GetActiveActorCount() const;

	void UpdateWorldTransforms();
	void BuildRenderQueue(std::vector<Actor*>& renderQueue) const;
	void Clear();

  private:
	std::vector<std::unique_ptr<Actor>> m_Actors;
	Actor* m_Root = NULL;
	unsigned int m_NextActorId = 1;
};
