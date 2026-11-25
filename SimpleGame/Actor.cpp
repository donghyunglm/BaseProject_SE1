#include "stdafx.h"
#include "Actor.h"
#include <algorithm>

void Actor::SetMaterialColor(const std::string& material, const ActorColor& color)
{
	m_MaterialColors[material] = color;
}

const ActorColor* Actor::FindMaterialColor(const std::string& material) const
{
	auto found = m_MaterialColors.find(material);
	return found == m_MaterialColors.end() ? NULL : &found->second;
}

Actor::Actor(unsigned int id, const std::string& name, ActorType type)
    : m_Id(id)
    , m_Name(name)
    , m_Type(type)
{
}

unsigned int Actor::GetId() const
{
	return m_Id;
}

const std::string& Actor::GetName() const
{
	return m_Name;
}

ActorType Actor::GetType() const
{
	return m_Type;
}

void Actor::SetParent(Actor* parent)
{
	if (m_Parent == parent || parent == this)
	{
		return;
	}

	for (Actor* ancestor = parent; ancestor != NULL; ancestor = ancestor->GetParent())
	{
		if (ancestor == this)
		{
			return;
		}
	}

	if (m_Parent != NULL)
	{
		m_Parent->RemoveChild(this);
	}

	m_Parent = parent;

	if (m_Parent != NULL)
	{
		m_Parent->AddChild(this);
	}
}

Actor* Actor::GetParent() const
{
	return m_Parent;
}

const std::vector<Actor*>& Actor::GetChildren() const
{
	return m_Children;
}

void Actor::SetLocalTransform(const ActorTransform& transform)
{
	m_LocalTransform = transform;
}

const ActorTransform& Actor::GetLocalTransform() const
{
	return m_LocalTransform;
}

const ActorTransform& Actor::GetWorldTransform() const
{
	return m_WorldTransform;
}

void Actor::UpdateWorldTransform()
{
	if (m_Parent == NULL)
	{
		m_WorldTransform = m_LocalTransform;
	}
	else
	{
		const ActorTransform& parentTransform = m_Parent->GetWorldTransform();
		m_WorldTransform.x = parentTransform.x + m_LocalTransform.x * parentTransform.scale;
		m_WorldTransform.y = parentTransform.y + m_LocalTransform.y * parentTransform.scale;
		m_WorldTransform.z = parentTransform.z + m_LocalTransform.z * parentTransform.scale;
		m_WorldTransform.scale = parentTransform.scale * m_LocalTransform.scale;
	}

	for (size_t index = 0; index < m_Children.size(); ++index)
	{
		m_Children[index]->UpdateWorldTransform();
	}
}

void Actor::SetColor(const ActorColor& color)
{
	m_Color = color;
}

const ActorColor& Actor::GetColor() const
{
	return m_Color;
}

void Actor::SetModelName(const std::string& modelName)
{
	m_ModelName = modelName;
}

const std::string& Actor::GetModelName() const
{
	return m_ModelName;
}

void Actor::SetRenderLayer(int layer)
{
	m_RenderLayer = layer;
}

int Actor::GetRenderLayer() const
{
	return m_RenderLayer;
}

void Actor::SetDataIndex(int index)
{
	m_DataIndex = index;
}

int Actor::GetDataIndex() const
{
	return m_DataIndex;
}

void Actor::SetActive(bool active)
{
	m_Active = active;
}

bool Actor::IsActive() const
{
	return m_Active;
}

bool Actor::IsActiveInHierarchy() const
{
	return m_Active && (m_Parent == NULL || m_Parent->IsActiveInHierarchy());
}

void Actor::SetVisible(bool visible)
{
	m_Visible = visible;
}

bool Actor::IsVisible() const
{
	return m_Visible;
}

bool Actor::IsVisibleInHierarchy() const
{
	return m_Visible && (m_Parent == NULL || m_Parent->IsVisibleInHierarchy());
}

void Actor::AddChild(Actor* child)
{
	if (child == NULL || std::find(m_Children.begin(), m_Children.end(), child) != m_Children.end())
	{
		return;
	}

	m_Children.push_back(child);
}

void Actor::RemoveChild(Actor* child)
{
	std::vector<Actor*>::iterator found = std::find(m_Children.begin(), m_Children.end(), child);

	if (found != m_Children.end())
	{
		m_Children.erase(found);
	}
}
