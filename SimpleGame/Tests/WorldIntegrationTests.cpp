#include "WorldSimulation.h"
#include <iostream>
#include <stdexcept>

namespace
{
	void Require(bool condition, const char* message)
	{
		if (!condition)
		{
			throw std::runtime_error(message);
		}
	}
} // namespace

int main()
{
	try
	{
		WorldSimulation world;
		Require(world.Load("./Assets/ModularWorld"), "world resource loading");
		Require(world.towns.size() == 5 && world.npcs.size() == 100 && world.spawns.size() == 100,
		        "population totals");
		for (const auto& town : world.towns)
		{
			Require(town.residents == 20 && town.present == 20, "twenty residents per town");
			Require(!world.FindPath(world.start, town.center).empty(), "all villages reachable");
		}
		for (const auto& npc : world.npcs)
		{
			Require(world.Walkable(npc.position), "NPC starts on walkable ground");
			if (npc.courier)
			{
				Require(!world.FindPath(npc.position, world.towns[world.TownIndex(npc.destination)].center)
				             .empty(),
				        "courier destinations reachable");
			}
		}
		world.writeEventLog = false;
		world.RecordEvent("boss_defeated", "Test event", world.npcs[0].position, 0.f);
		world.TellNpc(6);
		Require(world.towns[1].rumors.empty(), "no instant remote rumor delivery");
		for (int step = 1; step <= 400; ++step)
		{
			world.Update(0.5f, step * 0.5f);
			for (const auto& npc : world.npcs)
			{
				Require(world.Walkable(npc.position), "traveling NPC remains on walkable ground");
			}
			if (step < 90)
			{
				Require(world.towns[1].rumors.empty(), "rumor cannot arrive before departure");
			}
		}
		Require(!world.towns[1].rumors.empty(), "traveling NPC eventually delivers rumor");
		Require(world.towns[1].lastRumorTime > 45.f, "delivery records actual arrival time");
		Require(world.towns[1].hope > 39.f, "delivered information affects local mood");
		WorldPoint respawn;
		Require(world.ChooseRespawn(0, world.start, world.start, 480, 320, 12345, respawn),
		        "alternative respawn available");
		Require(WorldDistance(respawn, world.start) >= 25.f && !world.Protected(respawn) &&
		            world.Walkable(respawn),
		        "respawn respects safety and navigation");
		bool rejected = false;
		try
		{
			JsonData::Parse("{\"broken\":[1,}");
		}
		catch (...)
		{
			rejected = true;
		}
		Require(rejected, "malformed JSON rejected");
		std::cout << "PASS: world loading, all village routes, NPC navigation, physical rumor delivery, "
		             "respawn constraints, malformed resource rejection"
		          << std::endl;
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		return 1;
	}
}
