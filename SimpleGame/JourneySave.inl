// Included inside the game namespace to snapshot the same state used by play.
struct SaveWriter
{
	std::ostream& stream;

	template <class T> void field(const T& value)
	{
		stream << value << ' ';
	}

	void field(const std::string& value)
	{
		stream << std::quoted(value) << ' ';
	}
};

struct SaveReader
{
	std::istream& stream;

	template <class T> void field(T& value)
	{
		stream >> value;
	}

	void field(std::string& value)
	{
		stream >> std::quoted(value);
	}
};

template <class Archive, class... T> void Fields(Archive& archive, T&... values)
{
	int order[] = {0, (archive.field(values), 0)...};
	(void)order;
}

template <class Archive, class T> void EnumField(Archive& archive, T& value, int limit)
{
	int number = static_cast<int>(value);
	archive.field(number);
	if (number < 0 || number >= limit)
	{
		throw std::runtime_error("Invalid save state");
	}
	value = static_cast<T>(number);
}

template <class Archive> void Memories(Archive& archive, std::set<unsigned int>& ids, size_t limit)
{
	size_t count = ids.size();
	archive.field(count);
	if (count > limit)
	{
		throw std::runtime_error("Invalid memory count");
	}
	auto it = ids.begin();
	std::set<unsigned int> restored;
	for (size_t i = 0; i < count; ++i)
	{
		unsigned int id = it == ids.end() ? 0 : *it++;
		archive.field(id);
		if (id == 0 || id > limit)
		{
			throw std::runtime_error("Invalid event reference");
		}
		restored.insert(id);
	}
	ids.swap(restored);
}

struct JourneySnapshot
{
	unsigned int seed = 0, random = 0, visited = 0;
	float time = 0;
	Vec2 player{}, facing{};
	PlayerStats stats{};
	QuestState quest = QUEST_MEET_ARCHIVIST;
	Signal signal = Signal::Silent;
	CoreAbility ability = CORE_ABILITY_NONE;
	Expedition trip{};
	int cores = 0, combat = 0, respawnTown = 0, exchangeEscalation = 0, chosenEnding = 0;
	int totalKills = 0, totalParries = 0, totalJustDodges = 0;
	bool boss = false, finalBoss = false, sanctumEnding = false, hasPin = false, collected[3]{},
	     unlocked[CORE_ABILITY_COUNT]{};
	Vec2 customPin{};
	bool reclaimed[5]{true, false, false, false, false};
	int inventory[ITEM_COUNT]{};
	int upgrades[4]{};
	bool moduleUnlocked[TACTICAL_MODULE_COUNT]{};
	bool moduleEquipped[TACTICAL_MODULE_COUNT]{};
	bool cacheOpened[10]{};
	bool holoRead[6]{};
	bool beaconPurified[5]{};
	int beaconKills[5]{};
	std::vector<unsigned int> exploredBits;
	float cooldown[CORE_ABILITY_COUNT]{};
	WorldSimulation world;
	std::vector<Enemy> enemies;
	std::vector<Vec2> positions;
	std::vector<LootDrop> loot;

	template <class Archive> void Transfer(Archive& ar)
	{
		Fields(ar,
		       seed,
		       random,
		       time,
		       player.x,
		       player.z,
		       facing.x,
		       facing.z,
		       stats.level,
		       stats.experience,
		       stats.experienceToNextLevel,
		       stats.health,
		       stats.maxHealth,
		       stats.attackPower,
		       stats.defense,
		       stats.moveSpeed);
		ar.field(visited);
		EnumField(ar, quest, QUEST_COMPLETE + 1);
		EnumField(ar, signal, static_cast<int>(Signal::Archived) + 1);
		EnumField(ar, ability, CORE_ABILITY_COUNT);
		Fields(ar,
		       cores,
		       combat,
		       boss,
		       trip.tag,
		       trip.decoded,
		       trip.gate,
		       trip.bag,
		       trip.found,
		       trip.walking,
		       trip.arrived,
		       trip.thanked,
		       trip.told,
		       trip.cabin,
		       trip.manifest);
		for (auto& v : collected)
		{
			ar.field(v);
		}
		for (auto& v : unlocked)
		{
			ar.field(v);
		}
		for (auto& v : cooldown)
		{
			ar.field(v);
		}
		Fields(ar,
		       respawnTown,
		       finalBoss,
		       sanctumEnding,
		       exchangeEscalation,
		       chosenEnding,
		       hasPin,
		       customPin.x,
		       customPin.z,
		       totalKills,
		       totalParries,
		       totalJustDodges);
		for (auto& v : moduleUnlocked)
		{
			ar.field(v);
		}
		for (auto& v : moduleEquipped)
		{
			ar.field(v);
		}
		for (auto& v : cacheOpened)
		{
			ar.field(v);
		}
		for (auto& v : holoRead)
		{
			ar.field(v);
		}
		for (auto& v : reclaimed)
		{
			ar.field(v);
		}
		for (auto& v : inventory)
		{
			ar.field(v);
		}
		for (auto& v : upgrades)
		{
			ar.field(v);
		}
		for (int b = 0; b < 5; ++b)
		{
			Fields(ar, beaconPurified[b], beaconKills[b]);
		}
		size_t fogWords = exploredBits.size();
		ar.field(fogWords);
		if (fogWords > 4096)
		{
			throw std::runtime_error("Invalid fog word count");
		}
		exploredBits.resize(fogWords);
		for (size_t w = 0; w < fogWords; ++w)
		{
			ar.field(exploredBits[w]);
		}
		size_t count = world.events.size();
		ar.field(count);
		if (count > 100000 || trip.manifest > count)
		{
			throw std::runtime_error("Invalid event count");
		}
		world.events.resize(count);
		for (size_t i = 0; i < count; ++i)
		{
			auto& e = world.events[i];
			Fields(ar, e.id, e.type, e.description, e.time, e.position.x, e.position.z);
			if (e.id != i + 1)
			{
				throw std::runtime_error("Invalid event index");
			}
		}
		ar.field(world.rumorDeliveries);
		for (auto& t : world.towns)
		{
			auto id = t.id;
			Fields(ar, id, t.rumor, t.lastEvent, t.lastRumorTime, t.anger);
			if (id != t.id)
			{
				throw std::runtime_error("Unknown settlement");
			}
			Memories(ar, t.rumors, count);
		}
		for (auto& n : world.npcs)
		{
			auto id = n.id;
			Fields(ar,
			       id,
			       n.current,
			       n.destination,
			       n.position.x,
			       n.position.z,
			       n.yaw,
			       n.traveling,
			       n.nextDeparture,
			       n.fear,
			       n.hope,
			       n.solidarity,
			       n.waypoint);
			if (id != n.id)
			{
				throw std::runtime_error("Unknown resident");
			}
			size_t length = n.path.size();
			ar.field(length);
			if (length > 10000 || n.waypoint > length)
			{
				throw std::runtime_error("Invalid path");
			}
			n.path.resize(length);
			for (auto& p : n.path)
			{
				Fields(ar, p.x, p.z);
			}
			Memories(ar, n.memories, count);
			Memories(ar, n.reactedMemories, count);
		}
		for (size_t i = 0; i < enemies.size(); ++i)
		{
			auto& e = enemies[i];
			auto& spawn = world.spawns[i];
			auto id = spawn.id;
			Fields(ar,
			       id,
			       spawn.position.x,
			       spawn.position.z,
			       spawn.temperament,
			       positions[i].x,
			       positions[i].z,
			       e.home.x,
			       e.home.z,
			       e.spawnPosition.x,
			       e.spawnPosition.z,
			       e.health,
			       e.maxHealth,
			       e.scale,
			       e.experienceReward,
			       e.alive,
			       e.provoked,
			       e.respawnTimer,
			       e.slowTimer,
			       e.bossVariant,
			       e.finalBoss);
			if (id != spawn.id)
			{
				throw std::runtime_error("Unknown enemy");
			}
			EnumField(ar, e.archetype, ENEMY_ALPHA + 1);
		}
		size_t drops = loot.size();
		ar.field(drops);
		if (drops > 100000)
		{
			throw std::runtime_error("Invalid loot count");
		}
		loot.resize(drops);
		for (auto& item : loot)
		{
			Fields(ar, item.spawnPosition.x, item.spawnPosition.z, item.active);
			EnumField(ar, item.type, LOOT_MEDICINE + 1);
			EnumField(ar, item.coreAbility, CORE_ABILITY_COUNT);
		}
	}
};

void SaveJourney()
{
	if ((g_ResourceSmokeTest && !g_VerifySave) || g_Title)
	{
		return;
	}
	try
	{
		CreateDirectoryW(L"Saves", nullptr);
		std::ofstream out(g_VerifySave ? "../output/integration/test-journey.tmp" : "Saves/journey.tmp",
		                  std::ios::binary | std::ios::trunc);
		out.exceptions(std::ios::failbit | std::ios::badbit);
		out << "AFTERLIGHT 5 " << std::setprecision(9);
		JourneySnapshot snap;
		snap.exploredBits = g_TacticalMap.ExportExploredBits();
		snap.exchangeEscalation = g_ExchangeEscalation;
		snap.chosenEnding = g_ChosenEnding;
		snap.hasPin = g_HasCustomPin;
		snap.customPin = g_CustomPin;
		snap.totalKills = g_TotalKills;
		snap.totalParries = g_TotalParries;
		snap.totalJustDodges = g_TotalJustDodges;
		std::copy_n(g_ModuleUnlocked, TACTICAL_MODULE_COUNT, snap.moduleUnlocked);
		std::copy_n(g_ModuleEquipped, TACTICAL_MODULE_COUNT, snap.moduleEquipped);
		for (size_t c = 0; c < 10 && c < g_SupplyCaches.size(); ++c)
		{
			snap.cacheOpened[c] = g_SupplyCaches[c].opened;
		}
		for (size_t h = 0; h < 6 && h < g_MemoryHolograms.size(); ++h)
		{
			snap.holoRead[h] = g_MemoryHolograms[h].collected;
		}
		snap.visited = g_SitesVisited;
		snap.seed = g_WorldSeed;
		snap.random = g_RandomState;
		snap.time = g_WorldTime;
		snap.player = GetActorPosition(g_PlayerActor);
		snap.facing = g_PlayerFacing;
		snap.stats = g_PlayerStats;
		snap.quest = g_Quest;
		snap.signal = g_Signal;
		snap.trip = g_Trip;
		snap.ability = g_SelectedCoreAbility;
		snap.cores = g_CoreCount;
		snap.combat = g_CombatCoreCount;
		snap.boss = g_BossDefeated;
		snap.finalBoss = g_FinalBossDefeated;
		snap.sanctumEnding = g_SanctumEndingReached;
		snap.respawnTown = g_ActiveRespawnTown;
		std::copy_n(g_CoreCollected, 3, snap.collected);
		std::copy_n(g_UnlockedCoreAbilities, CORE_ABILITY_COUNT, snap.unlocked);
		std::copy_n(g_SkillCooldown, CORE_ABILITY_COUNT, snap.cooldown);
		std::copy_n(g_TownReclaimed, 5, snap.reclaimed);
		std::copy_n(g_Inventory, ITEM_COUNT, snap.inventory);
		std::copy_n(g_UpgradeLevels, 4, snap.upgrades);
		for (size_t b = 0; b < 5 && b < g_FieldBeacons.size(); ++b)
		{
			snap.beaconPurified[b] = g_FieldBeacons[b].purified;
			snap.beaconKills[b] = g_FieldBeacons[b].killsProgress;
		}
		snap.world = g_World;
		snap.enemies = g_Enemies;
		snap.loot = g_LootDrops;
		for (auto actor : g_EnemyActors)
		{
			snap.positions.push_back(GetActorPosition(actor));
		}
		SaveWriter writer{out};
		snap.Transfer(writer);
		out << "END";
		out.close();
		if (!MoveFileExW(g_VerifySave ? L"../output/integration/test-journey.tmp" : L"Saves/journey.tmp",
		                 g_VerifySave ? L"../output/integration/test-journey.dat" : L"Saves/journey.dat",
		                 MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		{
			throw std::runtime_error("Save replacement failed");
		}
		g_HasSave = true;
	}
	catch (const std::exception&)
	{
		SetMessage(L"항로를 저장하지 못했습니다.");
	}
}

bool LoadJourney()
{
	try
	{
		std::ifstream in(g_VerifySave ? "../output/integration/test-journey.dat" : "Saves/journey.dat",
		                 std::ios::binary);
		in.exceptions(std::ios::badbit | std::ios::failbit);
		std::string tag;
		int version = 0;
		in >> tag >> version;
		if (tag != "AFTERLIGHT" || version != 5)
		{
			throw std::runtime_error("Unknown save");
		}
		JourneySnapshot snap;
		snap.world = g_World;
		snap.enemies = g_Enemies;
		snap.positions.resize(g_Enemies.size());
		SaveReader reader{in};
		snap.Transfer(reader);
		in >> tag;
		if (tag != "END" || !snap.world.Walkable({snap.player.x, snap.player.z}, 0.f))
		{
			throw std::runtime_error("Invalid snapshot");
		}
		GenerateFirstLevel(snap.seed);
		g_World = std::move(snap.world);
		g_World.simulationTime = snap.time;
		g_World.RestorePlayerMemories();
		g_Enemies = std::move(snap.enemies);
		g_LootDrops = std::move(snap.loot);
		CreateSceneActors();
		for (size_t i = 0; i < g_EnemyActors.size(); ++i)
		{
			SetActorPosition(g_EnemyActors[i], snap.positions[i]);
		}
		for (size_t i = 0; i < g_LootDrops.size(); ++i)
		{
			CreateLootActor(i);
		}
		for (size_t i = 0; i < g_NpcActors.size(); ++i)
		{
			SetActorPosition(g_NpcActors[i], {g_World.npcs[i].position.x, g_World.npcs[i].position.z});
		}
		g_SitesVisited = snap.visited;
		g_RandomState = snap.random;
		g_WorldTime = snap.time;
		g_PlayerStats = snap.stats;
		g_PlayerFacing = snap.facing;
		g_Quest = snap.quest;
		g_Signal = snap.signal;
		g_Trip = snap.trip;
		g_SelectedCoreAbility = snap.ability;
		g_CoreCount = snap.cores;
		g_CombatCoreCount = snap.combat;
		g_BossDefeated = g_FirstLevelComplete = snap.boss;
		g_FinalBossDefeated = snap.finalBoss;
		g_SanctumEndingReached = snap.sanctumEnding;
		g_ExchangeEscalation = std::max(0, std::min(4, snap.exchangeEscalation));
		g_ChosenEnding = std::max(0, std::min(3, snap.chosenEnding));
		g_HasCustomPin = snap.hasPin;
		g_CustomPin = snap.customPin;
		g_TotalKills = std::max(0, snap.totalKills);
		g_TotalParries = std::max(0, snap.totalParries);
		g_TotalJustDodges = std::max(0, snap.totalJustDodges);
		std::copy_n(snap.moduleUnlocked, TACTICAL_MODULE_COUNT, g_ModuleUnlocked);
		std::copy_n(snap.moduleEquipped, TACTICAL_MODULE_COUNT, g_ModuleEquipped);
		for (size_t c = 0; c < 10 && c < g_SupplyCaches.size(); ++c)
		{
			g_SupplyCaches[c].opened = snap.cacheOpened[c];
		}
		for (size_t h = 0; h < 6 && h < g_MemoryHolograms.size(); ++h)
		{
			g_MemoryHolograms[h].collected = snap.holoRead[h];
		}
		g_ActiveRespawnTown = std::max(0, std::min(4, snap.respawnTown));
		g_PlayerDisplayHealth = g_PlayerStats.health;
		std::copy_n(snap.collected, 3, g_CoreCollected);
		std::copy_n(snap.unlocked, CORE_ABILITY_COUNT, g_UnlockedCoreAbilities);
		std::copy_n(snap.cooldown, CORE_ABILITY_COUNT, g_SkillCooldown);
		std::copy_n(snap.reclaimed, 5, g_TownReclaimed);
		std::copy_n(snap.inventory, ITEM_COUNT, g_Inventory);
		std::copy_n(snap.upgrades, 4, g_UpgradeLevels);
		for (size_t b = 0; b < 5 && b < g_FieldBeacons.size(); ++b)
		{
			g_FieldBeacons[b].purified = snap.beaconPurified[b];
			g_FieldBeacons[b].killsProgress = snap.beaconKills[b];
		}
		SetActorPosition(g_PlayerActor, snap.player);
		g_CameraPosition = snap.player;
		g_Receiver->SetActive(g_Signal == Signal::Rescue || g_Signal == Signal::Archived);
		SyncSceneActors();
		std::vector<WorldPoint> trees;
		for (auto tree : g_RandomTrees)
		{
			trees.push_back({tree.x, tree.z});
		}
		std::vector<WorldPoint> landmarks;
		for (const FieldBeacon& beacon : g_FieldBeacons)
		{
			landmarks.push_back({beacon.position.x, beacon.position.z});
		}
		g_TacticalMap.Shutdown();
		if (!g_TacticalMap.Initialize(g_World, trees, landmarks, g_PerformanceProfiler))
		{
			throw std::runtime_error("Map restore failed");
		}
		if (!snap.exploredBits.empty())
		{
			g_TacticalMap.ImportExploredBits(snap.exploredBits);
		}
		else
		{
			g_TacticalMap.RevealArea(g_World.towns[0].center, 34.f);
		}
		g_LastMapRevealPos = snap.player;
		SetMessage(L"저장한 항로를 이어갑니다.");
		return true;
	}
	catch (const std::exception&)
	{
		SetMessage(L"저장 기록을 읽지 못했습니다.");
		return false;
	}
}
