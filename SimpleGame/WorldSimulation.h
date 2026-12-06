#pragma once

#include "JsonData.h"
#include <set>
#include <array>

struct WorldPoint
{
	float x = 0.f;
	float z = 0.f;
	WorldPoint() = default;

	WorldPoint(float px, float pz)
	    : x(px)
	    , z(pz)
	{
	}
};

struct WorldNpc
{
	std::string id, name, role, profile, home, current, destination;
	WorldPoint position, initial;
	float scale = 1.f;
	float yaw = 0.f;
	float speed = 1.6f;
	float departureInterval = 45.f;
	float nextDeparture = 45.f;
	float fear = 50.f, hope = 40.f, solidarity = 60.f;
	bool courier = false;
	bool traveling = false;
	std::vector<WorldPoint> path;
	size_t waypoint = 0;
	std::set<unsigned int> memories;
	std::set<unsigned int> reactedMemories;
	std::array<float, 3> skinColor = {{0.56f, 0.36f, 0.25f}};
	std::array<float, 3> hairColor = {{0.045f, 0.025f, 0.018f}};
	std::array<float, 3> clothColor = {{0.12f, 0.22f, 0.25f}};
};

struct WorldTown
{
	std::string id, name, mood, rumor;
	WorldPoint center;
	float radius = 18.f;
	float fear = 0.f, hope = 0.f, solidarity = 0.f, tension = 0.f, anger = 0.f, safety = 0.f;
	float lastRumorTime = 0.f;
	float lastAggregateTime = 0.f;
	unsigned int lastEvent = 0;
	int residents = 0, present = 0, traveling = 0;
	std::map<std::string, int> distribution;
	std::set<unsigned int> rumors;
};

struct WorldPlacement
{
	std::string model;
	WorldPoint position;
	float height = 0.f, yaw = 0.f, scale = 1.f;
	bool roof = false;
};

struct WorldObstacle
{
	WorldPoint position;
	float halfX = 0.f, halfZ = 0.f, yaw = 0.f;
};

struct WorldSpawn
{
	std::string id, species, temperament, pool;
	WorldPoint position;
};

struct SimulationEvent
{
	unsigned int id = 0;
	std::string type, description;
	float time = 0.f;
	WorldPoint position;
};

class WorldSimulation
{
  public:
	bool Load(const std::string& root);
	void Update(float deltaTime, float worldTime);
	void RecordEvent(const std::string& type,
	                 const std::string& description,
	                 WorldPoint position,
	                 float time);

	void RestorePlayerMemories()
	{
		m_PlayerMemories.clear();
		for (const auto& event : events)
		{
			m_PlayerMemories.insert(event.id);
		}
		Aggregate();
	}

	void TellNpc(size_t index, unsigned int withheld = 0);
	std::map<std::string, WorldPoint> episodeSites;
	std::array<float, 10> serviceTrail{};
	bool Walkable(WorldPoint position, float margin = 0.25f) const;
	bool Protected(WorldPoint position) const;
	bool OnRoad(WorldPoint position) const;
	float RoadDistance(WorldPoint position, float* outHalfWidth = NULL) const;
	int TownAt(WorldPoint position) const;
	int TownIndex(const std::string& id) const;
	std::vector<WorldPoint> FindPath(WorldPoint start, WorldPoint goal) const;
	bool ChooseRespawn(size_t oldIndex,
	                   WorldPoint player,
	                   WorldPoint camera,
	                   float halfWidth,
	                   float halfHeight,
	                   unsigned int randomValue,
	                   WorldPoint& result) const;

	std::vector<WorldTown> towns;
	std::vector<WorldNpc> npcs;
	std::vector<WorldSpawn> spawns;
	std::vector<WorldPlacement> placements;
	std::vector<WorldObstacle> obstacles;
	std::vector<SimulationEvent> events;
	WorldPoint minimum, maximum, start, lake;
	float respawnMinimumSeconds = 4.f, respawnMaximumSeconds = 8.f;
	unsigned int rumorDeliveries = 0;
	float simulationTime = 0.f;
	bool writeEventLog = true;

  private:
	struct Road
	{
		WorldPoint start, end;
		float width = 3.f;
	};

	std::vector<Road> m_Roads;
	std::set<unsigned int> m_PlayerMemories;
	float m_AggregationTime = 0.f;
	float m_ConversationTime = 0.f;
	float m_RumorLifetime = 900.f;
	float m_ConversationRadius = 2.f;
	float m_RespawnPlayerRadius = 25.f;
	float m_RespawnDeathRadius = 12.f;
	void Aggregate();
	void Deliver(WorldNpc& npc);
};

float WorldDistance(WorldPoint a, WorldPoint b);
