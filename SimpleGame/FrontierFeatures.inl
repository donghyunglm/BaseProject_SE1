// Included inside SimpleGame.cpp namespace for Tactical Modules, Field Supply Caches,
// War-Era Memory Holograms, Multi-Tab Codex Journal, Region Entry Banners, Level-Up Banners,
// Ambient Atmospheric Motes, and Tactical Status HUD.

enum TacticalModuleId
{
	MOD_PARRY_OVERCLOCK = 0,
	MOD_CHAIN_ARC,
	MOD_AFTERIMAGE_MINE,
	MOD_VAMPIRIC_MATRIX,
	MOD_EXECUTIONER_OPTICS,
	MOD_OVERDRIVE_CAPACITOR,
	TACTICAL_MODULE_COUNT
};

struct TacticalModuleMeta
{
	const wchar_t* name;
	const wchar_t* tag;
	const wchar_t* effect;
	ItemId matA;
	int countA;
	ItemId matB;
	int countB;
	float red, green, blue;
};

const TacticalModuleMeta MODULE_CATALOG[TACTICAL_MODULE_COUNT] = {
    {L"반사 증폭기",
     L"패링 특화",
     L"[RMB] 탄막 패링 시 대시 쿨 초기화 · 체력 +15 · 과충전 +35%",
     ITEM_ALLOY_SCRAP,
     3,
     ITEM_ENERGY_CELL,
     1,
     0.34f,
     0.94f,
     1.f},
    {L"연쇄 아크 코일",
     L"사격 특화",
     L"3타·대시 강화탄 적중 시 주변 적 2체에게 65% 연쇄 번개 방전",
     ITEM_ALLOY_SCRAP,
     3,
     ITEM_ENERGY_CELL,
     2,
     0.42f,
     0.86f,
     1.f},
    {L"잔상 폭파 장치",
     L"기동 특화",
     L"[Shift/Q] 대시 위치에 0.45초 후 폭발하는 플라즈마 지뢰 생성 (공 140% + 둔화)",
     ITEM_ALLOY_SCRAP,
     2,
     ITEM_ENERGY_CELL,
     1,
     0.98f,
     0.66f,
     0.26f},
    {L"흡혈 나노 매트릭스",
     L"생존 특화",
     L"적 처치 시 최대 체력 8% 즉시 회복 및 자석 파동 발생",
     ITEM_ALLOY_SCRAP,
     2,
     ITEM_ENERGY_CELL,
     1,
     0.36f,
     0.96f,
     0.58f},
    {L"처형자 조준경",
     L"보스 특화",
     L"체력 40% 이하 또는 기절·실드 파괴 적에게 1.6배 처형 치명타",
     ITEM_ALLOY_SCRAP,
     4,
     ITEM_BULWARK_PLATE,
     1,
     1.f,
     0.80f,
     0.30f},
    {L"과부하 축전 노심",
     L"폭딜 특화",
     L"과충전 100% 도달 시 자동 방전 충격파 + 고과충전 시 연사속도 +22%",
     ITEM_ENERGY_CELL,
     2,
     ITEM_OVERCHARGE_CAP,
     1,
     1.f,
     0.38f,
     0.24f}};

bool g_ModuleUnlocked[TACTICAL_MODULE_COUNT] = {false, false, false, false, false, false};
bool g_ModuleEquipped[TACTICAL_MODULE_COUNT] = {false, false, false, false, false, false};
int g_InventoryTab = 0; // 0: Craft & Upgrade, 1: Tactical Modules
UiRect g_InvTabRects[2]{};
UiRect g_ModuleRowRects[TACTICAL_MODULE_COUNT]{};
float g_OverdrivePulseCd = 0.f;

struct AfterimageMine
{
	Vec2 position{};
	float timer = 0.45f;
	float maxTimer = 0.45f;
};
std::vector<AfterimageMine> g_AfterimageMines;

struct FieldSupplyCache
{
	Vec2 position{};
	std::wstring label;
	ItemId rewardA = ITEM_ALLOY_SCRAP;
	int countA = 2;
	ItemId rewardB = ITEM_ENERGY_CELL;
	int countB = 1;
	bool opened = false;
};
std::vector<FieldSupplyCache> g_SupplyCaches;

struct MemoryHologram
{
	Vec2 position{};
	std::wstring title;
	std::wstring sector;
	std::wstring body;
	bool collected = false;
};
std::vector<MemoryHologram> g_MemoryHolograms;

int g_TotalKills = 0;
int g_TotalParries = 0;
int g_TotalJustDodges = 0;
int g_JournalTab = 0; // 0: Frontier & Bosses, 1: War Holograms, 2: Combat Stats
UiRect g_JournalTabRects[3]{};

// Cinematic region entry banner & level-up celebration banner
std::wstring g_ZoneBannerTitle;
std::wstring g_ZoneBannerSub;
float g_ZoneBannerTimer = 0.f;
float g_ZoneBannerMax = 3.4f;
int g_LastZoneId = -1;

std::wstring g_LevelUpBannerTitle;
std::wstring g_LevelUpBannerSub;
float g_LevelUpBannerTimer = 0.f;
float g_HealFlashTimer = 0.f;

// Ambient atmospheric particles (drifting ash / settlement embers / ruin sparks)
struct AmbientMote
{
	float x = 0.f;
	float y = 0.f;
	float vx = 0.f;
	float vy = 0.f;
	float size = 2.f;
	float phase = 0.f;
};
AmbientMote g_AmbientMotes[36]{};
bool g_AmbientMotesInit = false;

bool IsModuleEquipped(TacticalModuleId id)
{
	return id >= 0 && id < TACTICAL_MODULE_COUNT && g_ModuleUnlocked[id] && g_ModuleEquipped[id];
}

int CountEquippedModules()
{
	int count = 0;
	for (int i = 0; i < TACTICAL_MODULE_COUNT; ++i)
	{
		if (g_ModuleUnlocked[i] && g_ModuleEquipped[i])
		{
			++count;
		}
	}
	return count;
}

bool TryCraftOrToggleModule(int index)
{
	if (index < 0 || index >= TACTICAL_MODULE_COUNT)
	{
		return false;
	}
	const TacticalModuleMeta& meta = MODULE_CATALOG[index];
	if (!g_ModuleUnlocked[index])
	{
		if (g_Inventory[meta.matA] < meta.countA || g_Inventory[meta.matB] < meta.countB)
		{
			SetMessage(L"모듈 제작 재료가 부족합니다.", 3.f);
			return false;
		}
		g_Inventory[meta.matA] -= meta.countA;
		g_Inventory[meta.matB] -= meta.countB;
		g_ModuleUnlocked[index] = true;
		if (CountEquippedModules() < 2)
		{
			g_ModuleEquipped[index] = true;
			SetMessage(std::wstring(meta.name) + L" 제작 및 자동 장착 완료!", 4.f);
		}
		else
		{
			SetMessage(std::wstring(meta.name) + L" 제작 완료! (최대 2개 장착 가능)", 4.f);
		}
		CombatSound(L"Assets/Audio/breach.wav");
		return true;
	}
	if (g_ModuleEquipped[index])
	{
		g_ModuleEquipped[index] = false;
		SetMessage(std::wstring(meta.name) + L" 장착을 해제했습니다.", 3.f);
		CombatSound(L"Assets/Audio/skill.wav");
		return true;
	}
	if (CountEquippedModules() >= 2)
	{
		// Replace oldest equipped slot cleanly so 1-click swapping feels effortless
		for (int i = 0; i < TACTICAL_MODULE_COUNT; ++i)
		{
			if (g_ModuleEquipped[i])
			{
				g_ModuleEquipped[i] = false;
				break;
			}
		}
	}
	g_ModuleEquipped[index] = true;
	SetMessage(std::wstring(meta.name) + L" 전술 모듈을 장착했습니다!", 3.5f);
	CombatSound(L"Assets/Audio/skill.wav");
	return true;
}

void TriggerZoneBanner(const std::wstring& title, const std::wstring& sub)
{
	g_ZoneBannerTitle = title;
	g_ZoneBannerSub = sub;
	g_ZoneBannerMax = 3.4f;
	g_ZoneBannerTimer = g_ZoneBannerMax;
}

void TriggerLevelUpBanner(int newLevel)
{
	g_LevelUpBannerTitle = L"LEVEL UP  ·  LV." + std::to_wstring(newLevel);
	g_LevelUpBannerSub = L"최대 체력 +18   ·   공격력 +4   ·   방어력 +1   ·   체력 완전 회복";
	g_LevelUpBannerTimer = 3.6f;
	g_HealFlashTimer = 0.55f;
	if (g_PlayerActor != NULL)
	{
		Vec2 p = GetActorPosition(g_PlayerActor);
		SpawnBurst(p, 24.f, 28, 8.5f, 7.2f, 0.55f, 1.f, 0.84f, 0.28f, true);
		SpawnBurst(p, 38.f, 16, 4.5f, 5.5f, 0.48f, 0.36f, 0.94f, 1.f, true);
	}
	CombatSound(L"Assets/Audio/breach.wav");
}

void InitExplorationObjects()
{
	g_SupplyCaches.clear();
	g_MemoryHolograms.clear();
	g_AfterimageMines.clear();

	const struct CacheDef
	{
		float x, z;
		const wchar_t* label;
		ItemId a;
		int ca;
		ItemId b;
		int cb;
	} cacheDefs[10] = {
	    {-82.f, -58.f, L"나루터 외곽 보급함", ITEM_ALLOY_SCRAP, 3, ITEM_ENERGY_CELL, 1},
	    {-64.f, -104.f, L"호수 남단 비상 상자", ITEM_ALLOY_SCRAP, 2, ITEM_NANO_MEDKIT, 1},
	    {-56.f, -34.f, L"수송선 잔해 컨테이너", ITEM_ENERGY_CELL, 2, ITEM_BULWARK_PLATE, 1},
	    {-12.f, -26.f, L"새벽 초소 군수함", ITEM_ALLOY_SCRAP, 3, ITEM_BULWARK_PLATE, 1},
	    {16.f, -44.f, L"철강 회랑 보급함", ITEM_BULWARK_PLATE, 2, ITEM_ALLOY_SCRAP, 3},
	    {64.f, -18.f, L"철의 정원 공방 상자", ITEM_OVERCHARGE_CAP, 1, ITEM_ENERGY_CELL, 2},
	    {-34.f, 38.f, L"안개 협곡 정찰 상자", ITEM_ENERGY_CELL, 2, ITEM_OVERDRIVE_AMP, 1},
	    {6.f, 84.f, L"북부 고지 비상 보급함", ITEM_BULWARK_PLATE, 2, ITEM_NANO_MEDKIT, 1},
	    {46.f, 52.f, L"성소 진입로 탄약함", ITEM_OVERCHARGE_CAP, 1, ITEM_OVERDRIVE_AMP, 1},
	    {98.f, 54.f, L"별빛 성소 고대 격납함", ITEM_OVERCHARGE_CAP, 2, ITEM_BULWARK_PLATE, 2}};

	for (const auto& c : cacheDefs)
	{
		Vec2 pos = {c.x, c.z};
		if (!IsGroundPositionWalkable(pos))
		{
			pos.x += 2.5f;
			pos.z -= 2.5f;
		}
		g_SupplyCaches.push_back({pos, c.label, c.a, c.ca, c.b, c.cb, false});
	}

	const struct HoloDef
	{
		float x, z;
		const wchar_t* title;
		const wchar_t* sector;
		const wchar_t* body;
	} holoDefs[6] = {
	    {-88.f,
	     -72.f,
	     L"기록 #01 · 수송선 17호 추락 로그",
	     L"잿빛 나루터",
	     L"“성간문 폭주 직후 궤도 항로가 끊겼다. 구명정에 실린 마지막 생체 병기는 기억이 소거된 채 폐허에 떨어졌다.”"},
	    {-52.f,
	     -42.f,
	     L"기록 #02 · 봉인 수호기 A-03의 유언",
	     L"나루터 북동로",
	     L"“우리는 악의 편이 아니다. 최고 지휘 병기가 다시 깨어나 최종 명령을 반복하지 못하도록 이곳을 봉인했을 뿐이다.”"},
	    {-22.f,
	     -2.f,
	     L"기록 #03 · 교환자의 정체",
	     L"새벽 초소",
	     L"“잔해의 성소 AI ‘교환자’는 코어를 없애지 않는다. 분해된 지휘관 코어는 모두 중앙 지휘 시스템 Ω-00으로 전송된다.”"},
	    {36.f,
	     -18.f,
	     L"기록 #04 · 철의 정원 최종 생산 명령",
	     L"철의 정원",
	     L"“전쟁이 끝난 뒤에도 공장은 멈추지 않았다. 주인 잃은 병기들이 수십 년째 같은 경계 명령을 반복하고 있다.”"},
	    {-8.f,
	     52.f,
	     L"기록 #05 · 최고 지휘 병기의 진실",
	     L"안개 골짜기",
	     L"“성간문 비상 차단을 승인한 마지막 지휘 코드는 외부 침입이 아니었다. 바로 ‘당신’ 자신이 내린 최종 명령이었다.”"},
	    {68.f,
	     66.f,
	     L"기록 #06 · Ω-00의 마지막 경고",
	     L"별빛 성소",
	     L"“코어를 바쳐 강해질수록 나 또한 복원된다. 네가 거점들을 되살렸다면, 이번엔 홀로 희생하지 않는 길도 남아 있으리라.”"}};

	for (const auto& h : holoDefs)
	{
		Vec2 pos = {h.x, h.z};
		if (!IsGroundPositionWalkable(pos))
		{
			pos.x -= 2.f;
			pos.z += 2.f;
		}
		g_MemoryHolograms.push_back({pos, h.title, h.sector, h.body, false});
	}
}

int CountOpenedCaches()
{
	int n = 0;
	for (const auto& c : g_SupplyCaches)
	{
		if (c.opened)
		{
			++n;
		}
	}
	return n;
}

int CountReadHolograms()
{
	int n = 0;
	for (const auto& h : g_MemoryHolograms)
	{
		if (h.collected)
		{
			++n;
		}
	}
	return n;
}

bool TryInteractExplorationObjects(Vec2 playerPosition)
{
	for (auto& cache : g_SupplyCaches)
	{
		if (cache.opened || Distance(playerPosition, cache.position) > 2.3f)
		{
			continue;
		}
		cache.opened = true;
		g_TacticalMap.RevealArea({cache.position.x, cache.position.z}, 18.f);
		SpawnBurst(cache.position, 22.f, 20, 6.8f, 5.2f, 0.44f, 0.98f, 0.80f, 0.28f, true);
		CombatSound(L"Assets/Audio/skill.wav");
		SpawnFloatingText(cache.position, 96.f, L"보급함 회수!", FCT_STATUS);
		AddItem(cache.rewardA, cache.countA, !g_ResourceSmokeTest);
		AddItem(cache.rewardB, cache.countB, !g_ResourceSmokeTest);
		GainExperience(30);
		SetMessage(cache.label + L"을 해체해 귀중한 전술 자재를 확보했습니다! (" +
		               std::to_wstring(CountOpenedCaches()) + L"/10)",
		           4.5f);
		SaveJourney();
		return true;
	}
	for (auto& holo : g_MemoryHolograms)
	{
		if (Distance(playerPosition, holo.position) > 2.4f)
		{
			continue;
		}
		bool firstRead = !holo.collected;
		holo.collected = true;
		if (firstRead)
		{
			SpawnBurst(holo.position, 32.f, 22, 6.2f, 5.6f, 0.48f, 0.34f, 0.94f, 1.f, true);
			CombatSound(L"Assets/Audio/skill.wav");
			SpawnFloatingText(holo.position, 108.f, L"기억 복원! +45 XP", FCT_STATUS);
			GainExperience(45);
			AddItem(ITEM_ENERGY_CELL, 1, !g_ResourceSmokeTest);
			SaveJourney();
		}
		Transmission(holo.title + L"  ·  " + holo.sector, holo.body);
		return true;
	}
	return false;
}

void DrawExplorationWorldObjects(Vec2 playerPosition)
{
	// 1. Afterimage Mines (from MOD_AFTERIMAGE_MINE)
	for (const auto& mine : g_AfterimageMines)
	{
		Vec2 s = WorldToScreen(mine.position.x, mine.position.z);
		if (!IsVisibleOnScreen(s, 80.f))
		{
			continue;
		}
		float progress = 1.f - std::max(0.f, mine.timer / std::max(0.01f, mine.maxTimer));
		g_Renderer->DrawEllipse(s.x, s.z + 2.f, 44.f, 19.f, 0.98f, 0.64f, 0.24f, 0.26f, 22);
		g_Renderer->DrawEllipse(s.x, s.z + 2.f, 44.f * progress, 19.f * progress, 1.f, 0.80f, 0.32f, 0.56f, 22);
		g_Renderer->DrawEllipse(s.x, s.z + 24.f, 10.f, 10.f, 0.36f, 0.95f, 1.f, 0.85f, 14);
	}

	// 2. Field Supply Caches (10 discoverable loot containers)
	for (const auto& cache : g_SupplyCaches)
	{
		Vec2 s = WorldToScreen(cache.position.x, cache.position.z);
		if (!IsVisibleOnScreen(s, 90.f))
		{
			continue;
		}
		float pulse = 0.5f + 0.5f * sinf(g_WorldTime * 4.f + cache.position.x);
		if (!cache.opened)
		{
			g_Renderer->DrawEllipse(s.x, s.z + 2.f, 26.f + pulse * 5.f, 11.f, 0.98f, 0.78f, 0.26f, 0.28f, 20);
		}
		g_Renderer->DrawSolidRect(
		    s.x, s.z + 16.f, 30.f, 22.f, cache.opened ? 0.16f : 0.26f, cache.opened ? 0.20f : 0.32f, 0.36f, 0.95f);
		g_Renderer->DrawSolidRect(s.x,
		                          s.z + 21.f,
		                          26.f,
		                          5.f,
		                          cache.opened ? 0.34f : 0.98f,
		                          cache.opened ? 0.40f : 0.80f,
		                          cache.opened ? 0.44f : 0.28f,
		                          0.95f);
		if (!cache.opened && Distance(playerPosition, cache.position) <= 3.6f)
		{
			std::wstring prompt = L"[E] " + cache.label + L" 해체";
			float tw = g_FontRenderer.Measure(prompt, 14, true);
			g_Renderer->DrawSolidRect(s.x, s.z + 52.f, tw + 16.f, 22.f, 0.04f, 0.07f, 0.11f, 0.86f);
			DrawText(static_cast<int>(s.x + g_WindowWidth * 0.5f - tw * 0.5f),
			         static_cast<int>(s.z + g_WindowHeight * 0.5f + 45.f),
			         prompt,
			         0.98f,
			         0.84f,
			         0.36f,
			         14,
			         true);
		}
	}

	// 3. War-Era Memory Hologram Terminals (6 lore pillars)
	for (const auto& holo : g_MemoryHolograms)
	{
		Vec2 s = WorldToScreen(holo.position.x, holo.position.z);
		if (!IsVisibleOnScreen(s, 100.f))
		{
			continue;
		}
		float pulse = 0.5f + 0.5f * sinf(g_WorldTime * 3.5f + holo.position.z);
		float r = holo.collected ? 0.36f : 0.30f;
		float g = holo.collected ? 0.72f : 0.92f;
		float b = holo.collected ? 0.78f : 1.f;
		g_Renderer->DrawEllipse(s.x, s.z + 2.f, 24.f, 10.f, r, g, b, holo.collected ? 0.16f : 0.32f, 20);
		g_Renderer->DrawSolidRect(s.x, s.z + 10.f, 20.f, 12.f, 0.12f, 0.18f, 0.24f, 0.95f);
		g_Renderer->DrawSolidRect(s.x, s.z + 36.f, 12.f + pulse * 4.f, 40.f, r, g, b, holo.collected ? 0.22f : 0.42f);
		g_Renderer->DrawEllipse(s.x, s.z + 52.f + pulse * 4.f, 7.f, 7.f, 0.80f, 0.98f, 1.f, holo.collected ? 0.45f : 0.90f, 14);
		if (Distance(playerPosition, holo.position) <= 3.6f)
		{
			std::wstring prompt = holo.collected ? (L"[E] 다시 재생 · " + holo.title) : (L"[E] 홀로그램 해독 · " + holo.sector);
			float tw = g_FontRenderer.Measure(prompt, 14, true);
			g_Renderer->DrawSolidRect(s.x, s.z + 76.f, tw + 16.f, 22.f, 0.04f, 0.08f, 0.12f, 0.86f);
			DrawText(static_cast<int>(s.x + g_WindowWidth * 0.5f - tw * 0.5f),
			         static_cast<int>(s.z + g_WindowHeight * 0.5f + 69.f),
			         prompt,
			         0.42f,
			         0.94f,
			         1.f,
			         14,
			         true);
		}
	}
}

void UpdateExplorationAndModules(float deltaTime, Vec2 playerPosition)
{
	g_OverdrivePulseCd = std::max(0.f, g_OverdrivePulseCd - deltaTime);
	g_ZoneBannerTimer = std::max(0.f, g_ZoneBannerTimer - deltaTime);
	g_LevelUpBannerTimer = std::max(0.f, g_LevelUpBannerTimer - deltaTime);
	g_HealFlashTimer = std::max(0.f, g_HealFlashTimer - deltaTime);

	// Update Afterimage Mines
	for (size_t i = 0; i < g_AfterimageMines.size();)
	{
		g_AfterimageMines[i].timer -= deltaTime;
		if (g_AfterimageMines[i].timer <= 0.f)
		{
			Vec2 pos = g_AfterimageMines[i].position;
			SpawnBurst(pos, 22.f, 20, 7.5f, 6.2f, 0.42f, 0.98f, 0.68f, 0.24f, true);
			SpawnScorch(pos, 1.4f, 4.f, 0.98f, 0.62f, 0.20f, false);
			CombatSound(L"Assets/Audio/breach.wav");
			AddCameraShake(0.14f, 0.12f);
			int hits = 0;
			for (size_t e = 0; e < g_Enemies.size() && e < g_EnemyActors.size(); ++e)
			{
				if (g_Enemies[e].alive && Distance(pos, GetActorPosition(g_EnemyActors[e])) <= 3.5f)
				{
					g_Enemies[e].slowTimer = std::max(g_Enemies[e].slowTimer, 2.f);
					DamageEnemy(e, g_PlayerStats.attackPower * 1.4f, CORE_ABILITY_OVERLOAD);
					++hits;
				}
			}
			if (hits > 0)
			{
				SpawnFloatingText(pos, 96.f, L"잔상 폭파!", FCT_STATUS);
			}
			g_AfterimageMines.erase(g_AfterimageMines.begin() + static_cast<std::ptrdiff_t>(i));
			continue;
		}
		++i;
	}

	// Module: Overdrive Capacitor auto-discharge at 100% Overcharge
	if (IsModuleEquipped(MOD_OVERDRIVE_CAPACITOR) && g_Overcharge >= 99.5f && g_OverdrivePulseCd <= 0.f)
	{
		g_OverdrivePulseCd = 4.5f;
		SpawnBurst(playerPosition, 24.f, 26, 8.8f, 7.2f, 0.48f, 1.f, 0.44f, 0.22f, true);
		CombatSound(L"Assets/Audio/breach.wav");
		AddCameraShake(0.18f, 0.14f);
		SpawnFloatingText(playerPosition, 110.f, L"과부하 방전!", FCT_STATUS);
		for (size_t e = 0; e < g_Enemies.size() && e < g_EnemyActors.size(); ++e)
		{
			if (g_Enemies[e].alive && !g_Enemies[e].peaceful &&
			    Distance(playerPosition, GetActorPosition(g_EnemyActors[e])) <= 4.6f)
			{
				DamageEnemy(e, g_PlayerStats.attackPower * 1.25f, CORE_ABILITY_OVERLOAD);
			}
		}
		for (size_t p = 0; p < g_EnemyProjectiles.size();)
		{
			if (Distance(playerPosition, g_EnemyProjectiles[p].position) <= 4.8f)
			{
				g_EnemyProjectiles.erase(g_EnemyProjectiles.begin() + static_cast<std::ptrdiff_t>(p));
				continue;
			}
			++p;
		}
	}

	// Region Entry Banner detection
	int zoneId = -1;
	if (Distance(playerPosition, {g_World.lake.x, g_World.lake.z}) <= 14.f)
	{
		zoneId = 10;
	}
	else
	{
		int town = g_World.TownAt({playerPosition.x, playerPosition.z});
		if (town >= 0 && town < 5)
		{
			zoneId = town;
		}
	}
	if (zoneId != g_LastZoneId)
	{
		if (zoneId >= 0 && g_LastZoneId != -1)
		{
			if (zoneId == 10)
			{
				TriggerZoneBanner(L"잿빛 호수", L"ASHEN BASIN  ·  정화 구역");
			}
			else if (zoneId < static_cast<int>(g_World.towns.size()))
			{
				const wchar_t* engSubs[5] = {L"ASH HARBOR  ·  추락선 정착지",
				                             L"DAWN OUTPOST  ·  중앙 분기 전초",
				                             L"IRON GARDEN  ·  동부 공업 폐허",
				                             L"MIST HOLLOW  ·  북부 안개 협곡",
				                             L"STAR SANCTUM  ·  최종 성간문 유적"};
				std::wstring name = Utf8ToWide(g_World.towns[zoneId].name);
				std::wstring status = g_TownReclaimed[zoneId] ? L"  [개척 완료]" : L"  [미개척 폐허]";
				TriggerZoneBanner(name, std::wstring(engSubs[zoneId]) + status);
			}
		}
		g_LastZoneId = zoneId;
	}

	// Update lightweight ambient atmospheric motes
	if (!g_AmbientMotesInit)
	{
		for (int i = 0; i < 36; ++i)
		{
			g_AmbientMotes[i].x = static_cast<float>((i * 197) % 1280) - 640.f;
			g_AmbientMotes[i].y = static_cast<float>((i * 131) % 800) - 400.f;
			g_AmbientMotes[i].vx = -12.f - static_cast<float>(i % 7) * 3.5f;
			g_AmbientMotes[i].vy = 9.f + static_cast<float>(i % 5) * 4.f;
			g_AmbientMotes[i].size = 1.6f + static_cast<float>(i % 3) * 0.9f;
			g_AmbientMotes[i].phase = static_cast<float>(i) * 0.7f;
		}
		g_AmbientMotesInit = true;
	}
	float halfW = g_WindowWidth * 0.5f + 20.f;
	float halfH = g_WindowHeight * 0.5f + 20.f;
	for (auto& m : g_AmbientMotes)
	{
		m.x += (m.vx + sinf(g_WorldTime * 1.4f + m.phase) * 8.f) * deltaTime;
		m.y += m.vy * deltaTime;
		if (m.x < -halfW)
		{
			m.x += halfW * 2.f;
		}
		if (m.y > halfH)
		{
			m.y -= halfH * 2.f;
		}
	}
}

void DrawAmbientMotesAndBanners(Vec2 playerPosition)
{
	// 1. Atmospheric drifting motes (golden embers in reclaimed towns, crimson near boss, cold ash in wilds)
	int townNow = g_World.TownAt({playerPosition.x, playerPosition.z});
	bool inWarmTown = (townNow >= 0 && townNow < 5 && g_TownReclaimed[townNow]);
	bool bossNear = false;
	for (size_t i = 0; i < g_Enemies.size() && i < g_EnemyActors.size(); ++i)
	{
		if (g_Enemies[i].alive && g_Enemies[i].archetype == ENEMY_ALPHA &&
		    Distance(playerPosition, GetActorPosition(g_EnemyActors[i])) <= 18.f)
		{
			bossNear = true;
			break;
		}
	}
	float mr = bossNear ? 1.f : (inWarmTown ? 0.98f : 0.62f);
	float mg = bossNear ? 0.30f : (inWarmTown ? 0.78f : 0.76f);
	float mb = bossNear ? 0.22f : (inWarmTown ? 0.34f : 0.80f);
	for (const auto& m : g_AmbientMotes)
	{
		float a = (0.16f + 0.14f * sinf(g_WorldTime * 2.4f + m.phase)) * (inWarmTown || bossNear ? 1.25f : 0.85f);
		g_Renderer->DrawEllipse(m.x, m.y, m.size, m.size, mr, mg, mb, a, 8);
	}

	// 2. Soft heal / level-up screen border pulse + Low-HP pulse warning
	if (g_HealFlashTimer > 0.f)
	{
		float a = std::min(0.24f, g_HealFlashTimer * 0.42f);
		g_Renderer->DrawSolidRect(0.f, g_WindowHeight * 0.5f - 6.f, static_cast<float>(g_WindowWidth), 12.f, 0.36f, 0.98f, 0.64f, a);
		g_Renderer->DrawSolidRect(0.f, -g_WindowHeight * 0.5f + 6.f, static_cast<float>(g_WindowWidth), 12.f, 0.36f, 0.98f, 0.64f, a);
	}
	float hpRatio = g_PlayerStats.health / std::max(1.f, g_PlayerStats.maxHealth);
	if (hpRatio <= 0.30f && !g_Title && !g_ShowWorldMap && !g_InventoryOpen && !g_PauseMenuOpen)
	{
		float pulse = 0.5f + 0.5f * sinf(g_WorldTime * 7.5f);
		std::wstring warn = g_Inventory[ITEM_NANO_MEDKIT] > 0 ? L"저체력 경고!  [H] 의료 나노킷 사용"
		                                                      : L"저체력 경고!  거점 봉화에서 회복하세요";
		float ww = g_FontRenderer.Measure(warn, 15, true) + 28.f;
		float wx = (g_WindowWidth - ww) * 0.5f;
		float wy = 84.f;
		UiPanel(wx, wy, ww, 32.f, 0.98f, 0.24f, 0.22f, 0.62f + pulse * 0.35f);
		UiText(wx + 14.f, wy + 7.f, warn, 1.f, 0.52f + pulse * 0.3f, 0.44f, 15, true);
	}

	// 3. Active Module & Overdrive Buff Status Strip (just above bottom-left HP bar)
	if (!g_Title && !g_ShowWorldMap && !g_InventoryOpen && !g_PauseMenuOpen && !g_EndingChoiceOpen)
	{
		float stripLeft = 18.f;
		float stripTop = static_cast<float>(g_WindowHeight) - 122.f;
		if (g_OverdriveTimer > 0.f)
		{
			float barW = 248.f;
			UiPanel(stripLeft, stripTop - 32.f, barW, 26.f, 1.f, 0.78f, 0.24f);
			float frac = std::min(1.f, g_OverdriveTimer / 12.f);
			float bx = stripLeft + 8.f + (barW - 16.f) * frac * 0.5f - g_WindowWidth * 0.5f;
			float by = g_WindowHeight * 0.5f - (stripTop - 13.f);
			g_Renderer->DrawSolidRect(bx, by, (barW - 16.f) * frac, 4.f, 1.f, 0.80f, 0.26f, 0.95f);
			UiText(stripLeft + 10.f,
			       stripTop - 29.f,
			       L"과충전 앰플 활성  " + std::to_wstring(static_cast<int>(ceilf(g_OverdriveTimer))) + L"s",
			       1.f,
			       0.88f,
			       0.40f,
			       12,
			       true);
		}
		std::wstring mods;
		for (int i = 0; i < TACTICAL_MODULE_COUNT; ++i)
		{
			if (IsModuleEquipped(static_cast<TacticalModuleId>(i)))
			{
				if (!mods.empty())
				{
					mods += L"  ·  ";
				}
				mods += MODULE_CATALOG[i].name;
			}
		}
		if (!mods.empty())
		{
			std::wstring line = L"모듈: " + mods;
			float mw = g_FontRenderer.Measure(line, 12, true) + 20.f;
			UiPanel(stripLeft, stripTop, mw, 24.f, 0.34f, 0.90f, 0.96f, 0.88f);
			UiText(stripLeft + 10.f, stripTop + 5.f, line, 0.52f, 0.94f, 0.98f, 12, true);
		}
	}

	// 4. Cinematic Region Entry Banner (Elden-Ring-style fading zone title)
	if (g_ZoneBannerTimer > 0.f && !g_Title && !g_ShowWorldMap && !g_InventoryOpen && !g_PauseMenuOpen)
	{
		float alpha = 1.f;
		if (g_ZoneBannerTimer > g_ZoneBannerMax - 0.5f)
		{
			alpha = (g_ZoneBannerMax - g_ZoneBannerTimer) / 0.5f;
		}
		else if (g_ZoneBannerTimer < 0.7f)
		{
			alpha = g_ZoneBannerTimer / 0.7f;
		}
		float bw = 460.f;
		float left = (g_WindowWidth - bw) * 0.5f;
		float top = 112.f;
		UiPanel(left, top, bw, 70.f, 0.96f, 0.78f, 0.34f, alpha * 0.88f);
		float tw = g_FontRenderer.Measure(g_ZoneBannerTitle, 24, true);
		float sw = g_FontRenderer.Measure(g_ZoneBannerSub, 13);
		UiText(left + (bw - tw) * 0.5f, top + 12.f, g_ZoneBannerTitle, 0.98f, 0.94f, 0.82f, 24, true);
		UiText(left + (bw - sw) * 0.5f, top + 45.f, g_ZoneBannerSub, 0.62f, 0.84f, 0.90f, 13);
	}

	// 5. Level-Up Celebration Banner
	if (g_LevelUpBannerTimer > 0.f && !g_Title && !g_ShowWorldMap && !g_InventoryOpen)
	{
		float alpha = std::min(1.f, g_LevelUpBannerTimer / 0.6f);
		float bw = 480.f;
		float left = (g_WindowWidth - bw) * 0.5f;
		float top = 192.f;
		UiPanel(left, top, bw, 66.f, 1.f, 0.84f, 0.28f, alpha * 0.94f);
		float tw = g_FontRenderer.Measure(g_LevelUpBannerTitle, 22, true);
		float sw = g_FontRenderer.Measure(g_LevelUpBannerSub, 13);
		UiText(left + (bw - tw) * 0.5f, top + 11.f, g_LevelUpBannerTitle, 1.f, 0.88f, 0.36f, 22, true);
		UiText(left + (bw - sw) * 0.5f, top + 42.f, g_LevelUpBannerSub, 0.92f, 0.96f, 0.98f, 13);
	}
}

void DrawCodexJournal()
{
	g_Renderer->DrawSolidRect(0.f,
	                          0.f,
	                          static_cast<float>(g_WindowWidth),
	                          static_cast<float>(g_WindowHeight),
	                          0.01f,
	                          0.02f,
	                          0.035f,
	                          0.82f);
	float w = std::min(860.f, g_WindowWidth - 40.f);
	float h = std::min(560.f, g_WindowHeight - 48.f);
	float left = (g_WindowWidth - w) * 0.5f;
	float top = (g_WindowHeight - h) * 0.5f;
	UiPanel(left, top, w, h, 0.32f, 0.88f, 0.94f);
	UiText(left + 24.f, top + 16.f, L"항해 수첩 & 전술 도감  //  FIELD CODEX", 0.38f, 0.92f, 0.96f, 22, true);
	UiText(left + w - 180.f, top + 22.f, L"[1~3 탭]  [N / ESC 닫기]", 0.62f, 0.76f, 0.82f, 13);

	const wchar_t* tabLabels[3] = {L"[1] 거점 개척 · 보스 현황",
	                               L"[2] 전쟁 홀로그램 기록",
	                               L"[3] 전투 · 탐사 통계"};
	float tabW = (w - 64.f) / 3.f;
	for (int t = 0; t < 3; ++t)
	{
		float tx = left + 24.f + static_cast<float>(t) * (tabW + 8.f);
		float ty = top + 54.f;
		g_JournalTabRects[t] = {tx, ty, tabW, 34.f};
		bool active = (g_JournalTab == t);
		UiPanel(tx,
		        ty,
		        tabW,
		        34.f,
		        active ? 0.98f : 0.32f,
		        active ? 0.78f : 0.68f,
		        active ? 0.30f : 0.76f);
		UiText(tx + 14.f, ty + 8.f, tabLabels[t], active ? 1.f : 0.76f, active ? 0.92f : 0.86f, 0.94f, 14, active);
	}

	float bodyTop = top + 104.f;
	if (g_JournalTab == 0)
	{
		UiText(left + 24.f, bodyTop, L"개척 거점 현황 (" + std::to_wstring(CountReclaimedTowns()) + L"/5)", 0.98f, 0.82f, 0.38f, 16, true);
		for (size_t i = 0; i < g_World.towns.size() && i < 5; ++i)
		{
			float ry = bodyTop + 28.f + static_cast<float>(i) * 44.f;
			bool lit = g_TownReclaimed[i];
			UiPanel(left + 24.f, ry, w * 0.46f, 38.f, lit ? 0.34f : 0.76f, lit ? 0.92f : 0.32f, lit ? 0.76f : 0.28f);
			UiText(left + 36.f, ry + 10.f, Utf8ToWide(g_World.towns[i].name), 0.92f, 0.96f, 0.98f, 15, true);
			std::wstring st = lit ? L"전력 점화 · 빠른 이동 가능" : L"미개척 폐허";
			float sw = g_FontRenderer.Measure(st, 13, true);
			UiText(left + 24.f + w * 0.46f - sw - 12.f, ry + 11.f, st, lit ? 0.42f : 0.96f, lit ? 0.96f : 0.48f, lit ? 0.68f : 0.38f, 13, true);
		}
		float rightX = left + 40.f + w * 0.46f;
		float rightW = w - (rightX - left) - 24.f;
		UiText(rightX, bodyTop, L"구역 수호 보스 토벌 현황", 1.f, 0.46f, 0.36f, 16, true);
		const wchar_t* bossNames[5] = {L"봉인 수호기 A-03 (나루터)",
		                               L"돌격 지휘기 V-01 (새벽 초소)",
		                               L"공성 포격기 B-07 (철의 정원)",
		                               L"환영 암살기 S-09 (안개 골짜기)",
		                               L"중앙 감시자 Ω-00 (별빛 성소)"};
		bool bossAlive[5] = {false, false, false, false, false};
		for (const auto& e : g_Enemies)
		{
			if (e.archetype == ENEMY_ALPHA && e.alive && e.bossVariant >= 0 && e.bossVariant < 5)
			{
				bossAlive[e.bossVariant] = true;
			}
		}
		for (int b = 0; b < 5; ++b)
		{
			float ry = bodyTop + 28.f + static_cast<float>(b) * 44.f;
			bool alive = bossAlive[b];
			UiPanel(rightX, ry, rightW, 38.f, alive ? 0.92f : 0.36f, alive ? 0.32f : 0.88f, alive ? 0.26f : 0.56f);
			UiText(rightX + 12.f, ry + 10.f, bossNames[b], 0.92f, 0.95f, 0.98f, 14, true);
			std::wstring st = alive ? L"활동 중" : L"격파 완료";
			float sw = g_FontRenderer.Measure(st, 13, true);
			UiText(rightX + rightW - sw - 12.f, ry + 11.f, st, alive ? 1.f : 0.42f, alive ? 0.46f : 0.96f, alive ? 0.36f : 0.62f, 13, true);
		}
		// Ship 17 episode note summary at bottom
		float noteTop = bodyTop + 266.f;
		UiPanel(left + 24.f, noteTop, w - 48.f, 146.f, 0.36f, 0.86f, 0.92f);
		UiText(left + 40.f, noteTop + 12.f, L"열일곱 호 수송선 단서 · 중앙 지휘 동기화", 0.40f, 0.92f, 0.96f, 15, true);
		std::wstring clue1 = g_Trip.tag ? L"금속 이름표 확보 (열일곱 호 / 좌석 08)" : L"정비로 울타리 단서 미조사";
		std::wstring clue2 = g_Trip.decoded ? L"회전 안테나 녹음 해독 완료" : L"회전 안테나 전파 미해독 (정지장 활용)";
		std::wstring clue3 = L"지휘관 등가교환 누적: " + std::to_wstring(g_ExchangeEscalation) +
		                     L"회  (2회 이상 시 최종 보스 Ω-00 패턴 강화)";
		UiText(left + 40.f, noteTop + 44.f, L"• " + clue1, 0.88f, 0.93f, 0.96f, 14);
		UiText(left + 40.f, noteTop + 72.f, L"• " + clue2, 0.88f, 0.93f, 0.96f, 14);
		UiText(left + 40.f, noteTop + 102.f, L"• " + clue3, 0.98f, 0.78f, 0.36f, 14, true);
	}
	else if (g_JournalTab == 1)
	{
		UiText(left + 24.f,
		       bodyTop,
		       L"복원한 전쟁 홀로그램 기록 (" + std::to_wstring(CountReadHolograms()) + L"/6)",
		       0.42f,
		       0.94f,
		       1.f,
		       16,
		       true);
		for (size_t i = 0; i < g_MemoryHolograms.size(); ++i)
		{
			const auto& holo = g_MemoryHolograms[i];
			float ry = bodyTop + 28.f + static_cast<float>(i) * 68.f;
			UiPanel(left + 24.f,
			        ry,
			        w - 48.f,
			        60.f,
			        holo.collected ? 0.36f : 0.36f,
			        holo.collected ? 0.92f : 0.42f,
			        holo.collected ? 0.98f : 0.48f);
			UiText(left + 38.f,
			       ry + 8.f,
			       holo.collected ? (holo.title + L"  ·  " + holo.sector)
			                      : (L"미복원 기록 #" + std::to_wstring(i + 1) + L"  ·  " + holo.sector + L" 일대 탐색"),
			       holo.collected ? 0.44f : 0.58f,
			       holo.collected ? 0.94f : 0.64f,
			       holo.collected ? 1.f : 0.70f,
			       14,
			       holo.collected);
			UiWrappedText(left + 38.f,
			              ry + 30.f,
			              w - 76.f,
			              holo.collected ? holo.body : L"필드 곳곳의 청록색 전쟁 홀로그램 단말기를 찾아 [E]로 해독하세요.",
			              holo.collected ? 0.88f : 0.52f,
			              holo.collected ? 0.93f : 0.58f,
			              holo.collected ? 0.96f : 0.64f,
			              13);
		}
	}
	else
	{
		UiText(left + 24.f, bodyTop, L"전투 · 탐사 누적 기록", 0.98f, 0.82f, 0.38f, 16, true);
		UiPanel(left + 24.f, bodyTop + 30.f, w - 48.f, 260.f, 0.34f, 0.88f, 0.94f);
		const std::wstring stats[] = {
		    L"현재 레벨 / 능력치:  LV." + std::to_wstring(g_PlayerStats.level) + L"   (HP " +
		        std::to_wstring(static_cast<int>(g_PlayerStats.maxHealth)) + L" · 공격 " +
		        std::to_wstring(static_cast<int>(g_PlayerStats.attackPower)) + L" · 방어 " +
		        std::to_wstring(static_cast<int>(g_PlayerStats.defense)) + L")",
		    L"지도 탐사율:  " + std::to_wstring(g_TacticalMap.ExploredPercent()) + L"%   ·   개척 거점:  " +
		        std::to_wstring(CountReclaimedTowns()) + L" / 5",
		    L"적 병기 처치 수:  " + std::to_wstring(g_TotalKills) + L"체",
		    L"에너지 블레이드 탄막 패링 성공:  " + std::to_wstring(g_TotalParries) + L"회",
		    L"저스트 회피 반격 성공:  " + std::to_wstring(g_TotalJustDodges) + L"회",
		    L"전술 보급함 회수:  " + std::to_wstring(CountOpenedCaches()) + L" / 10   ·   홀로그램 해독:  " +
		        std::to_wstring(CountReadHolograms()) + L" / 6"};
		for (int s = 0; s < 6; ++s)
		{
			UiText(left + 44.f, bodyTop + 48.f + static_cast<float>(s) * 38.f, stats[s], 0.90f, 0.95f, 0.98f, 16);
		}
		std::wstring eq = L"장착 중인 전술 모듈: ";
		int eqCnt = 0;
		for (int i = 0; i < TACTICAL_MODULE_COUNT; ++i)
		{
			if (IsModuleEquipped(static_cast<TacticalModuleId>(i)))
			{
				if (eqCnt > 0)
				{
					eq += L"  /  ";
				}
				eq += MODULE_CATALOG[i].name;
				++eqCnt;
			}
		}
		if (eqCnt == 0)
		{
			eq += L"없음  ([I] 인벤토리 → 전술 모듈 탭에서 제작 및 장착 가능)";
		}
		UiPanel(left + 24.f, bodyTop + 308.f, w - 48.f, 64.f, 0.98f, 0.78f, 0.32f);
		UiText(left + 44.f, bodyTop + 328.f, eq, 0.98f, 0.86f, 0.42f, 15, true);
	}
}
