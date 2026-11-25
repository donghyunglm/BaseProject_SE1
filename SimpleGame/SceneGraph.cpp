#include "stdafx.h"
#include "SceneGraph.h"
#include <algorithm>

namespace
{
	bool CompareActorsForRendering(const Actor* left, const Actor* right)
	{
		if (left->GetRenderLayer() != right->GetRenderLayer())
		{
			return left->GetRenderLayer() < right->GetRenderLayer();
		}

		const ActorTransform& leftTransform = left->GetWorldTransform();
		const ActorTransform& rightTransform = right->GetWorldTransform();
		return leftTransform.x + leftTransform.z < rightTransform.x + rightTransform.z;
	}
} // namespace

SceneGraph::SceneGraph()
{
	std::unique_ptr<Actor> root(new Actor(0, "SceneRoot", ACTOR_ROOT));
	m_Root = root.get();
	m_Actors.push_back(std::move(root));
}

Actor* SceneGraph::GetRoot() const
{
	return m_Root;
}

Actor* SceneGraph::CreateActor(const std::string& name, ActorType type, Actor* parent)
{
	std::unique_ptr<Actor> actor(new Actor(m_NextActorId++, name, type));
	Actor* actorPointer = actor.get();
	actorPointer->SetParent(parent != NULL ? parent : m_Root);
	m_Actors.push_back(std::move(actor));
	return actorPointer;
}

Actor* SceneGraph::FindActor(unsigned int id) const
{
	for (size_t index = 0; index < m_Actors.size(); ++index)
	{
		if (m_Actors[index]->GetId() == id)
		{
			return m_Actors[index].get();
		}
	}

	return NULL;
}

size_t SceneGraph::GetNodeCount() const
{
	return m_Actors.size();
}

size_t SceneGraph::GetActorCount() const
{
	size_t actorCount = 0;

	for (size_t index = 0; index < m_Actors.size(); ++index)
	{
		if (m_Actors[index]->GetType() != ACTOR_ROOT)
		{
			++actorCount;
		}
	}

	return actorCount;
}

size_t SceneGraph::GetActiveActorCount() const
{
	size_t actorCount = 0;

	for (size_t index = 0; index < m_Actors.size(); ++index)
	{
		const Actor* actor = m_Actors[index].get();

		if (actor->GetType() != ACTOR_ROOT && actor->IsActiveInHierarchy())
		{
			++actorCount;
		}
	}

	return actorCount;
}

void SceneGraph::UpdateWorldTransforms()
{
	if (m_Root != NULL)
	{
		m_Root->UpdateWorldTransform();
	}
}

void SceneGraph::BuildRenderQueue(std::vector<Actor*>& renderQueue) const
{
	renderQueue.clear();

	for (size_t index = 0; index < m_Actors.size(); ++index)
	{
		Actor* actor = m_Actors[index].get();

		if (actor->GetType() != ACTOR_ROOT && actor->IsActiveInHierarchy() && actor->IsVisibleInHierarchy())
		{
			renderQueue.push_back(actor);
		}
	}

	std::stable_sort(renderQueue.begin(), renderQueue.end(), CompareActorsForRendering);
}

void SceneGraph::Clear()
{
	m_Actors.clear();
	m_NextActorId = 1;
	std::unique_ptr<Actor> root(new Actor(0, "SceneRoot", ACTOR_ROOT));
	m_Root = root.get();
	m_Actors.push_back(std::move(root));
}
