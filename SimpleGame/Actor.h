#pragma once

#include <string>
#include <map>
#include <vector>

enum ActorType
{
	ACTOR_ROOT,
	ACTOR_TERRAIN,
	ACTOR_PLAYER,
	ACTOR_NPC,
	ACTOR_BUILDING,
	ACTOR_VILLAGE_PROP,
	ACTOR_TREE,
	ACTOR_ENEMY,
	ACTOR_PROJECTILE,
	ACTOR_LOOT,
	ACTOR_QUEST_CORE,
	ACTOR_PURIFIER,
	ACTOR_FIRE_EFFECT,
	ACTOR_LAKE_EFFECT,
	ACTOR_CORE_SKILL
};

struct ActorTransform
{
	float x = 0.f;
	float y = 0.f;
	float z = 0.f;
	float scale = 1.f;
};

struct ActorColor
{
	float red = 1.f;
	float green = 1.f;
	float blue = 1.f;
	float alpha = 1.f;
};

class Actor
{
  public:
	Actor(unsigned int id, const std::string& name, ActorType type);

	unsigned int GetId() const;
	const std::string& GetName() const;
	ActorType GetType() const;

	void SetParent(Actor* parent);
	Actor* GetParent() const;
	const std::vector<Actor*>& GetChildren() const;

	void SetLocalTransform(const ActorTransform& transform);
	const ActorTransform& GetLocalTransform() const;
	const ActorTransform& GetWorldTransform() const;
	void UpdateWorldTransform();

	void SetColor(const ActorColor& color);
	const ActorColor& GetColor() const;
	void SetMaterialColor(const std::string& material, const ActorColor& color);
	const ActorColor* FindMaterialColor(const std::string& material) const;

	void SetModelName(const std::string& modelName);
	const std::string& GetModelName() const;

	void SetRenderLayer(int layer);
	int GetRenderLayer() const;

	void SetDataIndex(int index);
	int GetDataIndex() const;

	void SetActive(bool active);
	bool IsActive() const;
	bool IsActiveInHierarchy() const;
	void SetVisible(bool visible);
	bool IsVisible() const;
	bool IsVisibleInHierarchy() const;

  private:
	void AddChild(Actor* child);
	void RemoveChild(Actor* child);

	unsigned int m_Id;
	std::string m_Name;
	ActorType m_Type;
	Actor* m_Parent = NULL;
	std::vector<Actor*> m_Children;
	ActorTransform m_LocalTransform;
	ActorTransform m_WorldTransform;
	ActorColor m_Color;
	std::map<std::string, ActorColor> m_MaterialColors;
	std::string m_ModelName;
	int m_RenderLayer = 0;
	int m_DataIndex = -1;
	bool m_Active = true;
	bool m_Visible = true;
};
