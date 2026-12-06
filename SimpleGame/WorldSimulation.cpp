#include "stdafx.h"
#include "WorldSimulation.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <queue>

namespace
{
	const float PI = 3.14159265359f;

	WorldPoint Point(const JsonData& value)
	{
		return WorldPoint(value[0].Float(), value[1].Float());
	}

	float SegmentDistance(WorldPoint p, WorldPoint a, WorldPoint b)
	{
		float x = b.x - a.x, z = b.z - a.z;
		float length = x * x + z * z;
		float t = length > 0.f ? ((p.x - a.x) * x + (p.z - a.z) * z) / length : 0.f;
		t = std::max(0.f, std::min(1.f, t));
		return WorldDistance(p, WorldPoint(a.x + t * x, a.z + t * z));
	}
} // namespace

float WorldDistance(WorldPoint a, WorldPoint b)
{
	float x = a.x - b.x, z = a.z - b.z;
	return sqrtf(x * x + z * z);
}

int WorldSimulation::TownIndex(const std::string& id) const
{
	for (size_t i = 0; i < towns.size(); ++i)
	{
		if (towns[i].id == id)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}

int WorldSimulation::TownAt(WorldPoint point) const
{
	for (size_t i = 0; i < towns.size(); ++i)
	{
		if (WorldDistance(point, towns[i].center) <= towns[i].radius)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}

bool WorldSimulation::Protected(WorldPoint point) const
{
	return TownAt(point) >= 0 || WorldDistance(point, lake) < 4.5f;
}

bool WorldSimulation::Walkable(WorldPoint p, float margin) const
{
	if (p.x < minimum.x + margin || p.x > maximum.x - margin || p.z < minimum.z + margin ||
	    p.z > maximum.z - margin || WorldDistance(p, lake) < 3.2f + margin)
	{
		return false;
	}
	for (const auto& obstacle : obstacles)
	{
		float x = p.x - obstacle.position.x, z = p.z - obstacle.position.z;
		float c = cosf(obstacle.yaw), s = sinf(obstacle.yaw);
		if (fabsf(c * x + s * z) < obstacle.halfX + margin && fabsf(-s * x + c * z) < obstacle.halfZ + margin)
		{
			return false;
		}
	}
	return true;
}

bool WorldSimulation::OnRoad(WorldPoint p) const
{
	for (const auto& road : m_Roads)
	{
		if (SegmentDistance(p, road.start, road.end) < road.width)
		{
			return true;
		}
	}
	return false;
}

float WorldSimulation::RoadDistance(WorldPoint p, float* outHalfWidth) const
{
	float bestRatio = 1000.f;
	float bestDist = 1000.f;
	float bestWidth = 3.f;
	for (const auto& road : m_Roads)
	{
		float d = SegmentDistance(p, road.start, road.end);
		float ratio = d / std::max(0.5f, road.width);
		if (ratio < bestRatio)
		{
			bestRatio = ratio;
			bestDist = d;
			bestWidth = road.width;
		}
	}
	if (outHalfWidth != NULL)
	{
		*outHalfWidth = bestWidth;
	}
	return bestDist;
}

bool WorldSimulation::Load(const std::string& root)
{
	try
	{
		*this = WorldSimulation();
		auto layout = JsonData::Load(root + "/Definitions/world_layout.json");
		minimum = Point(layout["map_bounds_xz_m"]["minimum"]);
		maximum = Point(layout["map_bounds_xz_m"]["maximum"]);
		auto assemblies = JsonData::Load(root + "/Definitions/building_assemblies.json");
		for (const auto& item : layout["towns"].array)
		{
			WorldTown town;
			town.id = item["id"].Text();
			town.name = item["name"].Text();
			town.center = Point(item["center_xz_m"]);
			town.radius = item["safe_radius_m"].Float(18.f);
			const auto& mood = item["initial_atmosphere"];
			town.fear = mood["fear"].Float();
			town.hope = mood["hope"].Float();
			town.solidarity = mood["solidarity"].Float();
			town.tension = mood["tension"].Float();
			town.anger = mood["anger"].Float();
			town.safety = mood["safety"].Float();
			town.mood = mood["dominant_mood"].Text();
			town.rumor = "아직 도착한 소문이 없습니다.";
			towns.push_back(town);
			for (const auto& house : item["houses"].array)
			{
				WorldPoint origin = Point(house["position_xz_m"]);
				float yaw = -house["yaw_degrees"].Float() * PI / 180.f;
				for (const auto& assembly : assemblies["assemblies"].array)
				{
					if (assembly["id"].Text() != house["assembly"].Text())
					{
						continue;
					}
					float minX = 0.f, maxX = 0.f, minZ = 0.f, maxZ = 0.f;
					for (const auto& part : assembly["parts"].array)
					{
						// Assembly coordinates are Blender X/Y ground, Z height; GLB maps Y to -Z.
						float x = part["position"][0].Float(), z = -part["position"][1].Float();
						WorldPlacement placement;
						placement.model = part["part"].Text();
						placement.position = WorldPoint(origin.x + cosf(yaw) * x + sinf(yaw) * z,
						                                origin.z - sinf(yaw) * x + cosf(yaw) * z);
						placement.height = part["position"][2].Float();
						placement.yaw = yaw - part["yaw_degrees"].Float() * PI / 180.f;
						placement.roof = placement.model.find("roof") == 0;
						placements.push_back(placement);
						if (placement.model == "floor_2m")
						{
							minX = std::min(minX, x - 1.f);
							maxX = std::max(maxX, x + 1.f);
							minZ = std::min(minZ, z - 1.f);
							maxZ = std::max(maxZ, z + 1.f);
						}
					}
					float x = (minX + maxX) * 0.5f, z = (minZ + maxZ) * 0.5f;
					WorldObstacle obstacle;
					obstacle.position = WorldPoint(origin.x + cosf(yaw) * x + sinf(yaw) * z,
					                               origin.z - sinf(yaw) * x + cosf(yaw) * z);
					obstacle.halfX = (maxX - minX) * 0.5f;
					obstacle.halfZ = (maxZ - minZ) * 0.5f;
					obstacle.yaw = -yaw;
					obstacles.push_back(obstacle);
				}
			}
		}
		if (towns.size() != 5)
		{
			throw std::runtime_error("Expected five settlements");
		}
		start = WorldPoint(towns[0].center.x - 1.f, towns[0].center.z + 1.f);
		lake = WorldPoint(towns[0].center.x + 24.f, towns[0].center.z - 12.f);
		for (const auto& route : layout["routes"].array)
		{
			Road road;
			road.start = Point(route["waypoints_xz_m"][0]);
			road.end = Point(route["waypoints_xz_m"][1]);
			road.width = route["road_half_width_m"].Float(3.f);
			m_Roads.push_back(road);
		}
		for (const auto& entry : layout["episode_sites"].object)
		{
			episodeSites[entry.first] = Point(entry.second);
		}
		const auto& trail = layout["service_trail"].array;
		if (trail.size() != 5)
		{
			throw std::runtime_error("Invalid service trail");
		}
		for (size_t i = 0; i < trail.size(); ++i)
		{
			auto point = episodeSites.at(trail[i].Text());
			serviceTrail[i * 2] = point.x;
			serviceTrail[i * 2 + 1] = point.z;
			if (i > 0)
			{
				m_Roads.push_back({episodeSites.at(trail[i - 1].Text()), point, 2.f});
			}
		}
		auto characters = JsonData::Load(root + "/Definitions/npcs.json");
		auto palettes = JsonData::Load(root + "/Definitions/appearance_palettes.json");
		for (const auto& item : characters["npcs"].array)
		{
			WorldNpc npc;
			for (int component = 0; component < 3; ++component)
			{
				npc.skinColor[component] =
				    palettes["skin"][item["appearance"]["skin_palette"].Int()][component].Float();
				npc.hairColor[component] =
				    palettes["hair"][item["appearance"]["hair_palette"].Int()][component].Float();
				npc.clothColor[component] =
				    palettes["cloth"][item["appearance"]["cloth_palette"].Int()][component].Float();
			}
			npc.id = item["id"].Text();
			npc.name = item["name"].Text();
			npc.role = item["role"].Text();
			npc.home = item["home_settlement"].Text();
			npc.current = npc.home;
			npc.position = Point(item["position_xz_m"]);
			npc.initial = npc.position;
			npc.profile = "human_" + item["appearance"]["profile"].Text("civilian");
			npc.scale = item["appearance"]["height_scale"].Float(1.f);
			npc.fear = item["mood"]["fear"].Float();
			npc.hope = item["mood"]["hope"].Float();
			npc.solidarity = item["mood"]["solidarity"].Float();
			const auto& travel = item["travel_schedule"];
			npc.courier = travel["enabled"].Bool();
			npc.destination = travel["destination"].Text();
			npc.speed = travel["speed_mps"].Float(1.6f);
			npc.departureInterval = travel["departure_interval_world_seconds"].Float(45.f);
			npc.nextDeparture = npc.departureInterval;
			if (TownIndex(npc.home) < 0 || TownIndex(npc.destination) < 0)
			{
				throw std::runtime_error("NPC references unknown settlement");
			}
			// Data authored before collision import may overlap a rotated house: relocate nearby.
			if (!Walkable(npc.position))
			{
				for (int step = 0; step < 72; ++step)
				{
					float angle = step * PI / 12.f;
					float radius = 2.f + step / 12;
					WorldPoint candidate(towns[TownIndex(npc.home)].center.x + cosf(angle) * radius,
					                     towns[TownIndex(npc.home)].center.z + sinf(angle) * radius);
					if (Walkable(candidate))
					{
						npc.position = candidate;
						npc.initial = candidate;
						break;
					}
				}
			}
			npcs.push_back(npc);
		}
		auto wildlife = JsonData::Load(root + "/Definitions/wildlife_spawns.json");
		for (const auto& item : wildlife["spawns"].array)
		{
			WorldSpawn spawn;
			spawn.id = item["id"].Text();
			spawn.species = item["species"].Text();
			spawn.temperament = item["temperament"].Text();
			spawn.pool = item["respawn_pool"].Text();
			spawn.position = Point(item["position_xz_m"]);
			spawns.push_back(spawn);
		}
		const auto& respawn = wildlife["respawn"];
		respawnMinimumSeconds = respawn["delay_seconds_range"][0].Float(4.f);
		respawnMaximumSeconds = respawn["delay_seconds_range"][1].Float(8.f);
		m_RespawnPlayerRadius = respawn["reject_player_radius_m"].Float(25.f);
		m_RespawnDeathRadius = respawn["reject_last_death_position_radius_m"].Float(12.f);
		auto rules = JsonData::Load(root + "/Definitions/rumor_and_atmosphere.json");
		m_RumorLifetime = rules["rumor_transport"]["ttl_world_seconds"].Float(900.f);
		m_ConversationRadius = rules["rumor_transport"]["conversation_radius_m"].Float(2.f);
		if (npcs.empty() || spawns.empty())
		{
			throw std::runtime_error("Invalid population counts");
		}
		for (auto& spawn : spawns)
		{
			if (!Walkable(spawn.position) || Protected(spawn.position))
			{
				bool relocated = false;
				for (int step = 0; step < 36 && !relocated; ++step)
				{
					float angle = step * PI / 6.f;
					float radius = 2.f + static_cast<float>(step / 6) * 2.f;
					WorldPoint candidate(spawn.position.x + cosf(angle) * radius,
					                     spawn.position.z + sinf(angle) * radius);
					if (Walkable(candidate) && !Protected(candidate))
					{
						spawn.position = candidate;
						relocated = true;
					}
				}
				if (!relocated)
				{
					throw std::runtime_error("Invalid wildlife spawn");
				}
			}
		}
		Aggregate();
		std::cout << "[world] settlements=" << towns.size() << " npcs=" << npcs.size()
		          << " wildlife=" << spawns.size() << std::endl;
		return true;
	}
	catch (const std::exception& error)
	{
		std::cerr << "[world] initialization_failed: " << error.what() << std::endl;
		return false;
	}
}

std::vector<WorldPoint> WorldSimulation::FindPath(WorldPoint startPoint, WorldPoint goal) const
{
	const int width = static_cast<int>(maximum.x - minimum.x) + 1;
	const int height = static_cast<int>(maximum.z - minimum.z) + 1;
	auto cell = [&](WorldPoint p)
	{
		int x = std::max(0, std::min(width - 1, static_cast<int>(roundf(p.x - minimum.x))));
		int z = std::max(0, std::min(height - 1, static_cast<int>(roundf(p.z - minimum.z))));
		return z * width + x;
	};
	auto point = [&](int id)
	{
		return WorldPoint(minimum.x + id % width, minimum.z + id / width);
	};
	int startCell = cell(startPoint), endCell = cell(goal);
	std::vector<int> previous(width * height, -1);
	std::vector<float> costs(width * height, std::numeric_limits<float>::max());
	using Entry = std::pair<float, int>;
	std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
	costs[startCell] = 0.f;
	queue.push({0.f, startCell});
	while (!queue.empty())
	{
		int current = queue.top().second;
		queue.pop();
		if (current == endCell)
		{
			break;
		}
		WorldPoint p = point(current);
		for (int x = -1; x <= 1; ++x)
		{
			for (int z = -1; z <= 1; ++z)
			{
				if (!x && !z)
				{
					continue;
				}
				WorldPoint candidate(p.x + x, p.z + z);
				if (!Walkable(candidate, 0.4f))
				{
					continue;
				}
				if (x && z &&
				    (!Walkable(WorldPoint(p.x + x, p.z), 0.4f) || !Walkable(WorldPoint(p.x, p.z + z), 0.4f)))
				{
					continue;
				}
				int next = cell(candidate);
				float cost = costs[current] + (x && z ? 1.41421356f : 1.f);
				if (cost >= costs[next])
				{
					continue;
				}
				costs[next] = cost;
				previous[next] = current;
				queue.push({cost + WorldDistance(candidate, goal), next});
			}
		}
	}
	if (endCell != startCell && previous[endCell] < 0)
	{
		return {};
	}
	std::vector<WorldPoint> path;
	for (int current = endCell; current != startCell; current = previous[current])
	{
		path.push_back(point(current));
	}
	std::reverse(path.begin(), path.end());
	path.push_back(goal);
	return path;
}

void WorldSimulation::RecordEvent(const std::string& type,
                                  const std::string& description,
                                  WorldPoint position,
                                  float time)
{
	SimulationEvent event;
	event.id = static_cast<unsigned int>(events.size() + 1);
	event.type = type;
	event.description = description;
	event.position = position;
	event.time = time;
	events.push_back(event);
	m_PlayerMemories.insert(event.id);
	for (auto& npc : npcs)
	{
		if (WorldDistance(npc.position, position) <= 15.f)
		{
			npc.memories.insert(event.id);
		}
	}
	if (!writeEventLog)
	{
		return;
	}
	std::ofstream log("./Logs/Performance/world_events.jsonl", std::ios::app);
	log << "{\"record_type\":\"world_event\",\"schema_version\":1,\"event_id\":" << event.id << ",\"type\":\""
	    << type << "\",\"world_time_seconds\":" << time << ",\"x_m\":" << position.x
	    << ",\"z_m\":" << position.z << "}\n";
}

void WorldSimulation::TellNpc(size_t index, unsigned int withheld)
{
	WorldNpc& npc = npcs.at(index);
	for (unsigned int id : m_PlayerMemories)
	{
		if (id != withheld)
		{
			npc.memories.insert(id);
		}
	}
	Deliver(npc);
	Aggregate();
}

void WorldSimulation::Deliver(WorldNpc& npc)
{
	int location = TownAt(npc.position);
	if (location < 0)
	{
		return;
	}
	WorldTown& town = towns[location];
	for (unsigned int id : npc.memories)
	{
		const auto& event = events.at(id - 1);
		if (simulationTime - event.time > m_RumorLifetime)
		{
			continue;
		}
		bool good = event.type == "boss_defeated" || event.type == "lake_purified" ||
		            event.type == "beacon_restored" || event.type == "manifest_recovered" ||
		            event.type == "rescue_transmitted";
		if (town.rumors.insert(id).second)
		{
			town.rumor = event.description;
			town.lastEvent = id;
			town.lastRumorTime = simulationTime;
			town.safety = std::min(100.f, town.safety + (good ? 5.f : 1.f));
			++rumorDeliveries;
		}
		if (npc.reactedMemories.insert(id).second)
		{
			npc.hope = std::min(100.f, npc.hope + (good ? 15.f : 2.f));
			npc.fear = std::max(0.f, npc.fear - (good ? 15.f : 1.f));
			npc.solidarity = std::min(100.f, npc.solidarity + (good ? 3.f : 1.f));
		}
	}
}

void WorldSimulation::Update(float deltaTime, float worldTime)
{
	simulationTime = worldTime;
	for (auto& npc : npcs)
	{
		if (npc.courier && !npc.traveling && worldTime >= npc.nextDeparture)
		{
			std::string targetId = npc.current == npc.destination ? npc.home : npc.destination;
			WorldPoint target = towns[TownIndex(targetId)].center;
			for (const auto& resident : npcs)
			{
				if (resident.home == targetId && !resident.courier)
				{
					target = resident.initial;
					break;
				}
			}
			npc.path = FindPath(npc.position, target);
			npc.waypoint = 0;
			npc.traveling = !npc.path.empty();
			npc.nextDeparture = worldTime + npc.departureInterval;
		}
		if (!npc.traveling)
		{
			continue;
		}
		float distanceBudget = npc.speed * deltaTime;
		while (distanceBudget > 0 && npc.waypoint < npc.path.size())
		{
			WorldPoint target = npc.path[npc.waypoint];
			float distance = WorldDistance(target, npc.position);
			if (distance > 0.001f)
			{
				npc.yaw = atan2f(target.x - npc.position.x, target.z - npc.position.z);
				float step = std::min(distance, distanceBudget);
				npc.position.x += (target.x - npc.position.x) / distance * step;
				npc.position.z += (target.z - npc.position.z) / distance * step;
			}
			if (distance <= distanceBudget)
			{
				++npc.waypoint;
			}
			distanceBudget -= std::max(distance, 0.001f);
		}
		int town = TownAt(npc.position);
		npc.current = town >= 0 ? towns[town].id : "wilderness";
		if (npc.waypoint == npc.path.size())
		{
			npc.traveling = false;
			npc.nextDeparture = worldTime + npc.departureInterval;
		}
	}
	m_ConversationTime += deltaTime;
	if (m_ConversationTime >= 1.f)
	{
		m_ConversationTime = 0.f;
		// Information only crosses between two actual participants in conversation range.
		for (size_t i = 0; i < npcs.size(); ++i)
		{
			for (size_t j = i + 1; j < npcs.size(); ++j)
			{
				if (WorldDistance(npcs[i].position, npcs[j].position) > m_ConversationRadius)
				{
					continue;
				}
				npcs[i].memories.insert(npcs[j].memories.begin(), npcs[j].memories.end());
				npcs[j].memories.insert(npcs[i].memories.begin(), npcs[i].memories.end());
				Deliver(npcs[i]);
				Deliver(npcs[j]);
			}
		}
	}
	m_AggregationTime += deltaTime;
	if (m_AggregationTime >= 1.f)
	{
		m_AggregationTime = 0.f;
		Aggregate();
	}
}

void WorldSimulation::Aggregate()
{
	for (auto& town : towns)
	{
		town.residents = 0;
		town.present = 0;
		town.traveling = 0;
		town.distribution.clear();
		town.lastAggregateTime = simulationTime;
		float fear = 0.f, hope = 0.f, solidarity = 0.f;
		for (const auto& npc : npcs)
		{
			if (npc.home == town.id)
			{
				++town.residents;
				if (npc.traveling)
				{
					++town.traveling;
				}
			}
			if (TownAt(npc.position) != TownIndex(town.id))
			{
				continue;
			}
			++town.present;
			fear += npc.fear;
			hope += npc.hope;
			solidarity += npc.solidarity;
			std::string mood =
			    npc.fear > npc.hope + 10.f ? "불안" : (npc.hope > npc.fear + 10.f ? "희망" : "보통");
			++town.distribution[mood];
		}
		if (town.present)
		{
			town.fear = fear / town.present;
			town.hope = hope / town.present;
			town.solidarity = solidarity / town.present;
			town.tension = std::min(100.f, town.fear * 0.7f + town.anger * 0.3f);
			int most = -1;
			for (const auto& mood : town.distribution)
			{
				if (mood.second > most)
				{
					most = mood.second;
					town.mood = mood.first;
				}
			}
		}
	}
}

bool WorldSimulation::ChooseRespawn(size_t oldIndex,
                                    WorldPoint player,
                                    WorldPoint camera,
                                    float halfWidth,
                                    float halfHeight,
                                    unsigned int randomValue,
                                    WorldPoint& result) const
{
	const WorldPoint old = spawns.at(oldIndex).position;
	for (size_t attempt = 0; attempt < spawns.size(); ++attempt)
	{
		size_t index = (randomValue + attempt * 37) % spawns.size();
		WorldPoint candidate = spawns[index].position;
		// Offset within the pool: all authored spawn anchors may already be occupied.
		float angle = static_cast<float>((randomValue + attempt * 137) % 628) * 0.01f;
		candidate.x += cosf(angle) * 4.f;
		candidate.z += sinf(angle) * 4.f;
		if (WorldDistance(candidate, old) < m_RespawnDeathRadius ||
		    WorldDistance(candidate, player) < m_RespawnPlayerRadius || Protected(candidate) ||
		    !Walkable(candidate) ||
		    std::any_of(episodeSites.begin(),
		                episodeSites.end(),
		                [&](const auto& site)
		                {
			                return WorldDistance(site.second, candidate) < 4.f;
		                }))
		{
			continue;
		}
		float x = candidate.x - camera.x, z = candidate.z - camera.z;
		if (fabsf((x - z) * 30.f) < halfWidth + 130.f && fabsf((x + z) * 15.f) < halfHeight + 130.f)
		{
			continue;
		}
		result = candidate;
		return true;
	}
	return false;
}
