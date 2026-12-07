#include "stdafx.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <cstdlib>
#include <iostream>
#include <map>
#include <sstream>
#include <iomanip>
#include <string>
#include <vector>
#include "Dependencies\glew.h"
#include "Dependencies\freeglut.h"
#include "ModelCache.h"
#include "MonitoringServer.h"
#include "PerformanceProfiler.h"
#include "Renderer.h"
#include "SceneGraph.h"
#include "MeshAssets.h"
#include "WorldSimulation.h"
#include "FontRenderer.h"
#include "TacticalMap.h"
#include "AudioEngine.h"
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")

namespace
{
	const int INITIAL_WIDTH = 1280;
	const int INITIAL_HEIGHT = 800;
	const float TILE_HALF_WIDTH = 30.f;
	const float TILE_HALF_HEIGHT = 15.f;
	const float INTERACTION_DISTANCE = 1.45f;
	const float PLAYER_ACCELERATION_RESPONSE = 19.f;
	const float PLAYER_DECELERATION_RESPONSE = 24.f;
	const float CAMERA_FOLLOW_RESPONSE = 8.f;
	const float PROJECTILE_SPEED = 18.f;
	const float PROJECTILE_LIFETIME = 1.15f;
	const float PROJECTILE_HIT_RADIUS = 0.44f;
	const size_t MAX_PROJECTILES = 48;
	const float MONITORING_PUBLISH_INTERVAL = 0.25f;
	const float DODGE_SPEED = 13.5f;
	const float DODGE_DURATION = 0.18f;
	const float DODGE_INVULNERABILITY = 0.32f;
	const float DODGE_COOLDOWN = 0.80f;
	const float WORLD_HALF_EXTENT = 150.f;

	struct Vec2
	{
		float x;
		float z;
	};

	struct Npc
	{
		const wchar_t* name;
		const wchar_t* dialogue;
		Vec2 position;
		float r;
		float g;
		float b;
	};

	enum EnemyArchetype
	{
		ENEMY_STALKER,
		ENEMY_SPITTER,
		ENEMY_BULWARK,
		ENEMY_ALPHA
	};

	enum EnemyAttackState
	{
		ENEMY_ATTACK_READY,
		ENEMY_ATTACK_WINDUP,
		ENEMY_ATTACK_LEAP,
		ENEMY_ATTACK_RECOVERY
	};

	enum CoreAbility
	{
		CORE_ABILITY_NONE,
		CORE_ABILITY_PIERCE,
		CORE_ABILITY_STASIS,
		CORE_ABILITY_SIPHON,
		CORE_ABILITY_OVERLOAD,
		CORE_ABILITY_COUNT
	};

	enum ItemId
	{
		ITEM_ALLOY_SCRAP = 0,
		ITEM_ENERGY_CELL = 1,
		ITEM_BULWARK_PLATE = 2,
		ITEM_OVERCHARGE_CAP = 3,
		ITEM_NANO_MEDKIT = 4,
		ITEM_OVERDRIVE_AMP = 5,
		ITEM_COUNT
	};

	struct ItemMeta
	{
		const wchar_t* name;
		const wchar_t* category;
		const wchar_t* description;
		const wchar_t* usage;
		int iconCell;
		float red;
		float green;
		float blue;
		bool consumable;
	};

	const ItemMeta ITEM_CATALOG[ITEM_COUNT] = {
	    {L"합금 파편",
	     L"기본 재료",
	     L"전쟁 병기의 장갑에서 회수한 고강도 합금 조각입니다.",
	     L"사용처: [I] 인벤토리에서 무기·장갑·부스터 강화 및 나노킷 제작",
	     0,
	     0.74f,
	     0.86f,
	     0.92f,
	     false},
	    {L"전술 에너지 셀",
	     L"희귀 재료",
	     L"포격 드론과 정예 병기에서 추출한 고밀도 전지입니다.",
	     L"사용처: [I] 인벤토리에서 무기·냉각기 개조 및 앰플·나노킷 제작",
	     2,
	     0.32f,
	     0.90f,
	     1.f,
	     false},
	    {L"방벽 합금판",
	     L"희귀 재료",
	     L"방벽 기체의 전면 실드를 구성하던 내충격 금속판입니다.",
	     L"사용처: [I] 인벤토리에서 외골격 장갑 및 추력 부스터 개조",
	     3,
	     0.42f,
	     0.96f,
	     0.64f,
	     false},
	    {L"과충전 축전기",
	     L"고급 재료",
	     L"정예 개체와 보스의 출력 회로에서 얻은 희귀 증폭 부품입니다.",
	     L"사용처: [I] 인벤토리에서 코어 냉각기 개조 및 과충전 앰플 제작",
	     4,
	     1.f,
	     0.66f,
	     0.22f,
	     false},
	    {L"의료 나노킷",
	     L"소비 아이템",
	     L"손상된 생체 병기 조직을 즉시 봉합하는 응급 회복 키트입니다.",
	     L"사용처: 전투 중 [H] 키 또는 [I] 인벤토리에서 즉시 체력 60% 회복",
	     3,
	     0.36f,
	     0.98f,
	     0.54f,
	     true},
	    {L"전술 과충전 앰플",
	     L"소비 아이템",
	     L"코어 출력을 임계치까지 끌어올리는 일회용 전술 증폭제입니다.",
	     L"사용처: 전투 중 [G] 키로 12초간 무한 과충전 + 공격력 35% 증가",
	     1,
	     1.f,
	     0.76f,
	     0.26f,
	     true}};

	struct LootToast
	{
		std::wstring title;
		std::wstring usage;
		int iconCell = 0;
		float red = 0.34f;
		float green = 0.90f;
		float blue = 0.98f;
		float life = 4.6f;
		float maxLife = 4.6f;
	};

	struct UiRect
	{
		float left = 0.f;
		float top = 0.f;
		float width = 0.f;
		float height = 0.f;
	};

	struct Enemy
	{
		float pushTime = 0.f;
		Vec2 pushDirection{};
		float fieldTime = 0.f;
		Vec2 fieldCenter{};
		Vec2 leapStart{};
		float respawnTimer = 0.f;
		float yaw = 0.f;
		bool moving = false;
		bool provoked = false;
		int level = 1;
		bool elite = false;
		bool finalBoss = false;
		int bossVariant = 0; // 0:A-03, 1:V-01(Dawn), 2:B-07(Iron), 3:S-09(Mist), 4:Omega-00(Star)
		bool peaceful = false;
		bool hound = false;
		bool phaseTwo = false;
		int bossPattern = 0;
		float shield = 0.f;
		float maxShield = 0.f;
		float stunTimer = 0.f;
		float dashTime = 0.f;
		Vec2 dashDirection{};
		float alertTimer = 0.f;
		int burstRemaining = 0;
		float burstTimer = 0.f;
		float strafeSign = 1.f;
		float displayHealth = 0.f;
		Vec2 spawnPosition;
		Vec2 home;
		Vec2 attackTarget;
		float health;
		float maxHealth;
		float attackCooldown;
		float attackStateTimer;
		float slowTimer;
		float hitFlash;
		float damageTextTimer = 0.f;
		int lastDamage = 0;
		float scale;
		int experienceReward;
		EnemyArchetype archetype;
		EnemyAttackState attackState;
		bool alive;
	};

	struct Projectile
	{
		Vec2 velocity;
		float damage;
		float remainingLifetime;
		CoreAbility coreAbility;
		int remainingHits;
		int lastHitEnemyIndex;
		bool empowered;
		bool active;
	};

	enum LootType
	{
		LOOT_CORE,
		LOOT_MEDICINE
	};

	struct LootDrop
	{
		Vec2 spawnPosition;
		LootType type;
		CoreAbility coreAbility;
		bool active;
	};

	struct PlayerStats
	{
		int level;
		int experience;
		int experienceToNextLevel;
		float health;
		float maxHealth;
		float attackPower;
		float defense;
		float moveSpeed;
	};

	enum QuestState
	{
		QUEST_MEET_ARCHIVIST,
		QUEST_COLLECT_CORES,
		QUEST_EXCHANGE_CORES,
		QUEST_CLEANSE_LAKE,
		QUEST_RETURN_TO_ARCHIVIST,
		QUEST_COMPLETE
	};

	Renderer* g_Renderer = NULL;
	ModelCache g_ModelCache;
	MeshAssets g_MeshAssets;
	WorldSimulation g_World;
	FontRenderer g_FontRenderer;
	TacticalMap g_TacticalMap;
	float g_MapZoom = 1.f;
	WorldPoint g_MapFocus;
	bool g_MapDragging = false;
	bool g_MapFollowPlayer = true;
	float g_MapOpacity = 0.92f;
	int g_MapMouseX = 0, g_MapMouseY = 0;
	MonitoringServer g_MonitoringServer;
	PerformanceProfiler g_PerformanceProfiler;
	SceneGraph g_SceneGraph;
	Actor* g_PlayerActor = NULL;
	Actor* g_PurifierActor = NULL;
	Actor* g_ExchangeActor = NULL;
	std::vector<Actor*> g_TerrainTiles;
	int g_TerrainAnchorX = -9999, g_TerrainAnchorZ = -9999;
	float g_PlayerJumpStart = -100.f;
	float g_PlayerAttackStart = -100.f;
	bool g_ShowWorldMap = false;
	bool g_TrackBoss = false;
	bool g_ResourceSmokeTest = false;
	bool g_WildlifeSmokeTest = false;
	bool g_LakeSmokeTest = false;
	bool g_SmallSmokeTest = false;
	bool g_MapSmokeTest = false;
	bool g_InventorySmokeTest = false;
	bool g_ModulesSmokeTest = false;
	bool g_PauseSmokeTest = false;
	bool g_JournalSmokeTest = false;
	bool g_EndingSmokeTest = false;
	int g_ResourceSmokeFrames = 0;
	Actor* g_WildernessRoot = NULL;
	Actor* g_ProjectileRoot = NULL;
	std::vector<Actor*> g_BuildingActors;
	std::vector<Actor*> g_VillagePropActors;
	std::vector<Actor*> g_NpcActors;
	std::vector<Actor*> g_EnemyActors;
	std::vector<Actor*> g_ProjectileActors;
	std::vector<Actor*> g_LootActors;
	Actor* g_QuestCoreActors[3] = {NULL, NULL, NULL};
	size_t g_RenderQueueActorCount = 0;
	size_t g_ActorsOutsideView = 0;
	int g_WindowWidth = INITIAL_WIDTH;
	int g_WindowHeight = INITIAL_HEIGHT;
	int g_LastTimeMs = 0;
	float g_WorldTime = 0.f;
	Vec2 PLAYER_START = {-0.8f, 0.8f};
	bool g_PlayerMoving = false;
	bool g_WalkMode = false;
	Vec2 g_PlayerVelocity = {0.f, 0.f};
	Vec2 g_CameraPosition = PLAYER_START;
	Vec2 g_CameraShakeWorld = {0.f, 0.f};
	float g_CameraShakeTime = 0.f;
	float g_CameraShakeDuration = 0.f;
	float g_CameraShakeIntensity = 0.f;
	float g_HitStopTimer = 0.f;
	int g_MouseX = INITIAL_WIDTH / 2;
	int g_MouseY = INITIAL_HEIGHT / 2;
	bool g_MouseAimActive = false;
	bool g_LeftMouseDown = false;
	float g_CrosshairSpread = 0.f;
	float g_DashGhostTimer = 0.f;
	float g_CombatFaceTimer = 0.f;
	bool g_LastMoveFlipX = false;
	Vec2 g_LastMapRevealPos = {-9999.f, -9999.f};
	Vec2 g_PlayerFacing = {0.7071068f, 0.7071068f};
	bool g_KeyDown[256] = {false};
	bool g_AttackRequested = false;
	bool g_DodgeRequested = false;
	bool g_MeleeRequested = false;
	float g_AttackCooldown = 0.f;
	float g_AttackEffectTimer = 0.f;
	float g_MeleeCooldown = 0.f;
	float g_DodgeTimer = 0.f;
	float g_DodgeCooldown = 0.f;
	float g_DashEmpowerTimer = 0.f;
	float g_PlayerInvulnerabilityTimer = 0.f;
	float g_PlayerHitFlash = 0.f;
	float g_PlayerRecoilTimer = 0.f;
	Vec2 g_PlayerRecoilDir = {0.f, 0.f};
	float g_DustTimer = 0.f;
	int g_ShotComboCount = 0;
	int g_ComboHits = 0;
	float g_ComboTimer = 0.f;
	float g_Overcharge = 0.f;
	Vec2 g_DodgeDirection = {0.f, 0.f};
	PlayerStats g_PlayerStats = {1, 0, 60, 100.f, 100.f, 14.f, 2.f, 5.2f};
	float g_PlayerDisplayHealth = 100.f;
	int g_CombatCoreCount = 0;

	struct SkillEffect
	{
		Actor* actor = nullptr;
		float remaining = 0.f;
		float pulse = 0.f;
		Vec2 end{};
		size_t target = 0;
	};

	SkillEffect g_Skills[CORE_ABILITY_COUNT];
	float g_SkillCooldown[CORE_ABILITY_COUNT]{};
	float g_PlayerSlow = 0.f;
	const wchar_t* SKILL_NAMES[] = {L"펄스 노바", L"오비탈 레일", L"크라이오 돔", L"사이펀 스톰", L"슈퍼노바"};
	const float FIELD_RADIUS = 2.4f;
	const float LEAP_TIME = 0.52f;

	struct CombatParticle
	{
		Vec2 position;
		float height;
		Vec2 velocity;
		float verticalVelocity;
		float life;
		float maxLife;
		float size;
		float red;
		float green;
		float blue;
		bool ring;
	};

	struct BeamTrail
	{
		Vec2 start;
		Vec2 end;
		float life;
		float maxLife;
		float width;
		float red;
		float green;
		float blue;
	};

	struct DashGhost
	{
		Vec2 position;
		int frame;
		bool mirror;
		float life;
		float maxLife;
	};

	enum FloatingTextKind
	{
		FCT_NORMAL,
		FCT_CRIT,
		FCT_RESIST,
		FCT_PLAYER_HIT,
		FCT_HEAL,
		FCT_STATUS
	};

	struct FloatingText
	{
		Vec2 position;
		float height;
		float vx;
		float vy;
		float life;
		float maxLife;
		std::wstring text;
		FloatingTextKind kind;
	};

	struct EnemyProjectile
	{
		Vec2 position;
		Vec2 velocity;
		float damage;
		float radius;
		float life;
		bool leavesField;
		size_t ownerIndex;
		float red;
		float green;
		float blue;
	};

	struct SlashArc
	{
		Vec2 origin;
		Vec2 direction;
		float radius;
		float life;
		float maxLife;
		float red;
		float green;
		float blue;
		bool parried;
	};

	struct GroundScorch
	{
		Vec2 position;
		float radius;
		float life;
		float maxLife;
		float red;
		float green;
		float blue;
		bool smolder;
	};

	struct ShellCasing
	{
		Vec2 position;
		float height;
		Vec2 velocity;
		float verticalVelocity;
		float life;
		float maxLife;
	};

	struct MagneticOrb
	{
		Vec2 position;
		float height;
		Vec2 velocity;
		float delay;
		float life;
		int expValue;
		float overchargeValue;
		float red;
		float green;
		float blue;
	};

	struct FieldBeacon
	{
		Vec2 position;
		std::wstring label;
		int killsRequired = 3;
		int killsProgress = 0;
		bool purified = false;
	};

	std::vector<CombatParticle> g_Particles;
	std::vector<BeamTrail> g_BeamTrails;
	std::vector<DashGhost> g_DashGhosts;
	std::vector<FloatingText> g_FloatingTexts;
	std::vector<EnemyProjectile> g_EnemyProjectiles;
	std::vector<SlashArc> g_SlashArcs;
	std::vector<GroundScorch> g_Scorches;
	std::vector<ShellCasing> g_ShellCasings;
	std::vector<MagneticOrb> g_MagneticOrbs;
	std::vector<FieldBeacon> g_FieldBeacons;

	AudioEngine g_AudioEngine;

	void ShutdownAudioMixer()
	{
		g_AudioEngine.Shutdown();
	}

	void CombatSound(const wchar_t* path)
	{
		if (g_ResourceSmokeTest)
		{
			return;
		}
		g_AudioEngine.PlaySfx(path);
	}

	void AddCameraShake(float intensity, float duration)
	{
		if (g_ResourceSmokeTest)
		{
			return;
		}
		if (intensity >= g_CameraShakeIntensity || g_CameraShakeTime <= 0.f)
		{
			g_CameraShakeIntensity = intensity;
			g_CameraShakeDuration = std::max(duration, 0.01f);
			g_CameraShakeTime = duration;
		}
	}

	void TriggerHitStop(float seconds)
	{
		if (!g_ResourceSmokeTest && seconds > g_HitStopTimer)
		{
			g_HitStopTimer = seconds;
		}
	}

	void SpawnParticle(Vec2 position,
	                   float height,
	                   Vec2 velocity,
	                   float verticalVelocity,
	                   float life,
	                   float size,
	                   float red,
	                   float green,
	                   float blue,
	                   bool ring = false)
	{
		if (g_Particles.size() >= 360)
		{
			g_Particles.erase(g_Particles.begin());
		}
		g_Particles.push_back({position, height, velocity, verticalVelocity, life, life, size, red, green, blue, ring});
	}

	void SpawnBurst(Vec2 position,
	                float height,
	                int count,
	                float speed,
	                float size,
	                float life,
	                float red,
	                float green,
	                float blue,
	                bool addRing = false)
	{
		if (addRing)
		{
			SpawnParticle(position, height * 0.4f, {0.f, 0.f}, 0.f, life * 0.8f, size * 4.5f, red, green, blue, true);
		}
		for (int i = 0; i < count; ++i)
		{
			float angle = (static_cast<float>(i) / std::max(1, count)) * 6.2831853f +
			              static_cast<float>(i * 37 % 100) * 0.008f;
			float factor = 0.45f + static_cast<float>((i * 53) % 100) * 0.008f;
			SpawnParticle(position,
			              height,
			              {cosf(angle) * speed * factor, sinf(angle) * speed * factor},
			              1.5f + factor * 3.5f,
			              life * (0.65f + factor * 0.4f),
			              size * (0.7f + factor * 0.5f),
			              red,
			              green,
			              blue,
			              false);
		}
	}

	void SpawnBeam(Vec2 start, Vec2 end, float life, float width, float red, float green, float blue)
	{
		if (g_BeamTrails.size() >= 24)
		{
			g_BeamTrails.erase(g_BeamTrails.begin());
		}
		g_BeamTrails.push_back({start, end, life, life, width, red, green, blue});
	}

	void SpawnFloatingText(Vec2 position, float height, const std::wstring& text, FloatingTextKind kind)
	{
		if (g_FloatingTexts.size() >= 64)
		{
			g_FloatingTexts.erase(g_FloatingTexts.begin());
		}
		float jitterX = (static_cast<float>((g_FloatingTexts.size() * 37) % 100) / 100.f - 0.5f) * 34.f;
		float life = kind == FCT_CRIT || kind == FCT_STATUS ? 1.05f : 0.80f;
		g_FloatingTexts.push_back({position, height, jitterX, 52.f, life, life, text, kind});
	}

	void SpawnEnemyProjectile(Vec2 origin,
	                          Vec2 direction,
	                          float speed,
	                          float damage,
	                          float life,
	                          bool leavesField,
	                          size_t ownerIndex,
	                          float red,
	                          float green,
	                          float blue)
	{
		if (g_EnemyProjectiles.size() >= 48)
		{
			g_EnemyProjectiles.erase(g_EnemyProjectiles.begin());
		}
		float len = sqrtf(direction.x * direction.x + direction.z * direction.z);
		if (len > 0.0001f)
		{
			direction.x /= len;
			direction.z /= len;
		}
		g_EnemyProjectiles.push_back(
		    {origin, {direction.x * speed, direction.z * speed}, damage, 0.58f, life, leavesField, ownerIndex, red, green, blue});
	}

	void GetAbilityColor(CoreAbility ability, float& red, float& green, float& blue)
	{
		switch (ability)
		{
		case CORE_ABILITY_PIERCE:
			red = 1.f;
			green = 0.64f;
			blue = 0.18f;
			break;
		case CORE_ABILITY_STASIS:
			red = 0.34f;
			green = 0.88f;
			blue = 1.f;
			break;
		case CORE_ABILITY_SIPHON:
			red = 0.36f;
			green = 0.98f;
			blue = 0.56f;
			break;
		case CORE_ABILITY_OVERLOAD:
			red = 1.f;
			green = 0.30f;
			blue = 0.16f;
			break;
		default:
			red = 0.32f;
			green = 0.90f;
			blue = 0.98f;
			break;
		}
	}

	void SpawnSlashArc(Vec2 origin,
	                   Vec2 direction,
	                   float radius,
	                   float life,
	                   float red,
	                   float green,
	                   float blue,
	                   bool parried = false)
	{
		if (g_SlashArcs.size() >= 16)
		{
			g_SlashArcs.erase(g_SlashArcs.begin());
		}
		float len = sqrtf(direction.x * direction.x + direction.z * direction.z);
		if (len > 0.0001f)
		{
			direction.x /= len;
			direction.z /= len;
		}
		g_SlashArcs.push_back({origin, direction, radius, life, life, red, green, blue, parried});
	}

	void SpawnScorch(Vec2 position,
	                 float radius,
	                 float life,
	                 float red = 1.f,
	                 float green = 0.44f,
	                 float blue = 0.14f,
	                 bool smolder = false)
	{
		if (g_Scorches.size() >= 36)
		{
			g_Scorches.erase(g_Scorches.begin());
		}
		g_Scorches.push_back({position, radius, life, life, red, green, blue, smolder});
	}

	void SpawnShellCasing(Vec2 origin, Vec2 aimDirection)
	{
		if (g_ShellCasings.size() >= 40)
		{
			g_ShellCasings.erase(g_ShellCasings.begin());
		}
		Vec2 side = {-aimDirection.z, aimDirection.x};
		float jitter = 0.7f + static_cast<float>((g_ShellCasings.size() * 29) % 60) * 0.01f;
		g_ShellCasings.push_back(
		    {origin, 22.f, {side.x * 2.4f * jitter, side.z * 2.4f * jitter}, 3.4f * jitter, 0.55f, 0.55f});
	}

	void RegisterComboHit(float overchargeGain)
	{
		++g_ComboHits;
		g_ComboTimer = 4.2f;
		g_Overcharge = std::min(100.f, g_Overcharge + overchargeGain);
	}

	bool g_InventoryOpen = false;
	bool g_PauseMenuOpen = false;
	bool g_EndingChoiceOpen = false;
	bool g_EndingReportOpen = false;
	int g_ExchangeEscalation = 0;
	int g_SelectedItem = 0;
	int g_Inventory[ITEM_COUNT] = {3, 1, 0, 0, 2, 1};
	int g_UpgradeLevels[4] = {0, 0, 0, 0}; // 0:weapon, 1:armor, 2:cooler, 3:thruster
	float g_OverdriveTimer = 0.f;
	std::vector<LootToast> g_LootToasts;
	UiRect g_ItemRowRects[ITEM_COUNT]{};
	UiRect g_RecipeRowRects[6]{};
	UiRect g_UseItemBtnRect{};
	UiRect g_TitleContinueRect{};
	UiRect g_TitleNewRect{};
	UiRect g_TalkChoiceRects[2]{};
	UiRect g_TalkCloseRect{};

	void PushLootToast(const std::wstring& title,
	                   const std::wstring& usage,
	                   int iconCell,
	                   float red,
	                   float green,
	                   float blue)
	{
		if (g_LootToasts.size() >= 3)
		{
			g_LootToasts.erase(g_LootToasts.begin());
		}
		g_LootToasts.push_back({title, usage, iconCell, red, green, blue, 4.8f, 4.8f});
	}

	void AddItem(ItemId id, int amount, bool showToast = true)
	{
		if (id < 0 || id >= ITEM_COUNT || amount <= 0)
		{
			return;
		}
		g_Inventory[id] += amount;
		if (showToast)
		{
			const ItemMeta& meta = ITEM_CATALOG[id];
			std::wstring title =
			    std::wstring(L"[획득] ") + meta.name + L" ×" + std::to_wstring(amount) + L"  (" + meta.category + L")";
			PushLootToast(title, meta.usage, meta.iconCell, meta.red, meta.green, meta.blue);
		}
	}

	bool PointInRect(float px, float py, const UiRect& r)
	{
		return r.width > 0.f && r.height > 0.f && px >= r.left && px <= r.left + r.width && py >= r.top &&
		       py <= r.top + r.height;
	}

	float GetSkillCooldownScale()
	{
		return std::max(0.55f, 1.f - static_cast<float>(g_UpgradeLevels[2]) * 0.10f);
	}

	float GetDodgeCooldownMax()
	{
		return std::max(0.45f, DODGE_COOLDOWN - static_cast<float>(g_UpgradeLevels[3]) * 0.08f);
	}

	void SpawnMagneticOrbs(Vec2 origin, int count, int expPerOrb, float red, float green, float blue)
	{
		for (int i = 0; i < count; ++i)
		{
			if (g_MagneticOrbs.size() >= 80)
			{
				g_MagneticOrbs.erase(g_MagneticOrbs.begin());
			}
			float angle = (static_cast<float>(i) / std::max(1, count)) * 6.2831853f +
			              static_cast<float>((i * 41) % 100) * 0.01f;
			float speed = 3.2f + static_cast<float>((i * 23) % 100) * 0.03f;
			g_MagneticOrbs.push_back({origin,
			                          20.f,
			                          {cosf(angle) * speed, sinf(angle) * speed},
			                          0.26f + static_cast<float>(i % 4) * 0.05f,
			                          6.f,
			                          expPerOrb,
			                          5.f,
			                          red,
			                          green,
			                          blue});
		}
	}

	CoreAbility g_SelectedCoreAbility = CORE_ABILITY_NONE;
	bool g_UnlockedCoreAbilities[CORE_ABILITY_COUNT] = {true, false, false, false, false};
	bool g_BossDefeated = false;
	bool g_FinalBossDefeated = false;
	bool g_FirstLevelComplete = false;
	bool g_DawnOutpostDiscovered = false;
	bool g_TownReclaimed[5] = {true, false, false, false, false};
	int g_ActiveRespawnTown = 0;
	bool g_SanctumEndingReached = false;
	Actor* g_GraceActors[5] = {NULL, NULL, NULL, NULL, NULL};
	unsigned int g_WorldSeed = 0;
	unsigned int g_RandomState = 0;
	std::vector<Vec2> g_RandomTrees;
	std::vector<Enemy> g_Enemies;
	std::vector<Projectile> g_Projectiles;
	std::vector<LootDrop> g_LootDrops;
	QuestState g_Quest = QUEST_MEET_ARCHIVIST;
	bool g_CoreCollected[3] = {false, false, false};
	int g_CoreCount = 0;
	std::wstring g_Message = L"추락한 수송선의 정착지, 잿빛 나루터. 기록관 한서윤을 만나세요.";

	enum class Signal
	{
		Silent,
		Heard,
		Module,
		Beacon,
		Rescue,
		Archived
	};
	Signal g_Signal = Signal::Silent;
	Actor* g_Receiver = nullptr;

	struct Expedition
	{
		bool tag = false, decoded = false, gate = false, bag = false, found = false;
		bool walking = false, arrived = false, thanked = false, told = false, cabin = false;
		unsigned int manifest = 0;
	};

	Expedition g_Trip;
	bool g_Journal = false, g_Title = true, g_HasSave = false;
	int g_Choice = 0;
	bool g_VerifySave = false;
	unsigned int g_SitesVisited = 0;

	void VisitSite(const std::string& id, size_t index, Vec2 p)
	{
		unsigned int bit = 1u << index;
		if (g_SitesVisited & bit)
		{
			return;
		}
		g_SitesVisited |= bit;
		if (!g_ResourceSmokeTest)
		{
			std::ofstream log("Logs/Performance/expedition.jsonl", std::ios::app);
			log << "{\"event\":\"site_visited\",\"site_id\":\"" << id
			    << "\",\"world_time_seconds\":" << g_WorldTime << ",\"x_m\":" << p.x << ",\"z_m\":" << p.z
			    << "}\n";
		}
	}

	bool g_ConfirmNew = false;
	void SaveJourney();
	bool LoadJourney();

	Vec2 Site(const char* id)
	{
		auto p = g_World.episodeSites.at(id);
		return {p.x, p.z};
	}

	size_t Patient()
	{
		for (size_t i = 1; i < g_World.npcs.size(); ++i)
		{
			const auto& npc = g_World.npcs[i];
			if (npc.home == g_World.towns[0].id && !npc.courier)
			{
				return i;
			}
		}
		return 1;
	}

	bool SignalTracked()
	{
		return !g_TrackBoss &&
		       (g_Signal == Signal::Heard || g_Signal == Signal::Module || g_Signal == Signal::Rescue ||
		        (g_Signal == Signal::Beacon && !g_Trip.thanked) ||
		        (g_Signal == Signal::Archived && !g_Trip.told));
	}

	struct Conversation
	{
		bool open = false;
		bool routing = false;
		int portrait = 4;
		std::wstring speaker, role, line, question, answer;
	};

	Conversation g_Talk;
	float g_MessageTimer = 6.f;
	float g_MonitoringPublishTimer = 0.f;
	unsigned long long g_MonitoringSequence = 0;

	Vec2 CORE_POSITIONS[3] = {{4.1f, 3.7f}, {5.5f, 3.0f}, {4.8f, 5.1f}};
	const Vec2 FIRE_POSITIONS[] = {
	    {-1.2f, -1.5f}, {2.5f, 1.1f}, {-3.7f, 1.0f}, {26.5f, 25.8f}, {29.0f, 23.0f}};

	enum BuildingStyle
	{
		BUILDING_STYLE_ARCHIVE,
		BUILDING_STYLE_CLINIC,
		BUILDING_STYLE_GUARD_POST,
		BUILDING_STYLE_RESIDENCE
	};

	struct BuildingPlacement
	{
		Vec2 position;
		ActorColor color;
		BuildingStyle style;
	};

	struct VillagePropPlacement
	{
		Vec2 position;
		const char* modelName;
		ActorColor color;
		float scale;
		float collisionRadius;
	};

	const BuildingPlacement BUILDINGS[] = {
	    {{-3.2f, -2.8f}, {0.25f, 0.30f, 0.34f, 1.f}, BUILDING_STYLE_ARCHIVE},
	    {{2.8f, 2.5f}, {0.30f, 0.25f, 0.31f, 1.f}, BUILDING_STYLE_CLINIC},
	    {{-3.0f, 2.7f}, {0.22f, 0.31f, 0.30f, 1.f}, BUILDING_STYLE_GUARD_POST},
	    {{3.0f, -2.8f}, {0.32f, 0.27f, 0.22f, 1.f}, BUILDING_STYLE_RESIDENCE},
	    {{-5.2f, 0.8f}, {0.24f, 0.28f, 0.30f, 1.f}, BUILDING_STYLE_GUARD_POST},
	    {{5.0f, 0.4f}, {0.27f, 0.24f, 0.29f, 1.f}, BUILDING_STYLE_ARCHIVE},
	    {{-0.9f, 5.2f}, {0.23f, 0.29f, 0.27f, 1.f}, BUILDING_STYLE_RESIDENCE},
	    {{1.2f, -5.2f}, {0.31f, 0.26f, 0.24f, 1.f}, BUILDING_STYLE_RESIDENCE},
	    {{25.0f, 24.0f}, {0.25f, 0.32f, 0.36f, 1.f}, BUILDING_STYLE_GUARD_POST},
	    {{29.0f, 27.0f}, {0.30f, 0.27f, 0.34f, 1.f}, BUILDING_STYLE_ARCHIVE},
	    {{24.0f, 28.5f}, {0.24f, 0.31f, 0.28f, 1.f}, BUILDING_STYLE_RESIDENCE},
	    {{30.5f, 22.5f}, {0.34f, 0.28f, 0.22f, 1.f}, BUILDING_STYLE_RESIDENCE},
	    {{28.0f, 20.5f}, {0.28f, 0.31f, 0.33f, 1.f}, BUILDING_STYLE_CLINIC}};

	const VillagePropPlacement VILLAGE_PROPS[] = {
	    {{0.7f, -0.5f}, "village_well", {0.85f, 0.90f, 0.94f, 1.f}, 1.f, 0.65f},
	    {{-1.5f, -1.3f}, "market_stall", {0.72f, 0.58f, 0.42f, 1.f}, 0.92f, 0.68f},
	    {{1.7f, 1.5f}, "market_stall", {0.52f, 0.68f, 0.72f, 1.f}, 0.86f, 0.64f},
	    {{-2.5f, 0.8f}, "lamp_post", {0.72f, 0.84f, 0.92f, 1.f}, 0.90f, 0.16f},
	    {{2.6f, -0.8f}, "lamp_post", {0.72f, 0.84f, 0.92f, 1.f}, 0.90f, 0.16f},
	    {{-0.8f, -3.4f}, "lamp_post", {0.72f, 0.84f, 0.92f, 1.f}, 0.90f, 0.16f},
	    {{0.8f, 3.5f}, "lamp_post", {0.72f, 0.84f, 0.92f, 1.f}, 0.90f, 0.16f},
	    {{-4.2f, -0.7f}, "lamp_post", {0.72f, 0.84f, 0.92f, 1.f}, 0.82f, 0.14f},
	    {{4.6f, 1.8f}, "lamp_post", {0.72f, 0.84f, 0.92f, 1.f}, 0.82f, 0.14f},
	    {{-1.1f, 2.4f}, "village_bench", {0.62f, 0.48f, 0.36f, 1.f}, 0.90f, 0.38f},
	    {{2.4f, -1.8f}, "village_bench", {0.62f, 0.48f, 0.36f, 1.f}, 0.90f, 0.38f},
	    {{-4.1f, -2.0f}, "supply_crate", {0.74f, 0.64f, 0.48f, 1.f}, 0.75f, 0.32f},
	    {{4.0f, 2.0f}, "supply_crate", {0.56f, 0.68f, 0.70f, 1.f}, 0.75f, 0.32f},
	    {{-4.0f, 1.8f}, "supply_crate", {0.62f, 0.66f, 0.54f, 1.f}, 0.72f, 0.30f},
	    {{4.2f, -2.0f}, "supply_crate", {0.72f, 0.58f, 0.44f, 1.f}, 0.72f, 0.30f},
	    {{0.2f, 5.6f}, "village_sign", {0.66f, 0.56f, 0.42f, 1.f}, 0.85f, 0.22f},
	    {{5.5f, -1.4f}, "village_sign", {0.66f, 0.56f, 0.42f, 1.f}, 0.85f, 0.22f},
	    {{-5.6f, -3.2f}, "village_fence", {0.56f, 0.52f, 0.46f, 1.f}, 0.82f, 0.42f},
	    {{-5.6f, -1.8f}, "village_fence", {0.56f, 0.52f, 0.46f, 1.f}, 0.82f, 0.42f},
	    {{-5.6f, 3.0f}, "village_fence", {0.56f, 0.52f, 0.46f, 1.f}, 0.82f, 0.42f},
	    {{5.6f, -3.0f}, "village_fence", {0.56f, 0.52f, 0.46f, 1.f}, 0.82f, 0.42f},
	    {{5.6f, 3.0f}, "village_fence", {0.56f, 0.52f, 0.46f, 1.f}, 0.82f, 0.42f},
	    {{-3.0f, 5.7f}, "village_fence", {0.56f, 0.52f, 0.46f, 1.f}, 0.82f, 0.42f},
	    {{3.2f, -5.7f}, "village_fence", {0.56f, 0.52f, 0.46f, 1.f}, 0.82f, 0.42f},
	    {{27.0f, 24.7f}, "village_well", {0.70f, 0.86f, 0.92f, 1.f}, 0.92f, 0.60f},
	    {{25.8f, 26.7f}, "market_stall", {0.58f, 0.67f, 0.72f, 1.f}, 0.84f, 0.62f},
	    {{29.1f, 24.3f}, "village_bench", {0.62f, 0.48f, 0.36f, 1.f}, 0.88f, 0.36f},
	    {{22.8f, 24.8f}, "lamp_post", {0.72f, 0.84f, 0.92f, 1.f}, 0.90f, 0.16f},
	    {{30.7f, 26.0f}, "lamp_post", {0.72f, 0.84f, 0.92f, 1.f}, 0.90f, 0.16f},
	    {{26.2f, 20.8f}, "village_sign", {0.66f, 0.56f, 0.42f, 1.f}, 0.85f, 0.22f}};

	const Vec2 TREE_POSITIONS[] = {{3.6f, 3.0f},
	                               {5.8f, 3.3f},
	                               {3.5f, 5.3f},
	                               {6.1f, 5.7f},
	                               {8.1f, 4.0f},
	                               {-5.5f, 5.2f},
	                               {-6.6f, 3.3f},
	                               {7.5f, 1.0f},
	                               {-7.2f, -1.8f},
	                               {10.0f, 8.0f},
	                               {12.0f, 5.0f},
	                               {14.0f, 10.0f},
	                               {9.0f, 13.0f},
	                               {-11.0f, 8.0f},
	                               {-14.0f, 5.0f},
	                               {-12.0f, -7.0f},
	                               {13.0f, -10.0f},
	                               {16.0f, 3.0f},
	                               {-16.0f, 1.0f},
	                               {4.0f, 15.0f},
	                               {-5.0f, 16.0f},
	                               {20.0f, 26.0f},
	                               {22.0f, 31.0f},
	                               {32.0f, 29.0f},
	                               {34.0f, 23.0f}};

	const Npc NPCS[] = {
	    {L"기록관 한서윤", L"이 호수가 우리 정착지를 살리고 있습니다.", {-2.0f, -3.8f}, 0.82f, 0.68f, 0.35f},
	    {L"교환 장치", L"모든 복원에는 같은 무게의 기억이 필요합니다.", {-4.4f, -2.8f}, 0.35f, 0.82f, 0.92f},
	    {L"주민 박마루",
	     L"어젯밤부터 숲의 병기들이 다시 움직이기 시작했어요.",
	     {4.3f, 3.9f},
	     0.55f,
	     0.68f,
	     0.76f},
	    {L"등대지기 김도현",
	     L"돌아오지 못한 사람들을 위해 아직도 등을 밝힙니다.",
	     {-6.3f, 0.0f},
	     0.67f,
	     0.58f,
	     0.48f},
	    {L"수질 감시원 윤가람",
	     L"호수의 붉은 빛이 점점 강해지고 있어요.",
	     {2.7f, -6.5f},
	     0.48f,
	     0.72f,
	     0.64f},
	    {L"원로 최만석", L"하늘에 무역선이 다니던 시절을 기억합니다.", {-4.7f, 4.4f}, 0.58f, 0.55f, 0.72f},
	    {L"수집가 정하린", L"호숫가에서 푸른 유리 조각을 모으고 있어요.", {8.0f, -0.8f}, 0.72f, 0.52f, 0.62f},
	    {L"경비대장 강태준",
	     L"숲의 짐승들이 오염을 피해 마을 가까이 내려왔습니다.",
	     {-4.8f, 2.7f},
	     0.70f,
	     0.42f,
	     0.34f},
	    {L"정비사 오유진",
	     L"교환 장치는 물건보다 기억을 더 오래 보관합니다.",
	     {6.3f, 1.3f},
	     0.36f,
	     0.62f,
	     0.78f},
	    {L"약초사 서미래",
	     L"호수가 맑아지면 북쪽 이끼도 다시 자랄 거예요.",
	     {-4.8f, -1.4f},
	     0.48f,
	     0.70f,
	     0.46f},
	    {L"사냥꾼 백도윤",
	     L"동쪽 길 끝에 새벽 초소가 있습니다. 숲의 우두머리를 조심하십시오.",
	     {23.0f, 22.4f},
	     0.56f,
	     0.47f,
	     0.36f},
	    {L"통신사 이세아",
	     L"끊어진 항로에서 희미한 구조 신호가 들려옵니다.",
	     {27.0f, 28.5f},
	     0.47f,
	     0.55f,
	     0.82f},
	    {L"아이 김하늘",
	     L"잿빛 나루터에서 오셨나요? 그 길이 다시 열렸군요.",
	     {29.7f, 24.8f},
	     0.82f,
	     0.57f,
	     0.50f},
	    {L"순례자 문시우",
	     L"성간문이 열린 날, 별빛이 모두 붉게 변했습니다.",
	     {25.7f, 20.8f},
	     0.61f,
	     0.53f,
	     0.72f}};

	const char* NPC_IDS[] = {"iona",
	                         "exchanger_terminal",
	                         "mara",
	                         "toban",
	                         "neri",
	                         "seln",
	                         "pia",
	                         "kael",
	                         "rua",
	                         "mien",
	                         "bern",
	                         "sea",
	                         "ren",
	                         "or"};

	const wchar_t* NPC_ROLES[] = {L"기록관",
	                              L"고대 AI 장치",
	                              L"주민",
	                              L"등대지기",
	                              L"수질 감시원",
	                              L"원로",
	                              L"수집가",
	                              L"경비대장",
	                              L"정비사",
	                              L"약초사",
	                              L"사냥꾼",
	                              L"통신사",
	                              L"주민",
	                              L"순례자"};

	const wchar_t* NPC_DEFAULT_ACTIVITIES[] = {L"호수 기록 분석",
	                                           L"코어 신호 대기",
	                                           L"숲 경계 관찰",
	                                           L"귀환등 정비",
	                                           L"호수 오염 측정",
	                                           L"옛 항로 회상",
	                                           L"유리 조각 수집",
	                                           L"마을 순찰 지휘",
	                                           L"장치 부품 정비",
	                                           L"약초 분류",
	                                           L"자동 병기 추적",
	                                           L"구조 신호 청취",
	                                           L"호숫가 관찰",
	                                           L"성간문 흔적 조사"};

	const bool NPC_IS_CHARACTER[] = {
	    true, false, true, true, true, true, true, true, true, true, true, true, true, true};

	const size_t NPC_COUNT = sizeof(NPCS) / sizeof(NPCS[0]);
	static_assert(NPC_COUNT == sizeof(NPC_IDS) / sizeof(NPC_IDS[0]), "NPC ID count mismatch");
	static_assert(NPC_COUNT == sizeof(NPC_ROLES) / sizeof(NPC_ROLES[0]), "NPC role count mismatch");
	static_assert(NPC_COUNT == sizeof(NPC_DEFAULT_ACTIVITIES) / sizeof(NPC_DEFAULT_ACTIVITIES[0]),
	              "NPC activity count mismatch");
	static_assert(NPC_COUNT == sizeof(NPC_IS_CHARACTER) / sizeof(NPC_IS_CHARACTER[0]),
	              "NPC type count mismatch");

	ActorTransform MakeActorTransform(Vec2 position, float scale = 1.f)
	{
		ActorTransform transform;
		transform.x = position.x;
		transform.z = position.z;
		transform.scale = scale;
		return transform;
	}

	ActorColor MakeActorColor(float red, float green, float blue, float alpha = 1.f)
	{
		ActorColor color;
		color.red = red;
		color.green = green;
		color.blue = blue;
		color.alpha = alpha;
		return color;
	}

	Actor* CreatePlacedActor(const std::string& name,
	                         ActorType type,
	                         Actor* parent,
	                         Vec2 position,
	                         const char* modelName,
	                         int renderLayer = 0)
	{
		Actor* actor = g_SceneGraph.CreateActor(name, type, parent);
		actor->SetLocalTransform(MakeActorTransform(position));
		actor->SetModelName(modelName);
		actor->SetRenderLayer(renderLayer);
		actor->UpdateWorldTransform();
		return actor;
	}

	Vec2 GetActorPosition(const Actor* actor)
	{
		if (actor == NULL)
		{
			return {0.f, 0.f};
		}

		const ActorTransform& transform = actor->GetWorldTransform();
		return {transform.x, transform.z};
	}

	void SetActorPosition(Actor* actor, Vec2 position)
	{
		if (actor == NULL)
		{
			return;
		}

		ActorTransform transform = actor->GetLocalTransform();
		transform.x = position.x;
		transform.z = position.z;
		actor->SetLocalTransform(transform);
		actor->UpdateWorldTransform();
	}

	Actor* CreateIndexedActor(
	    const char* prefix, size_t index, ActorType type, Actor* parent, Vec2 position, const char* modelName)
	{
		std::ostringstream name;
		name << prefix << index;
		Actor* actor = CreatePlacedActor(name.str(), type, parent, position, modelName);
		actor->SetDataIndex(static_cast<int>(index));
		return actor;
	}

	std::wstring Utf8ToWide(const std::string& value)
	{
		if (value.empty())
		{
			return std::wstring();
		}
		int count = MultiByteToWideChar(
		    CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), NULL, 0);
		std::wstring result(count, L' ');
		MultiByteToWideChar(
		    CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), &result[0], count);
		return result;
	}

	void DrawMesh(const Actor& actor,
	              const std::string& clip = "idle",
	              float yaw = 0.f,
	              float rate = 1.f,
	              float flash = 0.f,
	              float triggerTime = -1.f)
	{
		ScopedPerformanceStage meshStage(g_PerformanceProfiler, PERFORMANCE_STAGE_MESH_RENDER);
		g_MeshAssets.Draw(*g_Renderer,
		                  actor,
		                  g_CameraPosition.x,
		                  g_CameraPosition.z,
		                  g_WindowWidth,
		                  g_WindowHeight,
		                  g_WorldTime,
		                  clip,
		                  yaw,
		                  rate,
		                  flash,
		                  triggerTime);
	}

	void CreateLootActor(size_t index)
	{
		if (index >= g_LootDrops.size() || g_WildernessRoot == NULL)
		{
			return;
		}

		const LootDrop& loot = g_LootDrops[index];
		const char* modelName = loot.type == LOOT_CORE ? "core_item" : "medicine_item";
		Actor* actor =
		    CreateIndexedActor("Loot", index, ACTOR_LOOT, g_WildernessRoot, loot.spawnPosition, modelName);
		g_LootActors.push_back(actor);
	}

	void CreateSceneActors()
	{
		g_SceneGraph.Clear();
		g_BuildingActors.clear();
		g_VillagePropActors.clear();
		g_NpcActors.clear();
		g_EnemyActors.clear();
		g_ProjectileActors.clear();
		g_Projectiles.clear();
		g_LootActors.clear();
		g_TerrainTiles.clear();
		g_TerrainAnchorX = -9999;
		g_TerrainAnchorZ = -9999;
		Actor* root = g_SceneGraph.GetRoot();
		g_WildernessRoot = g_SceneGraph.CreateActor("Wilderness", ACTOR_ROOT, root);
		g_ProjectileRoot = g_SceneGraph.CreateActor("Projectiles", ACTOR_ROOT, root);
		std::vector<Actor*> villageRoots;
		for (const auto& town : g_World.towns)
		{
			villageRoots.push_back(g_SceneGraph.CreateActor(town.id, ACTOR_ROOT, root));
		}
		auto layout = JsonData::Load("./Assets/ModularWorld/Definitions/world_layout.json");
		static const int TOWN_BUILDING_THEMES[5][6] = {
		    {2, 0, 1, 3, 0, 1}, // 잿빛 나루터: 구호소 · 포드 · 식당 · 공방
		    {3, 2, 3, 0, 2, 3}, // 새벽 초소: 공방 · 구호소 중심 전초기지
		    {3, 3, 1, 3, 0, 3}, // 철의 정원: 컨테이너 공방 중심 정비 거점
		    {0, 0, 2, 0, 1, 0}, // 안개 골짜기: 탈출포드 은신촌 · 구호소
		    {1, 0, 1, 0, 1, 2}  // 별빛 피난처: 셔틀 여관 · 포드 주거지
		};
		for (size_t townIndex = 0; townIndex < layout["towns"].array.size(); ++townIndex)
		{
			const auto& houses = layout["towns"][townIndex]["houses"].array;
			for (size_t houseIndex = 0; houseIndex < houses.size(); ++houseIndex)
			{
				const auto& house = houses[houseIndex];
				int buildingFrame =
				    TOWN_BUILDING_THEMES[townIndex % 5][houseIndex % 6];
				Actor* actor =
				    CreateIndexedActor("ColonyModule",
				                       buildingFrame,
				                       ACTOR_BUILDING,
				                       villageRoots[townIndex],
				                       {house["position_xz_m"][0].Float(), house["position_xz_m"][1].Float()},
				                       "colony_module");
				g_BuildingActors.push_back(actor);
			}
		}
		CreatePlacedActor("LivingMeadow", ACTOR_TERRAIN, root, PLAYER_START, "frontier_meadow", -100);
		for (size_t i = 0; i < g_World.npcs.size(); ++i)
		{
			const auto& npc = g_World.npcs[i];
			Actor* actor = CreateIndexedActor("Npc",
			                                  i,
			                                  ACTOR_NPC,
			                                  villageRoots[g_World.TownIndex(npc.home)],
			                                  {npc.position.x, npc.position.z},
			                                  npc.profile.c_str());
			actor->SetLocalTransform(MakeActorTransform({npc.position.x, npc.position.z}, npc.scale));
			float variation = static_cast<float>(i % 6) * 0.08f;
			actor->SetColor(MakeActorColor(0.8f + variation, 1.f - variation, 0.95f));
			actor->SetMaterialColor("skin",
			                        MakeActorColor(npc.skinColor[0], npc.skinColor[1], npc.skinColor[2]));
			actor->SetMaterialColor("hair",
			                        MakeActorColor(npc.hairColor[0], npc.hairColor[1], npc.hairColor[2]));
			actor->SetMaterialColor("cloth",
			                        MakeActorColor(npc.clothColor[0], npc.clothColor[1], npc.clothColor[2]));
			g_NpcActors.push_back(actor);
		}
		for (size_t i = 0; i < g_RandomTrees.size(); ++i)
		{
			CreateIndexedActor("TreeCrown",
			                   i,
			                   ACTOR_TREE,
			                   g_WildernessRoot,
			                   g_RandomTrees[i],
			                   i % 2 ? "tree_crown_pine" : "tree_crown_broadleaf");
			if (i % 3 == 0)
			{
				CreatePlacedActor("Grass",
				                  ACTOR_VILLAGE_PROP,
				                  g_WildernessRoot,
				                  {g_RandomTrees[i].x + 1.f, g_RandomTrees[i].z},
				                  "grass_tuft");
			}
		}
		for (size_t townIndex = 0; townIndex < g_World.towns.size(); ++townIndex)
		{
			const auto& center = g_World.towns[townIndex].center;
			const char* props[] = {"village_sign", "village_well", "market_stall"};
			const Vec2 offsets[] = {{-5.f, 0.f}, {1.f, -5.f}, {4.f, 3.f}};
			for (int i = 0; i < 3; ++i)
			{
				CreatePlacedActor("VillageProp",
				                  ACTOR_VILLAGE_PROP,
				                  villageRoots[townIndex],
				                  {center.x + offsets[i].x, center.z + offsets[i].z},
				                  props[i]);
			}
			CreatePlacedActor(
			    "Fire", ACTOR_FIRE_EFFECT, villageRoots[townIndex], {center.x + 1.f, center.z - 4.f}, "fire");
		}
		Actor* lakeRoot = g_SceneGraph.CreateActor("Lake", ACTOR_ROOT, root);
		lakeRoot->SetLocalTransform(MakeActorTransform({g_World.lake.x, g_World.lake.z}));
		CreatePlacedActor("LakeSurface", ACTOR_LAKE_EFFECT, lakeRoot, {0.f, 0.f}, "lake", -90);
		g_PurifierActor =
		    CreatePlacedActor("LakePurifier", ACTOR_PURIFIER, lakeRoot, {-4.f, 0.8f}, "purifier");
		for (int i = 0; i < 8; ++i)
		{
			float angle = i * 3.14159265f / 4.f;
			CreateIndexedActor("LakeShore",
			                   i,
			                   ACTOR_VILLAGE_PROP,
			                   lakeRoot,
			                   {cosf(angle) * 3.8f, sinf(angle) * 3.8f},
			                   i % 3 == 0 ? "shore_reeds" : "shore_rocks");
		}
		Vec2 receiverSite = {g_World.towns[1].center.x, g_World.towns[1].center.z};
		for (const auto& npc : g_World.npcs)
		{
			if (npc.home == g_World.towns[1].id)
			{
				receiverSite = {npc.initial.x, npc.initial.z};
				break;
			}
		}
		for (Vec2 offset : {Vec2{2.f, 0.f}, Vec2{-2.f, 0.f}, Vec2{0.f, 2.f}})
		{
			Vec2 next = {receiverSite.x + offset.x, receiverSite.z + offset.z};
			if (g_World.Walkable(WorldPoint(next.x, next.z)))
			{
				receiverSite = next;
				break;
			}
		}
		g_Receiver = CreatePlacedActor("EvacReceiver", ACTOR_PURIFIER, root, receiverSite, "receiver");
		g_Receiver->SetActive(false);
		for (const auto& site : g_World.episodeSites)
		{
			CreatePlacedActor(
			    "RouteLandmark", ACTOR_VILLAGE_PROP, root, Site(site.first.c_str()), site.first.c_str());
		}
		g_ExchangeActor = CreatePlacedActor("ExchangeTerminal",
		                                    ACTOR_PURIFIER,
		                                    villageRoots[0],
		                                    {PLAYER_START.x - 2.f, PLAYER_START.z - 2.f},
		                                    "terminal");
		g_GraceActors[0] = g_ExchangeActor;
		for (size_t townIndex = 1; townIndex < g_World.towns.size() && townIndex < 5; ++townIndex)
		{
			const auto& c = g_World.towns[townIndex].center;
			g_GraceActors[townIndex] = CreateIndexedActor(
			    "SettlementGrace", static_cast<int>(townIndex), ACTOR_PURIFIER, villageRoots[townIndex], {c.x, c.z}, "grace_terminal");
		}
		for (int i = 0; i < 3; ++i)
		{
			g_QuestCoreActors[i] = CreateIndexedActor(
			    "QuestCore", i, ACTOR_QUEST_CORE, g_WildernessRoot, CORE_POSITIONS[i], "core_item");
		}
		for (size_t i = 0; i < g_Enemies.size(); ++i)
		{
			Actor* actor = CreateIndexedActor("Enemy",
			                                  i,
			                                  ACTOR_ENEMY,
			                                  g_WildernessRoot,
			                                  g_Enemies[i].spawnPosition,
			                                  g_World.spawns[i].species.c_str());
			actor->SetLocalTransform(MakeActorTransform(g_Enemies[i].spawnPosition, g_Enemies[i].scale));
			g_EnemyActors.push_back(actor);
		}
		for (size_t i = 0; i < MAX_PROJECTILES; ++i)
		{
			Projectile projectile = {};
			projectile.active = false;
			g_Projectiles.push_back(projectile);
			Actor* actor = CreateIndexedActor(
			    "Projectile", i, ACTOR_PROJECTILE, g_ProjectileRoot, PLAYER_START, "energy_projectile");
			actor->SetActive(false);
			g_ProjectileActors.push_back(actor);
		}
		for (int i = 0; i < CORE_ABILITY_COUNT; ++i)
		{
			g_Skills[i].actor =
			    CreateIndexedActor("CoreSkill", i, ACTOR_CORE_SKILL, g_ProjectileRoot, PLAYER_START, "");
			g_Skills[i].actor->SetActive(false);
		}
		g_PlayerActor = CreatePlacedActor("Player", ACTOR_PLAYER, root, PLAYER_START, "human_guard");
		g_PlayerVelocity = {0.f, 0.f};
		g_CameraPosition = PLAYER_START;
		g_SceneGraph.UpdateWorldTransforms();
	}

	float Distance(Vec2 a, Vec2 b)
	{
		float dx = a.x - b.x;
		float dz = a.z - b.z;
		return sqrtf(dx * dx + dz * dz);
	}

	float Length(Vec2 value)
	{
		return sqrtf(value.x * value.x + value.z * value.z);
	}

	Vec2 Normalize(Vec2 value)
	{
		float length = Length(value);

		if (length <= 0.0001f)
		{
			return {0.f, 0.f};
		}

		return {value.x / length, value.z / length};
	}

	bool FindSegmentCircleHitFraction(
	    Vec2 segmentStart, Vec2 segmentEnd, Vec2 circleCenter, float circleRadius, float* hitFraction)
	{
		Vec2 segment = {segmentEnd.x - segmentStart.x, segmentEnd.z - segmentStart.z};
		float segmentLengthSquared = segment.x * segment.x + segment.z * segment.z;
		Vec2 fromCenter = {segmentStart.x - circleCenter.x, segmentStart.z - circleCenter.z};
		float distanceFromCenterSquared = fromCenter.x * fromCenter.x + fromCenter.z * fromCenter.z;
		float radiusSquared = circleRadius * circleRadius;

		if (distanceFromCenterSquared <= radiusSquared)
		{
			*hitFraction = 0.f;
			return true;
		}

		if (segmentLengthSquared <= 0.0001f)
		{
			return false;
		}

		float linearTerm = 2.f * (fromCenter.x * segment.x + fromCenter.z * segment.z);
		float constantTerm = distanceFromCenterSquared - radiusSquared;
		float discriminant = linearTerm * linearTerm - 4.f * segmentLengthSquared * constantTerm;

		if (discriminant < 0.f)
		{
			return false;
		}

		float squareRoot = sqrtf(discriminant);
		float denominator = 2.f * segmentLengthSquared;
		float firstIntersection = (-linearTerm - squareRoot) / denominator;
		float secondIntersection = (-linearTerm + squareRoot) / denominator;

		if (firstIntersection >= 0.f && firstIntersection <= 1.f)
		{
			*hitFraction = firstIntersection;
			return true;
		}

		if (secondIntersection >= 0.f && secondIntersection <= 1.f)
		{
			*hitFraction = secondIntersection;
			return true;
		}

		return false;
	}

	bool IsGroundPositionWalkable(Vec2 position)
	{
		if (!g_Trip.gate && Distance(position, Site("gate")) < 0.85f)
		{
			return false;
		}
		return g_World.Walkable(WorldPoint(position.x, position.z));
	}

	unsigned int NextRandom()
	{
		g_RandomState = g_RandomState * 1664525u + 1013904223u;
		return g_RandomState;
	}

	float RandomRange(float minimum, float maximum)
	{
		float unit = static_cast<float>(NextRandom() & 0x00ffffff) / static_cast<float>(0x01000000);
		return minimum + (maximum - minimum) * unit;
	}

	bool IsInsideProtectedArea(Vec2 position)
	{
		return g_World.Protected(WorldPoint(position.x, position.z));
	}

	bool IsTreePlacementValid(Vec2 position)
	{
		for (const auto& site : g_World.episodeSites)
		{
			if (Distance(position, Site(site.first.c_str())) < 4.f)
			{
				return false;
			}
		}
		WorldPoint point(position.x, position.z);
		if (g_World.Protected(point) || g_World.OnRoad(point) || !g_World.Walkable(point, 2.f))
		{
			return false;
		}
		for (const auto& spawn : g_World.spawns)
		{
			if (WorldDistance(point, spawn.position) < 2.5f)
			{
				return false;
			}
		}
		for (const auto& tree : g_RandomTrees)
		{
			if (Distance(position, tree) < 3.5f)
			{
				return false;
			}
		}
		return true;
	}

	CoreAbility GetEnemyCoreAbility(EnemyArchetype archetype)
	{
		switch (archetype)
		{
		case ENEMY_STALKER:
			return CORE_ABILITY_PIERCE;

		case ENEMY_SPITTER:
			return CORE_ABILITY_STASIS;

		case ENEMY_BULWARK:
			return CORE_ABILITY_SIPHON;

		case ENEMY_ALPHA:
			return CORE_ABILITY_OVERLOAD;
		}

		return CORE_ABILITY_NONE;
	}

	int GetRouteThreatLevel(const std::string& route)
	{
		if (route == "route_02" || route == "route_05")
		{
			return 2;
		}
		if (route == "route_03")
		{
			return 3;
		}
		if (route == "route_04")
		{
			return 4;
		}
		return 1;
	}

	const wchar_t* GetBossBannerTitle(const Enemy& enemy)
	{
		if (enemy.finalBoss || enemy.bossVariant == 4)
		{
			return g_ExchangeEscalation >= 2 ? L"중앙 감시자 Ω-00  ·  ESCALATED OVERSEER"
			                                 : L"중앙 감시자 Ω-00  ·  FINAL OVERSEER";
		}
		if (enemy.bossVariant == 1)
		{
			return L"돌격 지휘기 V-01  ·  VANGUARD CHARGER";
		}
		if (enemy.bossVariant == 2)
		{
			return L"공성 포격기 B-07  ·  SIEGE ARTILLERY";
		}
		if (enemy.bossVariant == 3)
		{
			return L"환영 암살기 S-09  ·  PHANTOM STALKER";
		}
		return L"봉인 수호기 A-03  ·  COMMAND WALKER";
	}

	const wchar_t* GetEnemyLabel(const Enemy& enemy)
	{
		if (enemy.peaceful)
		{
			return L"변이 사슴";
		}
		if (enemy.archetype == ENEMY_ALPHA)
		{
			if (enemy.finalBoss || enemy.bossVariant == 4)
			{
				return enemy.phaseTwo ? L"중앙 감시자 Ω-00 [폭주]" : L"중앙 감시자 Ω-00";
			}
			if (enemy.bossVariant == 1)
			{
				return enemy.phaseTwo ? L"돌격 지휘기 V-01 [과부하]" : L"돌격 지휘기 V-01";
			}
			if (enemy.bossVariant == 2)
			{
				return enemy.phaseTwo ? L"공성 포격기 B-07 [과부하]" : L"공성 포격기 B-07";
			}
			if (enemy.bossVariant == 3)
			{
				return enemy.phaseTwo ? L"환영 암살기 S-09 [과부하]" : L"환영 암살기 S-09";
			}
			return enemy.phaseTwo ? L"봉인 수호기 A-03 [과부하]" : L"봉인 수호기 A-03";
		}
		if (enemy.hound)
		{
			return enemy.elite ? L"정예 기계 사냥개" : L"기계 사냥개";
		}
		switch (enemy.archetype)
		{
		case ENEMY_STALKER:
			return enemy.elite ? L"정예 추적기" : L"추적형 정찰기";
		case ENEMY_SPITTER:
			return enemy.elite ? L"정예 포격 드론" : L"포격 드론";
		case ENEMY_BULWARK:
			return enemy.elite ? L"정예 방벽 기체" : L"방벽 기체";
		default:
			return L"자동 병기";
		}
	}

	void ConfigureEnemy(Enemy* enemy,
	                    EnemyArchetype archetype,
	                    int level = 1,
	                    bool elite = false,
	                    bool peaceful = false,
	                    bool hound = false)
	{
		enemy->archetype = archetype;
		enemy->level = std::max(1, level);
		enemy->elite = elite && !peaceful && archetype != ENEMY_ALPHA;
		enemy->peaceful = peaceful && archetype != ENEMY_ALPHA;
		enemy->hound = hound && !peaceful && archetype == ENEMY_STALKER;
		enemy->phaseTwo = false;
		enemy->bossPattern = 0;
		enemy->attackState = ENEMY_ATTACK_READY;
		enemy->attackStateTimer = 0.f;
		enemy->attackCooldown = 0.f;
		enemy->fieldTime = 0.f;
		enemy->pushTime = 0.f;
		enemy->dashTime = 0.f;
		enemy->alertTimer = 0.f;
		enemy->burstRemaining = 0;
		enemy->burstTimer = 0.f;
		enemy->strafeSign = (NextRandom() % 2 == 0) ? 1.f : -1.f;
		enemy->stunTimer = 0.f;
		enemy->slowTimer = 0.f;
		enemy->hitFlash = 0.f;
		enemy->damageTextTimer = 0.f;
		enemy->shield = 0.f;
		enemy->maxShield = 0.f;
		enemy->attackTarget = enemy->spawnPosition;
		enemy->alive = true;

		float levelScale = 1.f + static_cast<float>(enemy->level - 1) * 0.28f;
		float eliteHealthScale = enemy->elite ? 1.55f : 1.f;
		float eliteExpScale = enemy->elite ? 2.f : 1.f;

		if (enemy->peaceful)
		{
			enemy->maxHealth = 22.f;
			enemy->scale = 0.96f;
			enemy->experienceReward = 8;
		}
		else
		{
			switch (archetype)
			{
			case ENEMY_STALKER:
				enemy->maxHealth = RandomRange(30.f, 38.f) * levelScale * eliteHealthScale;
				enemy->scale = (enemy->hound ? 0.98f : RandomRange(0.84f, 1.02f)) * (enemy->elite ? 1.16f : 1.f);
				enemy->experienceReward = static_cast<int>(24 * levelScale * eliteExpScale);
				break;

			case ENEMY_SPITTER:
				enemy->maxHealth = RandomRange(34.f, 42.f) * levelScale * eliteHealthScale;
				enemy->scale = RandomRange(0.88f, 1.06f) * (enemy->elite ? 1.15f : 1.f);
				enemy->experienceReward = static_cast<int>(28 * levelScale * eliteExpScale);
				break;

			case ENEMY_BULWARK:
				enemy->maxHealth = RandomRange(52.f, 64.f) * levelScale * eliteHealthScale;
				enemy->maxShield = enemy->maxHealth * 0.55f;
				enemy->shield = enemy->maxShield;
				enemy->scale = RandomRange(1.08f, 1.22f) * (enemy->elite ? 1.14f : 1.f);
				enemy->experienceReward = static_cast<int>(36 * levelScale * eliteExpScale);
				break;

			case ENEMY_ALPHA:
				enemy->level = 4;
				enemy->maxHealth = 260.f;
				enemy->scale = 1.65f;
				enemy->experienceReward = 140;
				break;
			}
		}

		enemy->health = enemy->maxHealth;
		enemy->displayHealth = enemy->maxHealth;
	}

	void InitExplorationObjects();

	void GenerateFirstLevel(unsigned int seed = static_cast<unsigned int>(time(nullptr)))
	{
		g_WorldSeed = seed;
		g_RandomState = g_WorldSeed;
		PLAYER_START = {g_World.start.x, g_World.start.z};
		const Vec2 coreOffsets[] = {{-19.f, -8.f}, {-18.f, -12.f}, {-13.f, -17.f}};
		for (int i = 0; i < 3; ++i)
		{
			CORE_POSITIONS[i] = {g_World.towns[0].center.x + coreOffsets[i].x,
			                     g_World.towns[0].center.z + coreOffsets[i].z};
		}
		g_RandomTrees.clear();
		g_Enemies.clear();
		g_LootDrops.clear();
		g_EnemyProjectiles.clear();
		g_FloatingTexts.clear();
		for (int attempt = 0; attempt < 10000 && g_RandomTrees.size() < 900; ++attempt)
		{
			Vec2 candidate = {RandomRange(-148.f, 148.f), RandomRange(-148.f, 148.f)};
			if (IsTreePlacementValid(candidate))
			{
				g_RandomTrees.push_back(candidate);
			}
		}
		for (size_t i = 0; i < g_World.spawns.size(); ++i)
		{
			const auto& spawn = g_World.spawns[i];
			Enemy enemy;
			enemy.spawnPosition = {spawn.position.x, spawn.position.z};
			enemy.home = enemy.spawnPosition;
			int tier = GetRouteThreatLevel(spawn.pool);
			bool isPeaceful = (spawn.temperament == "gentle" && i != 1 && i != 2 && i != 3 && i != 6 && i != 9);
			bool isFinalBoss = (i + 1 == g_World.spawns.size());
			EnemyArchetype archetype =
			    (i == 3 || isFinalBoss) ? ENEMY_ALPHA : static_cast<EnemyArchetype>(i % 3);
			if (isFinalBoss)
			{
				isPeaceful = false;
				tier = 5;
			}
			if (spawn.pool == "route_03" && archetype == ENEMY_BULWARK && (i % 2 == 0))
			{
				archetype = ENEMY_STALKER;
			}
			else if (spawn.pool == "route_04" && archetype == ENEMY_STALKER && (i % 2 == 1))
			{
				archetype = ENEMY_BULWARK;
			}
			bool isHound = (archetype == ENEMY_STALKER && !isPeaceful &&
			                (spawn.species == "canine" || spawn.pool == "route_03"));
			bool isElite = (spawn.temperament == "dangerous" && !isPeaceful && archetype != ENEMY_ALPHA &&
			                tier >= 2 && (i % 5 == 0));
			if (i == 6 || i == 9)
			{
				Vec2 truck = Site("truck");
				enemy.spawnPosition = {truck.x + (i == 6 ? -2.f : 2.f), truck.z};
				enemy.home = enemy.spawnPosition;
				archetype = ENEMY_STALKER;
				isPeaceful = false;
				isHound = (i == 9);
				isElite = false;
				tier = 2;
				g_World.spawns[i].temperament = "dangerous";
				g_World.spawns[i].position = {enemy.home.x, enemy.home.z};
			}
			if (i == 1 || i == 2)
			{
				Vec2 point = CORE_POSITIONS[i == 1 ? 0 : 2];
				if (IsGroundPositionWalkable(point) && !IsInsideProtectedArea(point))
				{
					enemy.spawnPosition = point;
					enemy.home = point;
					archetype = i == 1 ? ENEMY_SPITTER : ENEMY_STALKER;
					isPeaceful = false;
					isHound = false;
					isElite = false;
					tier = 1;
					g_World.spawns[i].position = WorldPoint(point.x, point.z);
					g_World.spawns[i].temperament = "dangerous";
				}
			}
			ConfigureEnemy(&enemy, archetype, tier, isElite, isPeaceful, isHound);
			if (isFinalBoss)
			{
				enemy.finalBoss = true;
				enemy.bossVariant = 4;
				enemy.level = 5;
				enemy.maxHealth = 420.f + static_cast<float>(g_ExchangeEscalation) * 55.f;
				enemy.health = enemy.maxHealth;
				enemy.displayHealth = enemy.maxHealth;
				enemy.scale = 1.85f;
				enemy.experienceReward = 260;
			}
			g_Enemies.push_back(enemy);
		}
		// Assign 3 unique named Commander Mid-Bosses guarding Dawn Outpost, Iron Garden, and Mist Hollow
		const float midBossHp[3] = {240.f, 300.f, 270.f};
		const int midBossLv[3] = {3, 4, 4};
		const float midBossScale[3] = {1.52f, 1.65f, 1.50f};
		for (int m = 0; m < 3 && m + 1 < static_cast<int>(g_World.towns.size()); ++m)
		{
			Vec2 townCenter = {g_World.towns[m + 1].center.x, g_World.towns[m + 1].center.z};
			size_t bestIdx = g_Enemies.size();
			float bestDist = 1e9f;
			for (size_t idx = 10; idx + 1 < g_Enemies.size(); ++idx)
			{
				if (g_Enemies[idx].archetype == ENEMY_ALPHA || g_Enemies[idx].peaceful)
				{
					continue;
				}
				float d = Distance(g_Enemies[idx].home, townCenter);
				if (d < bestDist)
				{
					bestDist = d;
					bestIdx = idx;
				}
			}
			if (bestIdx < g_Enemies.size())
			{
				Enemy& mb = g_Enemies[bestIdx];
				ConfigureEnemy(&mb, ENEMY_ALPHA, midBossLv[m], false, false, false);
				mb.bossVariant = m + 1;
				mb.level = midBossLv[m];
				mb.maxHealth = midBossHp[m];
				mb.health = midBossHp[m];
				mb.displayHealth = midBossHp[m];
				mb.scale = midBossScale[m];
				mb.experienceReward = 140 + m * 25;
				if (m == 1)
				{
					mb.maxShield = 110.f;
					mb.shield = 110.f;
				}
			}
		}
		g_FieldBeacons.clear();
		g_MagneticOrbs.clear();
		const wchar_t* beaconNames[5] = {L"나루터 전초 비컨",
		                                 L"철강 잔해 비컨",
		                                 L"안개 협곡 비컨",
		                                 L"북부 봉쇄 비컨",
		                                 L"성소 진입 비컨"};
		const int routePairs[5][2] = {{0, 1}, {1, 2}, {1, 3}, {3, 4}, {2, 4}};
		for (int i = 0; i < 5 && g_World.towns.size() >= 5; ++i)
		{
			const auto& a = g_World.towns[routePairs[i][0]].center;
			const auto& b = g_World.towns[routePairs[i][1]].center;
			Vec2 mid = {(a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f};
			g_FieldBeacons.push_back({mid, beaconNames[i], 3, 0, false});
		}
		InitExplorationObjects();
	}

	float TileNoise(int x, int z)
	{
		unsigned int value =
		    static_cast<unsigned int>(x * 73856093) ^ static_cast<unsigned int>(z * 19349663) ^ g_WorldSeed;
		value = value * 1664525u + 1013904223u;
		return static_cast<float>(value & 255u) / 255.f;
	}

	Vec2 WorldToScreen(float worldX, float worldZ)
	{
		float relativeX = worldX - (g_CameraPosition.x + g_CameraShakeWorld.x);
		float relativeZ = worldZ - (g_CameraPosition.z + g_CameraShakeWorld.z);
		Vec2 result;
		result.x = (relativeX - relativeZ) * TILE_HALF_WIDTH;
		result.z = -(relativeX + relativeZ) * TILE_HALF_HEIGHT - 15.f;
		return result;
	}

	Vec2 ScreenToWorld(int mouseX, int mouseY)
	{
		float screenX = static_cast<float>(mouseX) - g_WindowWidth * 0.5f;
		float screenY = g_WindowHeight * 0.5f - static_cast<float>(mouseY);
		float diff = screenX / TILE_HALF_WIDTH;
		float sum = -(screenY + 15.f) / TILE_HALF_HEIGHT;
		return {g_CameraPosition.x + g_CameraShakeWorld.x + (sum + diff) * 0.5f,
		        g_CameraPosition.z + g_CameraShakeWorld.z + (sum - diff) * 0.5f};
	}

	Vec2 GetAimDirection()
	{
		if (g_MouseAimActive && g_PlayerActor != NULL)
		{
			Vec2 player = GetActorPosition(g_PlayerActor);
			Vec2 cursor = ScreenToWorld(g_MouseX, g_MouseY);
			Vec2 delta = {cursor.x - player.x, cursor.z - player.z};
			if (Length(delta) > 0.08f)
			{
				return Normalize(delta);
			}
		}
		return Normalize(g_PlayerFacing);
	}

	bool IsVisibleOnScreen(Vec2 screen, float margin)
	{
		return fabsf(screen.x) <= g_WindowWidth * 0.5f + margin &&
		       fabsf(screen.z) <= g_WindowHeight * 0.5f + margin;
	}

	void SetMessage(const std::wstring& message, float seconds = 4.f)
	{
		g_Message = message;
		g_MessageTimer = seconds;
	}

	const wchar_t* QuestObjective()
	{
		switch (g_Quest)
		{
		case QUEST_MEET_ARCHIVIST:
			return L"기록관 한서윤과 대화하기 [E]";
		case QUEST_COLLECT_CORES:
			return L"숲에서 잔류 코어 회수하기 [E]";
		case QUEST_EXCHANGE_CORES:
			return L"교환 장치에서 코어 3개 교환하기 [E]";
		case QUEST_CLEANSE_LAKE:
			return L"호숫가 정화 장치 작동하기 [E]";
		case QUEST_RETURN_TO_ARCHIVIST:
			return L"기록관 한서윤에게 보고하기 [E]";
		case QUEST_COMPLETE:
			if (!g_TownReclaimed[1])
			{
				return L"새벽 초소 수호 보스 격파 및 전력 점화 [E]";
			}
			if (!g_TownReclaimed[2])
			{
				return L"동쪽 분기 · 철의 정원 개척 및 점화 [E]";
			}
			if (!g_TownReclaimed[3])
			{
				return L"북쪽 분기 · 안개 골짜기 개척 및 점화 [E]";
			}
			if (!g_FinalBossDefeated)
			{
				return L"별빛 성소 최종 보스 ‘중앙 감시자 Ω-00’ 격파";
			}
			if (!g_TownReclaimed[4] || !g_SanctumEndingReached)
			{
				return L"별빛 성소 봉화 점화 및 최종 등가교환 선택 [E]";
			}
			return L"성간문 결말 완료 · 개척 오픈월드 자유 탐험";
		default:
			return L"";
		}
	}

	const wchar_t* FirstLevelObjective()
	{
		if (g_FirstLevelComplete)
		{
			return g_DawnOutpostDiscovered ? L"새벽 초소 발견 - 주민들과 대화"
			                               : L"표시된 항로를 따라 새벽 초소 탐색";
		}

		if (g_SelectedCoreAbility == CORE_ABILITY_NONE)
		{
			return L"서로 다른 자동 병기을 사냥해 코어 능력 획득";
		}

		return L"코어 능력으로 봉인 수호기 A-03 제압 [T 위치 추적]";
	}

	const wchar_t* GetCoreAbilityName(CoreAbility ability)
	{
		switch (ability)
		{
		case CORE_ABILITY_PIERCE:
			return L"관통 코어";

		case CORE_ABILITY_STASIS:
			return L"정지 코어";

		case CORE_ABILITY_SIPHON:
			return L"흡수 코어";

		case CORE_ABILITY_OVERLOAD:
			return L"과부하 코어";

		case CORE_ABILITY_NONE:
		case CORE_ABILITY_COUNT:
			return L"기본 병장기";
		}

		return L"알 수 없는 코어";
	}

	const char* GetCoreAbilityId(CoreAbility ability)
	{
		switch (ability)
		{
		case CORE_ABILITY_PIERCE:
			return "pierce";

		case CORE_ABILITY_STASIS:
			return "stasis";

		case CORE_ABILITY_SIPHON:
			return "siphon";

		case CORE_ABILITY_OVERLOAD:
			return "overload";

		case CORE_ABILITY_NONE:
		case CORE_ABILITY_COUNT:
			return "none";
		}

		return "unknown";
	}

	bool InitializeKoreanFont()
	{
		return g_FontRenderer.Initialize(g_PerformanceProfiler);
	}

	void DestroyKoreanFont()
	{
		g_FontRenderer.Shutdown();
	}

	void DrawText(
	    int x, int y, const std::wstring& text, float r, float g, float b, int size = 18, bool bold = false)
	{
		g_FontRenderer.Draw(*g_Renderer,
		                    g_WindowWidth,
		                    g_WindowHeight,
		                    static_cast<float>(x),
		                    static_cast<float>(y),
		                    text,
		                    r,
		                    g,
		                    b,
		                    size,
		                    bold);
	}

	void DrawDiamond(Vec2 center, float r, float g, float b, float a)
	{
		g_Renderer->DrawSolidQuad(center.x,
		                          center.z + TILE_HALF_HEIGHT,
		                          center.x + TILE_HALF_WIDTH,
		                          center.z,
		                          center.x,
		                          center.z - TILE_HALF_HEIGHT,
		                          center.x - TILE_HALF_WIDTH,
		                          center.z,
		                          r,
		                          g,
		                          b,
		                          a);
	}

	bool IsLakeTile(float x, float z)
	{
		return WorldDistance(WorldPoint(x, z), g_World.lake) < 3.5f;
	}

	bool IsVillageTile(int x, int z)
	{
		return g_World.TownAt(WorldPoint(static_cast<float>(x), static_cast<float>(z))) >= 0;
	}

	bool IsForestTile(int x, int z)
	{
		return (x > 2 && z > 2) || x > 11 || z > 12 || x < -12 || z < -12;
	}

	bool IsRoadTile(int x, int z)
	{
		return g_World.OnRoad(WorldPoint(static_cast<float>(x), static_cast<float>(z)));
	}

	void DrawGround(Vec2 origin)
	{
		const int worldTileLimit = 40;
		const int visibleTileRadius = 20;
		int cameraTileX = static_cast<int>(floorf(g_CameraPosition.x));
		int cameraTileZ = static_cast<int>(floorf(g_CameraPosition.z));
		int minimumX = std::max(-worldTileLimit, cameraTileX - visibleTileRadius);
		int maximumX = std::min(worldTileLimit, cameraTileX + visibleTileRadius);
		int minimumZ = std::max(-worldTileLimit, cameraTileZ - visibleTileRadius);
		int maximumZ = std::min(worldTileLimit, cameraTileZ + visibleTileRadius);

		for (int sum = maximumX + maximumZ; sum >= minimumX + minimumZ; --sum)
		{
			for (int x = minimumX; x <= maximumX; ++x)
			{
				int z = sum - x;
				if (z < minimumZ || z > maximumZ)
				{
					continue;
				}
				Vec2 screen =
				    WorldToScreen(static_cast<float>(x) + origin.x, static_cast<float>(z) + origin.z);
				if (screen.x < -g_WindowWidth * 0.7f || screen.x > g_WindowWidth * 0.7f ||
				    screen.z < -g_WindowHeight * 0.7f || screen.z > g_WindowHeight * 0.7f)
				{
					continue;
				}
				float variation = TileNoise(x, z) * 0.035f;
				if (IsLakeTile(static_cast<float>(x), static_cast<float>(z)))
				{
					if (g_Quest >= QUEST_RETURN_TO_ARCHIVIST)
					{
						DrawDiamond(screen, 0.08f, 0.30f + variation, 0.38f, 1.f);
					}
					else
					{
						DrawDiamond(screen, 0.22f, 0.08f, 0.13f + variation, 1.f);
					}
				}
				else if (IsRoadTile(x, z))
				{
					DrawDiamond(screen, 0.24f + variation, 0.23f + variation, 0.21f, 1.f);
				}
				else if (IsVillageTile(x, z))
				{
					DrawDiamond(screen, 0.20f + variation, 0.21f + variation, 0.22f, 1.f);
				}
				else if (IsForestTile(x, z))
				{
					DrawDiamond(screen, 0.07f, 0.15f + variation, 0.12f, 1.f);
				}
				else
				{
					DrawDiamond(screen, 0.10f, 0.15f + variation, 0.17f, 1.f);
				}
			}
		}
	}

	void DrawTerrainDetails(Vec2 origin)
	{
		for (int i = -3; i <= 3; ++i)
		{
			Vec2 p = WorldToScreen(static_cast<float>(i) + origin.x, origin.z);
			g_Renderer->DrawSolidRect(p.x, p.z + 1.f, 8.f, 1.f, 0.48f, 0.44f, 0.36f, 0.28f);
		}
	}

	void DrawSoftShadow(Vec2 screen, float width, float height)
	{
		g_Renderer->DrawEllipse(
		    screen.x + 7.f, screen.z + 2.f, width * 1.35f, height * 1.55f, 0.01f, 0.015f, 0.025f, 0.10f, 20);
		g_Renderer->DrawEllipse(
		    screen.x + 5.f, screen.z + 2.f, width, height, 0.01f, 0.015f, 0.02f, 0.25f, 24);
		g_Renderer->DrawEllipse(
		    screen.x + 3.f, screen.z + 2.f, width * 0.62f, height * 0.60f, 0.0f, 0.0f, 0.0f, 0.30f, 20);
	}

	void DrawTree(Vec2 position)
	{
		Vec2 p = WorldToScreen(position.x, position.z);

		if (!IsVisibleOnScreen(p, 80.f))
		{
			return;
		}

		DrawSoftShadow(p, 22.f, 7.f);
		g_Renderer->DrawSolidRect(p.x, p.z + 16.f, 7.f, 28.f, 0.18f, 0.13f, 0.10f, 1.f);
		g_Renderer->DrawSolidTriangle(
		    p.x, p.z + 58.f, p.x - 22.f, p.z + 18.f, p.x + 22.f, p.z + 18.f, 0.04f, 0.18f, 0.14f, 1.f);
		g_Renderer->DrawSolidTriangle(
		    p.x, p.z + 45.f, p.x - 27.f, p.z + 7.f, p.x + 27.f, p.z + 7.f, 0.05f, 0.23f, 0.17f, 1.f);
	}

	void DrawBuilding(Vec2 position, float r, float g, float b, BuildingStyle style)
	{
		Vec2 p = WorldToScreen(position.x, position.z);

		if (!IsVisibleOnScreen(p, 100.f))
		{
			return;
		}

		const float width = 38.f;
		const float depth = 19.f;
		const float height = 42.f;
		DrawSoftShadow({p.x + 12.f, p.z - 2.f}, 48.f, 12.f);
		g_Renderer->DrawSolidQuad(p.x,
		                          p.z + depth,
		                          p.x + width,
		                          p.z,
		                          p.x + width,
		                          p.z - height,
		                          p.x,
		                          p.z - height + depth,
		                          r * 0.65f,
		                          g * 0.65f,
		                          b * 0.65f,
		                          1.f);
		g_Renderer->DrawSolidQuad(p.x,
		                          p.z + depth,
		                          p.x,
		                          p.z - height + depth,
		                          p.x - width,
		                          p.z - height,
		                          p.x - width,
		                          p.z,
		                          r * 0.45f,
		                          g * 0.45f,
		                          b * 0.45f,
		                          1.f);
		g_Renderer->DrawSolidQuad(p.x,
		                          p.z + depth + 12.f,
		                          p.x + width + 7.f,
		                          p.z - 5.f,
		                          p.x,
		                          p.z - height + depth - 2.f,
		                          p.x - width - 7.f,
		                          p.z - 5.f,
		                          r,
		                          g,
		                          b,
		                          1.f);
		g_Renderer->DrawSolidRect(p.x + 18.f, p.z - 23.f, 6.f, 10.f, 0.95f, 0.65f, 0.22f, 0.9f);
		g_Renderer->DrawSolidRect(p.x - 18.f, p.z - 20.f, 7.f, 13.f, 0.09f, 0.11f, 0.13f, 1.f);
		g_Renderer->DrawSolidRect(p.x - 18.f, p.z - 19.f, 4.f, 1.5f, 0.34f, 0.66f, 0.70f, 0.8f);
		for (int panel = -2; panel <= 2; ++panel)
		{
			g_Renderer->DrawSolidRect(p.x + panel * 12.f, p.z + 2.f, 1.f, 20.f, 0.08f, 0.10f, 0.12f, 0.30f);
		}

		switch (style)
		{
		case BUILDING_STYLE_ARCHIVE:
			g_Renderer->DrawSolidRect(p.x - 27.f, p.z + 24.f, 3.f, 36.f, 0.18f, 0.24f, 0.28f, 1.f);
			g_Renderer->DrawEllipse(p.x - 27.f, p.z + 45.f, 7.f, 4.f, 0.30f, 0.82f, 0.88f, 0.75f, 16);
			break;

		case BUILDING_STYLE_CLINIC:
			g_Renderer->DrawSolidRect(p.x + 23.f, p.z - 5.f, 14.f, 14.f, 0.10f, 0.16f, 0.18f, 0.95f);
			g_Renderer->DrawSolidRect(p.x + 23.f, p.z - 5.f, 3.f, 11.f, 0.36f, 0.86f, 0.82f, 0.95f);
			g_Renderer->DrawSolidRect(p.x + 23.f, p.z - 5.f, 11.f, 3.f, 0.36f, 0.86f, 0.82f, 0.95f);
			break;

		case BUILDING_STYLE_GUARD_POST:
			g_Renderer->DrawSolidRect(p.x, p.z + 31.f, 26.f, 4.f, 0.68f, 0.22f, 0.18f, 0.9f);
			g_Renderer->DrawSolidRect(p.x, p.z + 36.f, 6.f, 14.f, 0.20f, 0.22f, 0.24f, 1.f);
			break;

		default:
			g_Renderer->DrawSolidRect(p.x - 21.f, p.z + 16.f, 11.f, 16.f, 0.15f, 0.17f, 0.18f, 1.f);
			g_Renderer->DrawEllipse(p.x - 21.f, p.z + 27.f, 8.f, 5.f, 0.92f, 0.52f, 0.20f, 0.35f, 16);
			break;
		}
	}

	void DrawCachedModel(const char* modelName,
	                     Vec2 screen,
	                     float scale,
	                     float tintRed,
	                     float tintGreen,
	                     float tintBlue,
	                     float animation,
	                     float hitFlash)
	{
		const ModelDefinition* model = g_ModelCache.Find(modelName);

		if (model == NULL)
		{
			return;
		}

		float bob = fabsf(animation) * 2.2f;
		float pulse = 1.f + sinf(g_WorldTime * 5.f) * 0.12f;

		for (size_t index = 0; index < model->parts.size(); ++index)
		{
			const ModelPart& part = model->parts[index];
			float offsetX = part.offsetX;
			float offsetY = part.offsetY;
			float partScale = scale;

			if (part.animationChannel == 1)
			{
				offsetX += animation * 2.2f;
			}
			else if (part.animationChannel == 2)
			{
				offsetX -= animation * 2.2f;
			}
			else if (part.animationChannel == 3)
			{
				offsetY += bob;
			}
			else if (part.animationChannel == 4)
			{
				partScale *= pulse;
			}

			float red = std::min(1.f, part.red * tintRed + hitFlash);
			float green = std::min(1.f, part.green * tintGreen + hitFlash);
			float blue = std::min(1.f, part.blue * tintBlue + hitFlash);
			float drawX = screen.x + offsetX * scale;
			float drawY = screen.z + offsetY * scale;

			if (part.shape == PRIMITIVE_ELLIPSE)
			{
				g_Renderer->DrawEllipse(drawX,
				                        drawY,
				                        part.sizeX * partScale,
				                        part.sizeY * partScale,
				                        red,
				                        green,
				                        blue,
				                        part.alpha,
				                        18);
			}
			else
			{
				g_Renderer->DrawSolidRect(drawX,
				                          drawY,
				                          part.sizeX * partScale,
				                          part.sizeY * partScale,
				                          red,
				                          green,
				                          blue,
				                          part.alpha);
			}
		}
	}

	void DrawCharacter(Vec2 position, float red, float green, float blue, bool player)
	{
		Vec2 screen = WorldToScreen(position.x, position.z);
		float animation =
		    player && g_PlayerMoving ? sinf(g_WorldTime * 11.f) : sinf(g_WorldTime * 2.f) * 0.15f;
		float bob = fabsf(animation) * 2.2f;

		DrawSoftShadow(screen, 14.f - bob, 4.f - bob * 0.25f);
		DrawCachedModel(player ? "player" : "villager", screen, 1.f, red, green, blue, animation, 0.f);
	}

	void DrawField(Vec2 center, float radius, bool hostile)
	{
		Vec2 p = WorldToScreen(center.x, center.z);
		float width = radius * TILE_HALF_WIDTH * 1.4142f;
		float red = hostile ? 0.65f : 0.12f;
		g_Renderer->DrawEllipse(p.x, p.z, width, width * 0.5f, red, 0.78f, 1.f, 0.24f, 40);
		for (int i = 0; i < 12; ++i)
		{
			float angle = i * 0.523599f + g_WorldTime;
			g_Renderer->DrawEllipse(p.x + cosf(angle) * width,
			                        p.z + sinf(angle) * width * 0.5f,
			                        2.f,
			                        1.5f,
			                        red,
			                        0.92f,
			                        1.f,
			                        0.9f,
			                        8);
		}
	}

	void DrawLightningChain(Vec2 fromWorld, Vec2 toWorld, float red, float green, float blue, float alpha)
	{
		Vec2 a = WorldToScreen(fromWorld.x, fromWorld.z);
		Vec2 b = WorldToScreen(toWorld.x, toWorld.z);
		float dx = b.x - a.x;
		float dy = b.z - a.z;
		float len = sqrtf(dx * dx + dy * dy);
		if (len < 1.f)
		{
			return;
		}
		float nx = -dy / len;
		float ny = dx / len;
		const int steps = 7;
		Vec2 prev = {a.x, a.z + 24.f};
		for (int s = 1; s <= steps; ++s)
		{
			float t = static_cast<float>(s) / steps;
			float jitter =
			    (s == steps) ? 0.f : sinf(g_WorldTime * 48.f + static_cast<float>(s) * 2.9f + fromWorld.x) * 14.f;
			Vec2 curr = {a.x + dx * t + nx * jitter, a.z + 24.f + dy * t + ny * jitter};
			float segDx = curr.x - prev.x;
			float segDy = curr.z - prev.z;
			float segLen = sqrtf(segDx * segDx + segDy * segDy);
			if (segLen > 0.5f)
			{
				float px = -segDy / segLen;
				float py = segDx / segLen;
				g_Renderer->DrawSolidQuad(prev.x + px * 6.f,
				                          prev.z + py * 6.f,
				                          curr.x + px * 6.f,
				                          curr.z + py * 6.f,
				                          curr.x - px * 6.f,
				                          curr.z - py * 6.f,
				                          prev.x - px * 6.f,
				                          prev.z - py * 6.f,
				                          red,
				                          green,
				                          blue,
				                          alpha * 0.45f);
				g_Renderer->DrawSolidQuad(prev.x + px * 2.2f,
				                          prev.z + py * 2.2f,
				                          curr.x + px * 2.2f,
				                          curr.z + py * 2.2f,
				                          curr.x - px * 2.2f,
				                          curr.z - py * 2.2f,
				                          prev.x - px * 2.2f,
				                          prev.z - py * 2.2f,
				                          0.94f,
				                          1.f,
				                          0.96f,
				                          alpha * 0.96f);
			}
			prev = curr;
		}
	}

	void DrawSkill(CoreAbility ability, Vec2 position)
	{
		const SkillEffect& effect = g_Skills[ability];
		if (ability == CORE_ABILITY_NONE)
		{
			// PULSE NOVA: triple expanding shockwave rings + rotating radial rays + light pillar
			float progress = 1.f - std::max(0.f, std::min(1.f, effect.remaining / 0.40f));
			float fade = 1.f - progress;
			Vec2 p = WorldToScreen(position.x, position.z);
			float maxW = 3.8f * TILE_HALF_WIDTH * 1.4142f;
			g_Renderer->DrawEllipse(p.x, p.z + 4.f, maxW * (0.25f + progress * 0.95f), maxW * 0.48f * (0.25f + progress * 0.95f), 0.24f, 0.90f, 1.f, fade * 0.46f, 36);
			g_Renderer->DrawEllipse(p.x, p.z + 4.f, maxW * (0.15f + progress * 0.70f), maxW * 0.48f * (0.15f + progress * 0.70f), 0.72f, 0.98f, 1.f, fade * 0.62f, 30);
			g_Renderer->DrawSolidRect(p.x, p.z + 85.f, 26.f * fade, 170.f, 0.36f, 0.94f, 1.f, fade * 0.55f);
			for (int r = 0; r < 8; ++r)
			{
				float a = static_cast<float>(r) * 0.785398f + progress * 1.4f;
				float rx = cosf(a) * maxW * (0.35f + progress * 0.75f);
				float ry = sinf(a) * maxW * 0.48f * (0.35f + progress * 0.75f);
				g_Renderer->DrawSolidQuad(p.x - 2.f,
				                          p.z + 18.f,
				                          p.x + rx - 1.f,
				                          p.z + 18.f + ry,
				                          p.x + rx + 1.f,
				                          p.z + 18.f + ry,
				                          p.x + 2.f,
				                          p.z + 18.f,
				                          0.55f,
				                          0.97f,
				                          1.f,
				                          fade * 0.78f);
			}
			return;
		}
		if (ability == CORE_ABILITY_STASIS)
		{
			// CRYO DOME: rotating hexagonal runes + pulsing cryo rings + rising light pillar
			if (effect.remaining > 2.f)
			{
				Vec2 p = WorldToScreen(position.x, position.z);
				g_Renderer->DrawEllipse(p.x, p.z + 20.f, 20.f, 20.f, 0.30f, 0.88f, 1.f, 0.48f, 18);
				g_Renderer->DrawEllipse(p.x, p.z + 20.f, 9.f, 9.f, 0.92f, 0.99f, 1.f, 0.95f, 14);
				return;
			}
			Vec2 p = WorldToScreen(position.x, position.z);
			float width = FIELD_RADIUS * TILE_HALF_WIDTH * 1.4142f;
			float fade = std::min(1.f, effect.remaining / 0.45f);
			float wave = fmodf(g_WorldTime * 1.6f, 1.f);
			g_Renderer->DrawEllipse(p.x, p.z, width, width * 0.5f, 0.14f, 0.74f, 0.96f, 0.24f * fade, 40);
			g_Renderer->DrawEllipse(
			    p.x, p.z, width * wave, width * 0.5f * wave, 0.56f, 0.96f, 1.f, (1.f - wave) * 0.42f * fade, 32);
			// Rising translucent cryo pillar
			g_Renderer->DrawSolidRect(p.x, p.z + 70.f, width * 0.34f, 140.f, 0.22f, 0.84f, 1.f, 0.18f * fade);
			g_Renderer->DrawSolidRect(p.x, p.z + 75.f, width * 0.12f, 150.f, 0.86f, 0.99f, 1.f, 0.32f * fade);
			// Dual counter-rotating hexagon rune ring
			for (int i = 0; i < 6; ++i)
			{
				float a0 = i * 1.047197f + g_WorldTime * 1.4f;
				float a1 = (i + 1) * 1.047197f + g_WorldTime * 1.4f;
				float x0 = p.x + cosf(a0) * width * 0.88f;
				float y0 = p.z + sinf(a0) * width * 0.44f;
				float x1 = p.x + cosf(a1) * width * 0.88f;
				float y1 = p.z + sinf(a1) * width * 0.44f;
				g_Renderer->DrawSolidQuad(x0, y0 + 1.8f, x1, y1 + 1.8f, x1, y1 - 1.8f, x0, y0 - 1.8f, 0.45f, 0.95f, 1.f, 0.72f * fade);
				g_Renderer->DrawEllipse(x0, y0, 4.5f, 3.2f, 0.90f, 0.99f, 1.f, 0.92f * fade, 10);
			}
			return;
		}
		if (ability == CORE_ABILITY_OVERLOAD)
		{
			// SUPERNOVA: triple fire/plasma shockwave + sky-piercing blast pillar + 10 radial rays
			float progress = 1.f - std::max(0.f, std::min(1.f, effect.remaining / 0.48f));
			float fade = 1.f - progress;
			Vec2 p = WorldToScreen(position.x, position.z);
			float maxW = 5.2f * TILE_HALF_WIDTH * 1.4142f;
			g_Renderer->DrawEllipse(p.x, p.z + 4.f, maxW * (0.20f + progress * 0.95f), maxW * 0.48f * (0.20f + progress * 0.95f), 1.f, 0.24f, 0.10f, fade * 0.50f, 40);
			g_Renderer->DrawEllipse(p.x, p.z + 4.f, maxW * (0.12f + progress * 0.70f), maxW * 0.48f * (0.12f + progress * 0.70f), 1.f, 0.68f, 0.20f, fade * 0.68f, 32);
			g_Renderer->DrawEllipse(p.x, p.z + 4.f, maxW * (0.08f + progress * 0.40f), maxW * 0.48f * (0.08f + progress * 0.40f), 1.f, 0.98f, 0.88f, fade * 0.85f, 24);
			g_Renderer->DrawSolidRect(p.x, p.z + 120.f, 52.f * fade, 240.f, 1.f, 0.42f, 0.14f, fade * 0.62f);
			g_Renderer->DrawSolidRect(p.x, p.z + 130.f, 18.f * fade, 260.f, 1.f, 0.96f, 0.84f, fade * 0.88f);
			for (int r = 0; r < 10; ++r)
			{
				float a = static_cast<float>(r) * 0.628318f + progress * 0.9f;
				float rx = cosf(a) * maxW * (0.3f + progress * 0.85f);
				float ry = sinf(a) * maxW * 0.48f * (0.3f + progress * 0.85f);
				g_Renderer->DrawSolidQuad(p.x - 3.f,
				                          p.z + 20.f,
				                          p.x + rx - 1.5f,
				                          p.z + 20.f + ry,
				                          p.x + rx + 1.5f,
				                          p.z + 20.f + ry,
				                          p.x + 3.f,
				                          p.z + 20.f,
				                          1.f,
				                          0.80f,
				                          0.34f,
				                          fade * 0.82f);
			}
			return;
		}
		if (ability == CORE_ABILITY_SIPHON)
		{
			// SIPHON VORTEX: multi-target jagged lightning chains + swirling heal halo
			float fade = std::min(1.f, effect.remaining / 0.35f);
			Vec2 pScreen = WorldToScreen(position.x, position.z);
			g_Renderer->DrawEllipse(pScreen.x, pScreen.z + 4.f, 34.f, 14.f, 0.28f, 0.96f, 0.52f, 0.34f * fade, 24);
			DrawLightningChain(position, effect.end, 0.28f, 0.98f, 0.52f, fade);
			Vec2 endScreen = WorldToScreen(effect.end.x, effect.end.z);
			g_Renderer->DrawEllipse(endScreen.x, endScreen.z + 22.f, 22.f, 14.f, 0.28f, 0.98f, 0.52f, 0.38f * fade, 18);
			// Secondary chain lightning to up to 2 nearby enemies
			int chained = 0;
			for (size_t i = 0; i < g_Enemies.size() && chained < 2; ++i)
			{
				if (i == effect.target || !g_Enemies[i].alive)
				{
					continue;
				}
				Vec2 pos = GetActorPosition(g_EnemyActors[i]);
				if (Distance(position, pos) <= 5.5f)
				{
					DrawLightningChain(position, pos, 0.36f, 0.96f, 0.62f, fade * 0.85f);
					++chained;
				}
			}
			return;
		}
		// ORBITAL RAIL (CORE_ABILITY_PIERCE): massive 3-layer beam + 5 shockwave gates along beam path
		float ratio = std::max(0.f, std::min(1.f, effect.remaining / 0.30f));
		Vec2 a = WorldToScreen(position.x, position.z);
		Vec2 b = WorldToScreen(effect.end.x, effect.end.z);
		Vec2 normal = Normalize({a.z - b.z, b.x - a.x});
		float wOuter = 18.f * (0.45f + 0.55f * ratio);
		float wMid = 9.f * (0.45f + 0.55f * ratio);
		float wCore = 3.5f * (0.45f + 0.55f * ratio);
		g_Renderer->DrawEllipse(a.x, a.z + 22.f, 26.f * ratio, 16.f * ratio, 1.f, 0.62f, 0.16f, 0.65f * ratio, 20);
		g_Renderer->DrawSolidQuad(a.x + normal.x * wOuter,
		                          a.z + 22.f + normal.z * wOuter,
		                          b.x + normal.x * wOuter,
		                          b.z + 22.f + normal.z * wOuter,
		                          b.x - normal.x * wOuter,
		                          b.z + 22.f - normal.z * wOuter,
		                          a.x - normal.x * wOuter,
		                          a.z + 22.f - normal.z * wOuter,
		                          1.f,
		                          0.48f,
		                          0.12f,
		                          0.38f * ratio);
		g_Renderer->DrawSolidQuad(a.x + normal.x * wMid,
		                          a.z + 22.f + normal.z * wMid,
		                          b.x + normal.x * wMid,
		                          b.z + 22.f + normal.z * wMid,
		                          b.x - normal.x * wMid,
		                          b.z + 22.f - normal.z * wMid,
		                          a.x - normal.x * wMid,
		                          a.z + 22.f - normal.z * wMid,
		                          1.f,
		                          0.82f,
		                          0.26f,
		                          0.82f * ratio);
		g_Renderer->DrawSolidQuad(a.x + normal.x * wCore,
		                          a.z + 22.f + normal.z * wCore,
		                          b.x + normal.x * wCore,
		                          b.z + 22.f + normal.z * wCore,
		                          b.x - normal.x * wCore,
		                          b.z + 22.f - normal.z * wCore,
		                          a.x - normal.x * wCore,
		                          a.z + 22.f - normal.z * wCore,
		                          1.f,
		                          0.99f,
		                          0.94f,
		                          0.98f * ratio);
		for (int g = 1; g <= 5; ++g)
		{
			float t = static_cast<float>(g) / 5.f;
			float gx = a.x + (b.x - a.x) * t;
			float gy = a.z + 22.f + (b.z - a.z) * t;
			g_Renderer->DrawEllipse(gx, gy, 16.f * (1.2f - ratio * 0.4f), 9.f * (1.2f - ratio * 0.4f), 1.f, 0.78f, 0.28f, 0.58f * ratio, 16);
		}
	}

	void DrawEnemy(const Enemy& enemy, Vec2 position, float scale, const Actor& actor)
	{
		Vec2 screen = WorldToScreen(position.x, position.z);

		if (!IsVisibleOnScreen(screen, 90.f) || !enemy.alive)
		{
			return;
		}

		bool boss = enemy.archetype == ENEMY_ALPHA;
		// Elite / Boss ground aura
		if (enemy.elite || (boss && enemy.phaseTwo))
		{
			float auraPulse = 0.22f + 0.08f * sinf(g_WorldTime * 5.f + enemy.home.x);
			g_Renderer->DrawEllipse(screen.x,
			                        screen.z + 2.f,
			                        boss ? 58.f : 34.f,
			                        boss ? 24.f : 14.f,
			                        0.96f,
			                        0.22f,
			                        0.16f,
			                        auraPulse,
			                        24);
		}

		if (enemy.attackState == ENEMY_ATTACK_WINDUP)
		{
			float maxWindup = boss ? 0.68f : 0.50f;
			float fill = std::max(0.18f, std::min(1.f, 1.f - enemy.attackStateTimer / maxWindup));
			if (enemy.archetype == ENEMY_SPITTER || (boss && enemy.bossPattern == 2))
			{
				// Visible red laser sight corridor + expanding target impact ring
				Vec2 targetScreen = WorldToScreen(enemy.attackTarget.x, enemy.attackTarget.z);
				float dx = targetScreen.x - screen.x;
				float dy = targetScreen.z - screen.z;
				float len = sqrtf(dx * dx + dy * dy);
				if (len > 1.f)
				{
					float laneHalf = boss ? 6.5f : 2.2f;
					float nx = -dy / len * laneHalf;
					float ny = dx / len * laneHalf;
					g_Renderer->DrawSolidQuad(screen.x + nx,
					                          screen.z + 24.f + ny,
					                          targetScreen.x + nx,
					                          targetScreen.z + 18.f + ny,
					                          targetScreen.x - nx,
					                          targetScreen.z + 18.f - ny,
					                          screen.x - nx,
					                          screen.z + 24.f - ny,
					                          1.f,
					                          0.18f,
					                          0.18f,
					                          0.26f + fill * 0.34f);
					float cn = -dy / len * 1.4f;
					float cy = dx / len * 1.4f;
					g_Renderer->DrawSolidQuad(screen.x + cn,
					                          screen.z + 24.f + cy,
					                          targetScreen.x + cn,
					                          targetScreen.z + 18.f + cy,
					                          targetScreen.x - cn,
					                          targetScreen.z + 18.f - cy,
					                          screen.x - cn,
					                          screen.z + 24.f - cy,
					                          1.f,
					                          0.42f,
					                          0.28f,
					                          0.85f);
				}
				float ringR = boss ? 34.f : 22.f;
				g_Renderer->DrawEllipse(
				    targetScreen.x, targetScreen.z + 2.f, ringR, ringR * 0.46f, 1.f, 0.16f, 0.20f, 0.26f, 22);
				g_Renderer->DrawEllipse(targetScreen.x,
				                        targetScreen.z + 2.f,
				                        ringR * fill,
				                        ringR * 0.46f * fill,
				                        1.f,
				                        0.28f,
				                        0.18f,
				                        0.52f,
				                        22);
			}
			else if (enemy.archetype == ENEMY_STALKER || (boss && enemy.bossVariant == 1 && enemy.bossPattern == 0))
			{
				// High-visibility dash trajectory corridor with advancing danger wave
				Vec2 targetScreen = WorldToScreen(enemy.attackTarget.x, enemy.attackTarget.z);
				float dx = targetScreen.x - screen.x;
				float dy = targetScreen.z - screen.z;
				float len = sqrtf(dx * dx + dy * dy);
				if (len > 1.f)
				{
					float halfW = boss ? 11.f : 6.f;
					float nx = -dy / len * halfW;
					float ny = dx / len * halfW;
					g_Renderer->DrawSolidQuad(screen.x + nx,
					                          screen.z + 4.f + ny,
					                          targetScreen.x + nx,
					                          targetScreen.z + 4.f + ny,
					                          targetScreen.x - nx,
					                          targetScreen.z + 4.f - ny,
					                          screen.x - nx,
					                          screen.z + 4.f - ny,
					                          1.f,
					                          0.24f,
					                          0.14f,
					                          0.24f + fill * 0.28f);
					Vec2 tip = {screen.x + dx * fill, screen.z + dy * fill};
					g_Renderer->DrawSolidQuad(screen.x + nx * 0.65f,
					                          screen.z + 4.f + ny * 0.65f,
					                          tip.x + nx * 0.65f,
					                          tip.z + 4.f + ny * 0.65f,
					                          tip.x - nx * 0.65f,
					                          tip.z + 4.f - ny * 0.65f,
					                          screen.x - nx * 0.65f,
					                          screen.z + 4.f - ny * 0.65f,
					                          1.f,
					                          0.36f,
					                          0.16f,
					                          0.52f);
				}
			}
			else
			{
				// Dual-layer expanding AoE danger circle (exact detonation telegraph)
				Vec2 warningPosition = (boss && enemy.bossPattern == 0) ? enemy.attackTarget : position;
				Vec2 warningScreen = WorldToScreen(warningPosition.x, warningPosition.z);
				float warningRadius = boss ? (enemy.bossVariant == 2 ? 70.f : 58.f) : 36.f;
				g_Renderer->DrawEllipse(warningScreen.x,
				                        warningScreen.z + 2.f,
				                        warningRadius,
				                        warningRadius * 0.46f,
				                        1.f,
				                        0.16f,
				                        0.14f,
				                        0.26f,
				                        28);
				g_Renderer->DrawEllipse(warningScreen.x,
				                        warningScreen.z + 2.f,
				                        warningRadius * fill,
				                        warningRadius * 0.46f * fill,
				                        1.f,
				                        0.28f,
				                        0.14f,
				                        0.46f + fill * 0.22f,
				                        28);
			}
		}

		if (enemy.fieldTime > 0.f)
		{
			DrawField(enemy.fieldCenter, FIELD_RADIUS, true);
		}
		float stride = sinf(g_WorldTime * (enemy.hound ? 11.f : 8.f) + enemy.home.x);

		DrawSoftShadow(screen, 18.f * scale, 5.f * scale);
		int frame = boss ? 11 : (enemy.peaceful ? 15 : (enemy.hound ? 14 : 8 + static_cast<int>(enemy.archetype)));
		float size = boss ? 152.f : (enemy.elite ? 100.f : 86.f);
		float widthScale = 1.f;
		float heightScale = 1.f;
		if (enemy.attackState == ENEMY_ATTACK_WINDUP)
		{
			widthScale = 1.08f;
			heightScale = 0.90f;
		}
		else if (enemy.dashTime > 0.f)
		{
			widthScale = 1.14f;
			heightScale = 0.92f;
		}
		if (enemy.hitFlash > 0.f)
		{
			float impact = enemy.hitFlash / 0.14f;
			screen.x += sinf(impact * 10.f) * impact * 5.f;
			widthScale = 1.12f;
			heightScale = 0.88f;
		}
		float bounce = enemy.moving ? fabsf(stride) * 4.5f : sinf(g_WorldTime * 2.f + enemy.home.x) * 1.2f;
		if (enemy.attackState == ENEMY_ATTACK_LEAP)
		{
			bounce += 46.f * sinf(3.14159f * enemy.attackStateTimer / LEAP_TIME);
		}

		// Status rings (Slow / Stun)
		if (enemy.slowTimer > 0.f)
		{
			g_Renderer->DrawEllipse(screen.x, screen.z + 3.f, 26.f, 11.f, 0.34f, 0.88f, 1.f, 0.36f, 20);
		}
		if (enemy.stunTimer > 0.f)
		{
			g_Renderer->DrawEllipse(
			    screen.x, screen.z + size * 0.78f, 18.f, 6.f, 1.f, 0.84f, 0.24f, 0.72f, 18);
		}

		// Bulwark rotating hexagonal energy shield vs exposed orange core
		if (enemy.archetype == ENEMY_BULWARK)
		{
			bool exposed = enemy.attackState == ENEMY_ATTACK_WINDUP || enemy.stunTimer > 0.f;
			if (exposed)
			{
				g_Renderer->DrawEllipse(
				    screen.x, screen.z + size * 0.38f, 26.f, 18.f, 1.f, 0.56f, 0.14f, 0.52f, 20);
			}
			else if (enemy.shield > 0.f)
			{
				g_Renderer->DrawEllipse(
				    screen.x, screen.z + size * 0.34f, 36.f, 28.f, 0.24f, 0.78f, 1.f, 0.26f, 24);
				for (int s = 0; s < 6; ++s)
				{
					float a0 = static_cast<float>(s) * 1.047197f + g_WorldTime * 1.8f;
					float a1 = static_cast<float>(s + 1) * 1.047197f + g_WorldTime * 1.8f;
					float x0 = screen.x + cosf(a0) * 34.f;
					float y0 = screen.z + size * 0.34f + sinf(a0) * 24.f;
					float x1 = screen.x + cosf(a1) * 34.f;
					float y1 = screen.z + size * 0.34f + sinf(a1) * 24.f;
					g_Renderer->DrawSolidQuad(x0, y0 + 1.5f, x1, y1 + 1.5f, x1, y1 - 1.5f, x0, y0 - 1.5f, 0.42f, 0.92f, 1.f, 0.72f);
				}
			}
		}

		// Elite / Boss orbiting tactical drones
		if (enemy.elite || boss)
		{
			int droneCount = boss ? (enemy.phaseTwo ? 4 : 3) : 2;
			float orbitRadius = boss ? 56.f : 36.f;
			float orbitSpeed = boss && enemy.phaseTwo ? 4.2f : 2.6f;
			for (int d = 0; d < droneCount; ++d)
			{
				float a = g_WorldTime * orbitSpeed + static_cast<float>(d) * (6.2831853f / droneCount);
				float dx = screen.x + cosf(a) * orbitRadius;
				float dy = screen.z + size * 0.48f + sinf(a) * (orbitRadius * 0.45f);
				g_Renderer->DrawEllipse(dx, dy, 9.f, 9.f, 1.f, 0.24f, 0.16f, 0.34f, 12);
				g_Renderer->DrawEllipse(dx, dy, 4.f, 4.f, 1.f, 0.82f, 0.42f, 0.96f, 10);
			}
		}

		g_Renderer->DrawSprite(0,
		                       frame,
		                       screen.x,
		                       screen.z + bounce,
		                       size * widthScale,
		                       size * heightScale,
		                       sinf(enemy.yaw) - cosf(enemy.yaw) < 0.f,
		                       1.f,
		                       enemy.hitFlash > 0.f ? 0.78f : 0.f);
		if (enemy.alertTimer > 0.f)
		{
			float pop = 1.f + sinf(enemy.alertTimer * 12.f) * 0.15f;
			g_Renderer->DrawEllipse(
			    screen.x, screen.z + size + 16.f, 12.f * pop, 12.f * pop, 0.96f, 0.20f, 0.16f, 0.92f, 16);
			DrawText(static_cast<int>(screen.x + g_WindowWidth * 0.5f - 4.f),
			         static_cast<int>(screen.z + g_WindowHeight * 0.5f + size + 8.f),
			         L"!",
			         1.f,
			         0.96f,
			         0.86f,
			         18,
			         true);
		}
		(void)actor;

		bool showBar = boss || enemy.elite || enemy.provoked || enemy.health < enemy.maxHealth ||
		               enemy.shield < enemy.maxShield;
		if (!showBar)
		{
			return;
		}

		float barWidth = boss ? 110.f : (enemy.elite ? 74.f : 58.f);
		float barY = screen.z + (boss ? 132.f : (enemy.elite ? 94.f : 82.f));
		float healthRatio = std::max(0.f, std::min(1.f, enemy.health / enemy.maxHealth));
		float delayedRatio = std::max(healthRatio, std::min(1.f, enemy.displayHealth / enemy.maxHealth));
		g_Renderer->DrawSolidRect(screen.x, barY, barWidth + 4.f, 11.f, 0.04f, 0.07f, 0.10f, 0.86f);
		g_Renderer->DrawSolidRect(screen.x - barWidth * 0.5f * (1.f - delayedRatio),
		                          barY,
		                          barWidth * delayedRatio,
		                          7.f,
		                          0.96f,
		                          0.90f,
		                          0.74f,
		                          0.85f);
		g_Renderer->DrawSolidRect(screen.x - barWidth * 0.5f * (1.f - healthRatio),
		                          barY,
		                          barWidth * healthRatio,
		                          7.f,
		                          enemy.elite || boss ? 0.95f : 0.88f,
		                          enemy.elite || boss ? 0.26f : 0.24f,
		                          0.20f,
		                          1.f);
		if (enemy.maxShield > 0.f && enemy.shield > 0.f)
		{
			float shieldRatio = std::max(0.f, std::min(1.f, enemy.shield / enemy.maxShield));
			g_Renderer->DrawSolidRect(screen.x, barY - 7.f, barWidth + 4.f, 5.f, 0.04f, 0.08f, 0.12f, 0.85f);
			g_Renderer->DrawSolidRect(screen.x - barWidth * 0.5f * (1.f - shieldRatio),
			                          barY - 7.f,
			                          barWidth * shieldRatio,
			                          3.f,
			                          0.30f,
			                          0.86f,
			                          1.f,
			                          1.f);
		}
		std::wstring nameTag = L"LV." + std::to_wstring(enemy.level) + L" " + GetEnemyLabel(enemy);
		float tagW = g_FontRenderer.Measure(nameTag, 13);
		DrawText(static_cast<int>(screen.x + g_WindowWidth * 0.5f - tagW * 0.5f),
		         static_cast<int>(barY + g_WindowHeight * 0.5f + 9.f),
		         nameTag,
		         boss || enemy.elite ? 0.99f : 0.86f,
		         boss || enemy.elite ? 0.62f : 0.92f,
		         boss || enemy.elite ? 0.46f : 0.95f,
		         13,
		         boss || enemy.elite);
	}

	void DrawLoot(const LootDrop& loot, Vec2 position, const char* modelName)
	{
		Vec2 screen = WorldToScreen(position.x, position.z);

		if (!IsVisibleOnScreen(screen, 40.f))
		{
			return;
		}

		float bob = 4.f + sinf(g_WorldTime * 4.f + position.x) * 2.f;
		DrawSoftShadow(screen, 9.f, 3.f);
		screen.z += bob;
		if (loot.type == LOOT_CORE)
		{
			g_Renderer->DrawSprite(3, static_cast<int>(loot.coreAbility), screen.x, screen.z, 36.f, 36.f);
		}
		else
		{
			DrawCachedModel(modelName, screen, 1.f, 1.f, 1.f, 1.f, 0.f, 0.f);
		}
	}

	void DrawVillageProp(const Actor& actor, Vec2 position)
	{
		Vec2 screen = WorldToScreen(position.x, position.z);

		if (!IsVisibleOnScreen(screen, 80.f))
		{
			return;
		}

		const std::string& modelName = actor.GetModelName();
		const ActorColor& color = actor.GetColor();
		float scale = actor.GetWorldTransform().scale;
		float shadowWidth = modelName == "village_fence" ? 24.f : 14.f;
		DrawSoftShadow(screen, shadowWidth * scale, 4.f * scale);

		if (modelName == "lamp_post")
		{
			float glow = 0.16f + (sinf(g_WorldTime * 2.5f + position.x) + 1.f) * 0.04f;
			g_Renderer->DrawEllipse(
			    screen.x, screen.z + 35.f * scale, 28.f * scale, 18.f * scale, 0.28f, 0.82f, 0.92f, glow, 20);
		}

		DrawCachedModel(modelName.c_str(), screen, scale, color.red, color.green, color.blue, 0.f, 0.f);
	}

	void DrawProjectile(const Projectile& projectile, Vec2 position, const char* modelName)
	{
		Vec2 screen = WorldToScreen(position.x, position.z);

		if (!IsVisibleOnScreen(screen, 60.f))
		{
			return;
		}

		float red = 0.30f;
		float green = 0.88f;
		float blue = 1.f;
		float coreSize = 4.5f;
		float trailLength = 0.55f;

		if (projectile.coreAbility == CORE_ABILITY_PIERCE)
		{
			red = 1.f;
			green = 0.62f;
			blue = 0.16f;
			coreSize = 5.5f;
			trailLength = 1.15f;
		}
		else if (projectile.coreAbility == CORE_ABILITY_STASIS)
		{
			red = 0.42f;
			green = 0.90f;
			blue = 1.f;
			coreSize = 4.2f;
			trailLength = 0.45f;
		}
		else if (projectile.coreAbility == CORE_ABILITY_SIPHON)
		{
			red = 0.36f;
			green = 0.98f;
			blue = 0.56f;
			coreSize = 4.0f;
			trailLength = 0.52f;
		}
		else if (projectile.coreAbility == CORE_ABILITY_OVERLOAD)
		{
			red = 1.f;
			green = 0.28f;
			blue = 0.12f;
			coreSize = 7.5f;
			trailLength = 0.72f;
		}

		if (projectile.empowered)
		{
			coreSize *= 1.65f;
			trailLength *= 1.6f;
		}
		// Dynamic ground light reflection beneath projectile
		g_Renderer->DrawEllipse(
		    screen.x, screen.z + 2.f, coreSize * 3.8f, coreSize * 1.6f, red, green, blue, 0.22f, 16);

		Vec2 direction = Normalize(projectile.velocity);
		Vec2 trailPosition = {position.x - direction.x * trailLength, position.z - direction.z * trailLength};
		Vec2 trailScreen = WorldToScreen(trailPosition.x, trailPosition.z);
		float screenDirectionX = screen.x - trailScreen.x;
		float screenDirectionY = screen.z - trailScreen.z;
		float screenLength = sqrtf(screenDirectionX * screenDirectionX + screenDirectionY * screenDirectionY);

		if (screenLength > 0.001f)
		{
			float perpendicularX = -screenDirectionY / screenLength * (coreSize * 0.85f);
			float perpendicularY = screenDirectionX / screenLength * (coreSize * 0.85f);
			g_Renderer->DrawSolidQuad(screen.x + perpendicularX,
			                          screen.z + 20.f + perpendicularY,
			                          screen.x - perpendicularX,
			                          screen.z + 20.f - perpendicularY,
			                          trailScreen.x - perpendicularX * 0.16f,
			                          trailScreen.z + 20.f - perpendicularY * 0.16f,
			                          trailScreen.x + perpendicularX * 0.16f,
			                          trailScreen.z + 20.f + perpendicularY * 0.16f,
			                          red,
			                          green,
			                          blue,
			                          projectile.empowered ? 0.90f : 0.72f);
		}

		screen.z += 20.f;
		g_Renderer->DrawEllipse(
		    screen.x, screen.z, coreSize * 2.6f, coreSize * 1.7f, red, green, blue, 0.36f, 16);
		g_Renderer->DrawEllipse(
		    screen.x, screen.z, coreSize * 1.25f, coreSize * 0.95f, 1.f, 0.98f, 0.94f, 0.98f, 12);
		(void)modelName;
	}

	void DrawCore(Vec2 position, int index)
	{
		if (g_CoreCollected[index])
		{
			return;
		}
		Vec2 p = WorldToScreen(position.x, position.z);
		DrawSoftShadow(p, 10.f, 3.f);
		float hover = 5.f + sinf(g_WorldTime * 3.f + index) * 2.f;
		g_Renderer->DrawSprite(3, 0, p.x, p.z + hover, 38.f, 38.f);
	}

	void DrawQuestMarker(Vec2 worldPosition)
	{
		Vec2 p = WorldToScreen(worldPosition.x, worldPosition.z);
		float bob = sinf(g_WorldTime * 3.f) * 4.f;
		g_Renderer->DrawSolidTriangle(p.x,
		                              p.z + 67.f + bob,
		                              p.x - 8.f,
		                              p.z + 82.f + bob,
		                              p.x + 8.f,
		                              p.z + 82.f + bob,
		                              0.95f,
		                              0.72f,
		                              0.20f,
		                              1.f);
	}

	void DrawPlayerAttack(Vec2 playerPosition)
	{
		if (g_AttackEffectTimer <= 0.f)
		{
			return;
		}

		float red = 0.32f;
		float green = 0.90f;
		float blue = 0.98f;
		GetAbilityColor(g_SelectedCoreAbility, red, green, blue);
		Vec2 screen = WorldToScreen(playerPosition.x + g_PlayerFacing.x * 0.68f,
		                            playerPosition.z + g_PlayerFacing.z * 0.68f);
		float flashRatio = std::min(1.f, g_AttackEffectTimer / 0.12f);
		float scale = (g_ShotComboCount == 0 ? 1.55f : 1.0f) * (0.55f + 0.45f * flashRatio);
		float cy = screen.z + 24.f;
		g_Renderer->DrawEllipse(screen.x, cy, 24.f * scale, 14.f * scale, red, green, blue, flashRatio * 0.42f, 18);
		// Cross starburst muzzle flare
		g_Renderer->DrawSolidQuad(screen.x - 24.f * scale,
		                          cy,
		                          screen.x,
		                          cy + 3.8f * scale,
		                          screen.x + 24.f * scale,
		                          cy,
		                          screen.x,
		                          cy - 3.8f * scale,
		                          1.f,
		                          0.97f,
		                          0.88f,
		                          flashRatio * 0.95f);
		g_Renderer->DrawSolidQuad(screen.x,
		                          cy + 18.f * scale,
		                          screen.x + 3.4f * scale,
		                          cy,
		                          screen.x,
		                          cy - 18.f * scale,
		                          screen.x - 3.4f * scale,
		                          cy,
		                          red,
		                          green,
		                          blue,
		                          flashRatio * 0.90f);
		g_Renderer->DrawEllipse(screen.x, cy, 8.f * scale, 6.f * scale, 1.f, 0.99f, 0.96f, flashRatio, 14);
	}

	DrawCallCategory GetActorDrawCallCategory(ActorType actorType)
	{
		switch (actorType)
		{
		case ACTOR_TERRAIN:
			return DRAW_CATEGORY_TERRAIN;
		case ACTOR_BUILDING:
		case ACTOR_VILLAGE_PROP:
		case ACTOR_TREE:
		case ACTOR_PURIFIER:
			return DRAW_CATEGORY_ENVIRONMENT;
		case ACTOR_PLAYER:
		case ACTOR_NPC:
			return DRAW_CATEGORY_CHARACTER;
		case ACTOR_ENEMY:
			return DRAW_CATEGORY_ENEMY;
		case ACTOR_CORE_SKILL:
		case ACTOR_PROJECTILE:
			return DRAW_CATEGORY_EFFECT;
		case ACTOR_LOOT:
		case ACTOR_QUEST_CORE:
			return DRAW_CATEGORY_ITEM;
		case ACTOR_FIRE_EFFECT:
		case ACTOR_LAKE_EFFECT:
			return DRAW_CATEGORY_EFFECT;
		default:
			return DRAW_CATEGORY_UNCATEGORIZED;
		}
	}

	PerformanceStage GetActorPerformanceStage(ActorType actorType)
	{
		switch (actorType)
		{
		case ACTOR_TERRAIN:
			return PERFORMANCE_STAGE_TERRAIN_RENDER;
		case ACTOR_BUILDING:
		case ACTOR_VILLAGE_PROP:
		case ACTOR_TREE:
		case ACTOR_PURIFIER:
			return PERFORMANCE_STAGE_ENVIRONMENT_RENDER;
		case ACTOR_PLAYER:
		case ACTOR_NPC:
			return PERFORMANCE_STAGE_CHARACTER_RENDER;
		case ACTOR_ENEMY:
			return PERFORMANCE_STAGE_ENEMY_RENDER;
		case ACTOR_CORE_SKILL:
		case ACTOR_PROJECTILE:
			return PERFORMANCE_STAGE_EFFECT_RENDER;
		case ACTOR_LOOT:
		case ACTOR_QUEST_CORE:
			return PERFORMANCE_STAGE_ITEM_RENDER;
		case ACTOR_FIRE_EFFECT:
		case ACTOR_LAKE_EFFECT:
			return PERFORMANCE_STAGE_EFFECT_RENDER;
		default:
			return PERFORMANCE_STAGE_ENVIRONMENT_RENDER;
		}
	}

	bool IsActorOutsideView(const Actor& actor)
	{
		if (actor.GetType() == ACTOR_TERRAIN || actor.GetType() == ACTOR_PLAYER)
		{
			return false;
		}

		const ActorTransform& transform = actor.GetWorldTransform();
		Vec2 screen = WorldToScreen(transform.x, transform.z);
		float margin = actor.GetType() == ACTOR_LAKE_EFFECT ? 260.f : 110.f;
		return !IsVisibleOnScreen(screen, margin);
	}

	void DrawActor(const Actor& actor)
	{
		g_Renderer->SetDrawCallCategory(GetActorDrawCallCategory(actor.GetType()));
		ScopedPerformanceStage performanceStage(g_PerformanceProfiler,
		                                        GetActorPerformanceStage(actor.GetType()));
		const ActorTransform& transform = actor.GetWorldTransform();
		Vec2 position = {transform.x, transform.z};
		int dataIndex = actor.GetDataIndex();

		switch (actor.GetType())
		{
		case ACTOR_TERRAIN:
		{
			float centers[10] = {};
			float lit[5] = {};
			for (size_t i = 0; i < g_World.towns.size() && i < 5; ++i)
			{
				centers[i * 2] = g_World.towns[i].center.x;
				centers[i * 2 + 1] = g_World.towns[i].center.z;
				lit[i] = g_TownReclaimed[i] ? 1.f : 0.f;
			}
			g_Renderer->DrawMeadow(g_CameraPosition.x + g_CameraShakeWorld.x,
			                       g_CameraPosition.z + g_CameraShakeWorld.z,
			                       g_WorldTime,
			                       centers,
			                       g_World.serviceTrail.data(),
			                       lit);
			break;
		}

		case ACTOR_BUILDING:
		{
			Vec2 screen = WorldToScreen(position.x, position.z);
			Vec2 player = WorldToScreen(GetActorPosition(g_PlayerActor).x, GetActorPosition(g_PlayerActor).z);
			bool obscures =
			    fabsf(screen.x - player.x) < 84.f && player.z > screen.z && player.z < screen.z + 166.f;
			int townIdx = g_World.TownAt(WorldPoint(position.x, position.z));
			bool townLit = townIdx < 0 || (townIdx < 5 && g_TownReclaimed[townIdx]);
			if (townLit)
			{
				float lampPulse = 0.14f + 0.03f * sinf(g_WorldTime * 2.2f + position.x * 0.3f);
				if (dataIndex == 2)
				{
					g_Renderer->DrawEllipse(
					    screen.x, screen.z + 6.f, 92.f, 34.f, 0.24f, 0.78f, 0.90f, lampPulse, 24);
				}
				else
				{
					g_Renderer->DrawEllipse(
					    screen.x, screen.z + 6.f, 96.f, 36.f, 0.98f, 0.62f, 0.22f, lampPulse * 1.15f, 24);
				}
			}
			DrawSoftShadow(screen, 65.f, 19.f);
			g_Renderer->DrawSprite(
			    1, dataIndex, screen.x, screen.z, 225.f, 215.f, false, obscures ? 0.48f : (townLit ? 1.f : 0.78f));
			break;
		}

		case ACTOR_VILLAGE_PROP:
		case ACTOR_TREE:
		{
			Vec2 screen = WorldToScreen(position.x, position.z);
			int frame = 13;
			float size = 62.f;
			if (actor.GetType() == ACTOR_TREE)
			{
				frame = 4 + (dataIndex % 9 == 0 ? 2 : dataIndex % 2);
				size = 166.f + static_cast<float>(dataIndex % 4) * 9.f;
			}
			else if (g_World.episodeSites.count(actor.GetModelName()))
			{
				const auto& id = actor.GetModelName();
				frame = id == "truck"                        ? 15
				        : id == "gate"                       ? (g_Trip.gate ? 8 : 14)
				        : id == "tag"                        ? 14
				        : id == "antenna" || id == "callbox" ? 10
				                                             : 8;
				size = id == "truck" ? 115.f : 75.f;
				if (id == "antenna" || id == "truck")
				{
					float turn = g_Trip.decoded && id == "antenna" ? 0.f : g_WorldTime * 2.f;
					g_Renderer->DrawEllipse(screen.x + 16.f * cosf(turn),
					                        screen.z + 37.f + 6.f * sinf(turn),
					                        5.f,
					                        3.f,
					                        id == "truck" ? 1.f : 0.25f,
					                        0.85f,
					                        1.f,
					                        0.92f,
					                        12);
				}
			}
			else if (actor.GetModelName() == "village_sign")
			{
				frame = 8;
				size = 86.f;
			}
			else if (actor.GetModelName() == "village_well")
			{
				frame = 9;
				size = 116.f;
			}
			else if (actor.GetModelName() == "market_stall")
			{
				frame = 11;
				size = 122.f;
			}
			else if (actor.GetModelName() == "shore_rocks")
			{
				frame = 12;
				size = 62.f;
			}
			else if (actor.GetModelName() == "shore_reeds")
			{
				frame = 13;
				size = 65.f;
			}
			Vec2 player = WorldToScreen(GetActorPosition(g_PlayerActor).x, GetActorPosition(g_PlayerActor).z);
			if (g_World.episodeSites.count(actor.GetModelName()) &&
			    Distance(position, GetActorPosition(g_PlayerActor)) <= 2.4f)
			{
				DrawText(static_cast<int>(screen.x + g_WindowWidth * 0.5f - 26),
				         static_cast<int>(screen.z + g_WindowHeight * 0.5f + 76),
				         L"E 조사",
				         0.98f,
				         0.84f,
				         0.52f);
			}
			bool obscures = size > 130.f && fabsf(screen.x - player.x) < size * 0.45f &&
			                player.z > screen.z - 22.f && player.z < screen.z + size * 0.86f;
			g_Renderer->DrawSprite(1, frame, screen.x, screen.z, size, size, false, obscures ? 0.38f : 1.f);
			break;
		}

		case ACTOR_NPC:
			if (dataIndex >= 0 && dataIndex < static_cast<int>(g_World.npcs.size()))
			{
				const auto& npc = g_World.npcs[dataIndex];
				int homeIdx = g_World.TownIndex(npc.home);
				if (homeIdx >= 1 && homeIdx < 5 && !g_TownReclaimed[homeIdx] && !npc.traveling)
				{
					break;
				}
				DrawSoftShadow(WorldToScreen(position.x, position.z), 13.f, 4.f);
				Vec2 sprite = WorldToScreen(position.x, position.z);
				int frame = dataIndex == 0 ? 4 : 4 + dataIndex % 4;
				float bob = npc.traveling ? fabsf(sinf(g_WorldTime * 8.f + dataIndex)) * 3.f : 0.f;
				g_Renderer->DrawSprite(0,
				                       frame,
				                       sprite.x,
				                       sprite.z + bob,
				                       83.f,
				                       83.f,
				                       npc.traveling && sinf(npc.yaw) - cosf(npc.yaw) < 0.f);
				if (dataIndex == 0 &&
				    (g_Quest == QUEST_MEET_ARCHIVIST || g_Quest == QUEST_RETURN_TO_ARCHIVIST))
				{
					DrawQuestMarker(position);
				}
				if (Distance(position, GetActorPosition(g_PlayerActor)) < 3.8f)
				{
					Vec2 screen = WorldToScreen(position.x, position.z);
					std::wstring label = Utf8ToWide(npc.role + " " + npc.name);
					float labelWidth = g_FontRenderer.Measure(label, 15) + 14.f;
					g_Renderer->DrawSolidRect(
					    screen.x, screen.z + 90.f, labelWidth, 22.f, 0.04f, 0.07f, 0.10f, 0.78f);
					DrawText(static_cast<int>(screen.x + g_WindowWidth * 0.5f - labelWidth * 0.5f + 7.f),
					         static_cast<int>(screen.z + g_WindowHeight * 0.5f + 83.f),
					         label,
					         0.86f,
					         0.94f,
					         0.96f,
					         15);
				}
			}
			break;

		case ACTOR_PLAYER:
		{
			std::string clip =
			    g_WorldTime - g_PlayerJumpStart < 1.333f
			        ? "jump"
			        : (g_WorldTime - g_PlayerAttackStart < 0.24f
			               ? "attack"
			               : (g_PlayerMoving ? (Length(g_PlayerVelocity) < 2.3f ? "walk" : "run") : "idle"));
			float coreR = 0.32f;
			float coreG = 0.90f;
			float coreB = 0.98f;
			GetAbilityColor(g_SelectedCoreAbility, coreR, coreG, coreB);
			DrawSoftShadow(WorldToScreen(position.x, position.z), 16.f, 4.5f);
			Vec2 screen = WorldToScreen(position.x, position.z);
			// Overcharge / Dash-empower tactical floor aura
			float overchargeRatio = g_Overcharge / 100.f;
			if (overchargeRatio > 0.25f || g_DashEmpowerTimer > 0.f)
			{
				float auraPulse = 0.22f + 0.12f * sinf(g_WorldTime * 9.f);
				float auraR = g_DashEmpowerTimer > 0.f ? 0.38f : 1.f;
				float auraG = g_DashEmpowerTimer > 0.f ? 0.95f : 0.72f;
				float auraB = g_DashEmpowerTimer > 0.f ? 1.f : 0.22f;
				g_Renderer->DrawEllipse(
				    screen.x, screen.z + 2.f, 32.f + overchargeRatio * 10.f, 12.f, auraR, auraG, auraB, auraPulse, 24);
			}
			// Kickback recoil offset + squash/stretch on attack
			float recoilScale = g_PlayerRecoilTimer > 0.f ? (g_PlayerRecoilTimer / 0.10f) : 0.f;
			Vec2 recoilOffset = {0.f, 0.f};
			if (recoilScale > 0.f)
			{
				Vec2 backScreen = WorldToScreen(position.x - g_PlayerRecoilDir.x * 0.16f * recoilScale,
				                                position.z - g_PlayerRecoilDir.z * 0.16f * recoilScale);
				recoilOffset.x = backScreen.x - screen.x;
				recoilOffset.z = backScreen.z - screen.z;
			}
			// True 8-directional screen-space octant selection for both walking and shooting:
			// 0:West(L) 1:SW(DL) 2:South(D) 3:SE(DR) 4:East(R) 5:NE(UR) 6:North(U) 7:NW(UL)
			auto DirectionOctant = [](Vec2 dir) -> int
			{
				float sx = (dir.x - dir.z) * TILE_HALF_WIDTH;
				float sy = -(dir.x + dir.z) * TILE_HALF_HEIGHT;
				if (fabsf(sx) < 0.001f && fabsf(sy) < 0.001f)
				{
					return 2;
				}
				float angleDeg = atan2f(sy, sx) * (180.f / 3.14159265f);
				return (static_cast<int>(floorf((angleDeg + 202.5f) / 45.f)) + 8) % 8;
			};

			int atlas = 0;
			int frame = 0;
			bool spriteFlipX = false;
			bool attackingPose = (clip == "attack" || g_CombatFaceTimer > 0.f);
			if (attackingPose)
			{
				int oct = DirectionOctant(g_PlayerFacing);
				switch (oct)
				{
				case 0: // Left
					atlas = 0;
					frame = 13;
					spriteFlipX = true;
					break;
				case 1: // Diagonal Down-Left
					atlas = 4;
					frame = 9;
					spriteFlipX = true;
					break;
				case 2: // Straight Down
					atlas = 4;
					frame = 8;
					spriteFlipX = false;
					break;
				case 3: // Diagonal Down-Right
					atlas = 4;
					frame = 9;
					spriteFlipX = false;
					break;
				case 4: // Right
					atlas = 0;
					frame = 13;
					spriteFlipX = false;
					break;
				case 5: // Diagonal Up-Right
					atlas = 4;
					frame = 10;
					spriteFlipX = false;
					break;
				case 6: // Straight Up
					atlas = 4;
					frame = 11;
					spriteFlipX = false;
					break;
				case 7: // Diagonal Up-Left
				default:
					atlas = 4;
					frame = 10;
					spriteFlipX = true;
					break;
				}
			}
			else
			{
				Vec2 moveDir = g_PlayerMoving ? g_PlayerVelocity : g_PlayerFacing;
				int oct = DirectionOctant(moveDir);
				int step = g_PlayerMoving ? (static_cast<int>(g_WorldTime * (g_WalkMode ? 7.f : 12.f)) % 4) : 0;
				switch (oct)
				{
				case 0: // Left
				case 1: // Down-Left
					atlas = 0;
					frame = step;
					spriteFlipX = true;
					g_LastMoveFlipX = true;
					break;
				case 2: // Straight Down (front-facing walk/idle)
					atlas = 4;
					frame = step;
					spriteFlipX = false;
					break;
				case 3: // Down-Right
				case 4: // Right
					atlas = 0;
					frame = step;
					spriteFlipX = false;
					g_LastMoveFlipX = false;
					break;
				case 5: // Diagonal Up-Right (3/4 back-right)
					atlas = 4;
					frame = 12 + step;
					spriteFlipX = false;
					g_LastMoveFlipX = false;
					break;
				case 6: // Straight Up (rear-facing walk/idle)
					atlas = 4;
					frame = 4 + step;
					spriteFlipX = false;
					break;
				case 7: // Diagonal Up-Left (3/4 back-left)
				default:
					atlas = 4;
					frame = 12 + step;
					spriteFlipX = true;
					g_LastMoveFlipX = true;
					break;
				}
			}
			float jump =
			    clip == "jump" ? sinf((g_WorldTime - g_PlayerJumpStart) / 1.333f * 3.14159265f) * 30.f : 0.f;
			float bob = g_PlayerMoving ? fabsf(sinf(g_WorldTime * 11.f)) * 2.6f : sinf(g_WorldTime * 2.6f) * 0.8f;
			bool blink = g_PlayerInvulnerabilityTimer > 0.f && sinf(g_WorldTime * 30.f) > 0.f;
			float flash = g_PlayerHitFlash > 0.15f ? 0.65f : (g_DodgeTimer > 0.f ? 0.35f : 0.f);
			float spriteW = 95.f * (1.f + recoilScale * 0.08f);
			float spriteH = 95.f * (1.f - recoilScale * 0.06f);
			g_Renderer->DrawEllipse(screen.x, screen.z, 21.f, 7.f, coreR, coreG, coreB, 0.32f, 24);
			g_Renderer->DrawSprite(atlas,
			                       frame,
			                       screen.x + recoilOffset.x,
			                       screen.z + recoilOffset.z + jump + bob,
			                       spriteW,
			                       spriteH,
			                       spriteFlipX,
			                       blink ? 0.52f : 1.f,
			                       flash);
			// Floating shoulder tactical core drone tracks cursor aim independently from body stride
			float droneAngle = g_WorldTime * 2.4f;
			float droneX = screen.x + cosf(droneAngle) * 28.f;
			float droneY = screen.z + 58.f + sinf(droneAngle * 2.f) * 5.f + jump;
			if (g_MouseAimActive && !g_Title && !g_Talk.open && !g_ShowWorldMap && !g_Journal && !g_InventoryOpen)
			{
				Vec2 aim = GetAimDirection();
				Vec2 laserEnd = WorldToScreen(position.x + aim.x * 7.2f, position.z + aim.z * 7.2f);
				float dx = laserEnd.x - droneX;
				float dy = (laserEnd.z + 20.f) - droneY;
				float len = sqrtf(dx * dx + dy * dy);
				if (len > 4.f)
				{
					float nx = -dy / len * 0.85f;
					float ny = dx / len * 0.85f;
					g_Renderer->DrawSolidQuad(droneX + nx,
					                          droneY + ny,
					                          laserEnd.x + nx,
					                          laserEnd.z + 20.f + ny,
					                          laserEnd.x - nx,
					                          laserEnd.z + 20.f - ny,
					                          droneX - nx,
					                          droneY - ny,
					                          coreR,
					                          coreG,
					                          coreB,
					                          0.22f);
				}
			}
			g_Renderer->DrawEllipse(droneX, droneY, 13.f, 13.f, coreR, coreG, coreB, 0.28f, 16);
			g_Renderer->DrawEllipse(droneX, droneY, 6.f, 6.f, 0.08f, 0.14f, 0.18f, 0.95f, 12);
			g_Renderer->DrawEllipse(droneX, droneY, 3.6f, 3.6f, coreR, coreG, coreB, 0.98f, 12);
			if (g_SelectedCoreAbility != CORE_ABILITY_NONE)
			{
				g_Renderer->DrawSprite(3,
				                       static_cast<int>(g_SelectedCoreAbility),
				                       droneX,
				                       droneY - 10.f,
				                       22.f,
				                       22.f,
				                       false,
				                       0.92f,
				                       g_AttackEffectTimer > 0.f ? 0.5f : 0.f);
			}
			DrawPlayerAttack(position);
			break;
		}

		case ACTOR_ENEMY:
			if (dataIndex >= 0 && dataIndex < static_cast<int>(g_Enemies.size()))
			{
				DrawEnemy(g_Enemies[dataIndex], position, transform.scale, actor);
			}
			break;

		case ACTOR_CORE_SKILL:
			DrawSkill(static_cast<CoreAbility>(dataIndex), position);
			break;

		case ACTOR_PROJECTILE:
			if (dataIndex >= 0 && dataIndex < static_cast<int>(g_Projectiles.size()))
			{
				DrawProjectile(g_Projectiles[dataIndex], position, actor.GetModelName().c_str());
			}
			break;

		case ACTOR_LOOT:
			if (dataIndex >= 0 && dataIndex < static_cast<int>(g_LootDrops.size()))
			{
				DrawLoot(g_LootDrops[dataIndex], position, actor.GetModelName().c_str());
			}
			break;

		case ACTOR_QUEST_CORE:
			if (dataIndex >= 0 && dataIndex < 3)
			{
				DrawCore(position, dataIndex);

				if (g_Quest == QUEST_COLLECT_CORES && !g_CoreCollected[dataIndex])
				{
					DrawQuestMarker(position);
				}
			}
			break;

		case ACTOR_PURIFIER:
		{
			Vec2 screen = WorldToScreen(position.x, position.z);
			if (actor.GetModelName() == "grace_terminal" && dataIndex >= 1 && dataIndex < 5)
			{
				bool lit = g_TownReclaimed[dataIndex];
				float pulse = 0.78f + 0.22f * sinf(g_WorldTime * 3.f + dataIndex);
				float gr = lit ? 0.98f : 0.96f;
				float gg = lit ? 0.78f : 0.22f;
				float gb = lit ? 0.32f : 0.18f;
				g_Renderer->DrawEllipse(screen.x, screen.z + 6.f, 64.f * pulse, 25.f * pulse, gr, gg, gb, lit ? 0.30f : 0.24f, 28);
				g_Renderer->DrawSolidRect(screen.x, screen.z + 125.f, (lit ? 22.f : 14.f) * pulse, 250.f, gr, gg, gb, lit ? 0.24f : 0.20f);
				g_Renderer->DrawSolidRect(screen.x, screen.z + 130.f, 5.f, 260.f, 1.f, 0.96f, 0.88f, 0.62f * pulse);
				g_Renderer->DrawSprite(1, 10, screen.x, screen.z, 110.f, 110.f);
				if (Distance(position, GetActorPosition(g_PlayerActor)) <= 3.8f)
				{
					std::wstring prompt = lit ? L"[E] 거점 축복 휴식 · 회복" : L"[E] 거점 전력 점화 (개척)";
					float tw = g_FontRenderer.Measure(prompt, 15);
					g_Renderer->DrawSolidRect(screen.x, screen.z + 114.f, tw + 16.f, 24.f, 0.04f, 0.07f, 0.10f, 0.86f);
					DrawText(static_cast<int>(screen.x + g_WindowWidth * 0.5f - tw * 0.5f),
					         static_cast<int>(screen.z + g_WindowHeight * 0.5f + 106.f),
					         prompt,
					         lit ? 0.98f : 1.f,
					         lit ? 0.84f : 0.54f,
					         lit ? 0.42f : 0.42f,
					         15,
					         true);
				}
				break;
			}
			float coreGlow = 0.20f + 0.05f * sinf(g_WorldTime * 2.8f + position.x);
			g_Renderer->DrawEllipse(screen.x, screen.z + 6.f, 54.f, 21.f, 0.16f, 0.78f, 0.88f, coreGlow, 24);
			g_Renderer->DrawSprite(1, 10, screen.x, screen.z, 110.f, 110.f);

			if (&actor == g_ExchangeActor && g_Signal == Signal::Beacon)
			{
				g_Renderer->DrawEllipse(screen.x, screen.z + 20.f, 40.f, 15.f, 1.f, 0.74f, 0.32f, 0.5f, 32);
			}
			if ((&actor == g_Receiver && g_Signal == Signal::Rescue) ||
			    (&actor == g_ExchangeActor && g_Signal == Signal::Module) ||
			    (&actor == g_PurifierActor && g_Signal == Signal::Heard) ||
			    (&actor == g_PurifierActor && g_Quest == QUEST_CLEANSE_LAKE) ||
			    (&actor == g_ExchangeActor && g_Quest == QUEST_EXCHANGE_CORES))
			{
				DrawQuestMarker(position);
			}
			break;
		}

		case ACTOR_FIRE_EFFECT:
		{
			Vec2 screen = WorldToScreen(position.x, position.z);
			g_Renderer->DrawEllipse(screen.x, screen.z + 2.f, 14.f, 5.f, 0.75f, 0.18f, 0.05f, 0.18f, 18);
			g_Renderer->DrawFireEffect(screen.x, screen.z + 10.f, 12.f, 20.f, g_WorldTime + dataIndex * 0.8f);
			break;
		}

		case ACTOR_LAKE_EFFECT:
		{
			Vec2 screen = WorldToScreen(position.x, position.z);
			g_Renderer->DrawEllipse(screen.x, screen.z, 158.f, 80.f, 0.52f, 0.57f, 0.41f, 1.f, 48);
			g_Renderer->DrawWaterEffect(
			    screen.x, screen.z, 300.f, 150.f, g_WorldTime, g_Quest >= QUEST_RETURN_TO_ARCHIVIST);
			break;
		}

		default:
			break;
		}
	}

	void DrawGroundScorches()
	{
		if (g_Scorches.empty())
		{
			return;
		}
		g_Renderer->SetDrawCallCategory(DRAW_CATEGORY_EFFECT);
		for (const GroundScorch& s : g_Scorches)
		{
			Vec2 screen = WorldToScreen(s.position.x, s.position.z);
			if (!IsVisibleOnScreen(screen, 100.f))
			{
				continue;
			}
			float ratio = std::max(0.f, s.life / s.maxLife);
			float rx = s.radius * 26.f;
			float ry = rx * 0.48f;
			g_Renderer->DrawEllipse(screen.x, screen.z + 2.f, rx, ry, 0.02f, 0.03f, 0.04f, ratio * 0.62f, 22);
			if (s.smolder)
			{
				float ember = (0.45f + 0.35f * sinf(g_WorldTime * 9.f + s.position.x)) * ratio;
				g_Renderer->DrawEllipse(
				    screen.x, screen.z + 3.f, rx * 0.56f, ry * 0.56f, s.red, s.green, s.blue, ember * 0.48f, 18);
			}
		}
	}

	void DrawCombatEffects()
	{
		g_Renderer->SetDrawCallCategory(DRAW_CATEGORY_EFFECT);
		ScopedPerformanceStage effectStage(g_PerformanceProfiler, PERFORMANCE_STAGE_EFFECT_RENDER);
		for (const DashGhost& ghost : g_DashGhosts)
		{
			float ratio = std::max(0.f, ghost.life / ghost.maxLife);
			Vec2 screen = WorldToScreen(ghost.position.x, ghost.position.z);
			g_Renderer->DrawSprite(0, ghost.frame, screen.x, screen.z, 95.f, 95.f, ghost.mirror, ratio * 0.42f, 0.35f);
		}
		for (const SlashArc& slash : g_SlashArcs)
		{
			float ratio = std::max(0.f, slash.life / slash.maxLife);
			float baseAngle = atan2f(slash.direction.z, slash.direction.x);
			const int segments = 12;
			float arcSpan = slash.parried ? 2.85f : 2.25f;
			float startAngle = baseAngle - arcSpan * 0.5f;
			float outerR = slash.radius * (0.82f + (1.f - ratio) * 0.28f);
			float innerR = outerR * (0.46f + (1.f - ratio) * 0.32f);
			for (int s = 0; s < segments; ++s)
			{
				float a0 = startAngle + arcSpan * (static_cast<float>(s) / segments);
				float a1 = startAngle + arcSpan * (static_cast<float>(s + 1) / segments);
				float taper0 = sinf(3.14159265f * (static_cast<float>(s) / segments));
				float taper1 = sinf(3.14159265f * (static_cast<float>(s + 1) / segments));
				float rIn0 = outerR - (outerR - innerR) * (0.35f + 0.65f * taper0);
				float rIn1 = outerR - (outerR - innerR) * (0.35f + 0.65f * taper1);
				Vec2 o0 = WorldToScreen(slash.origin.x + cosf(a0) * outerR, slash.origin.z + sinf(a0) * outerR);
				Vec2 o1 = WorldToScreen(slash.origin.x + cosf(a1) * outerR, slash.origin.z + sinf(a1) * outerR);
				Vec2 i0 = WorldToScreen(slash.origin.x + cosf(a0) * rIn0, slash.origin.z + sinf(a0) * rIn0);
				Vec2 i1 = WorldToScreen(slash.origin.x + cosf(a1) * rIn1, slash.origin.z + sinf(a1) * rIn1);
				g_Renderer->DrawSolidQuad(o0.x,
				                          o0.z + 24.f,
				                          o1.x,
				                          o1.z + 24.f,
				                          i1.x,
				                          i1.z + 24.f,
				                          i0.x,
				                          i0.z + 24.f,
				                          slash.red,
				                          slash.green,
				                          slash.blue,
				                          ratio * 0.72f);
				// Hot white core edge along outer blade arc
				float coreR0 = outerR - (outerR - rIn0) * 0.34f;
				float coreR1 = outerR - (outerR - rIn1) * 0.34f;
				Vec2 c0 = WorldToScreen(slash.origin.x + cosf(a0) * coreR0, slash.origin.z + sinf(a0) * coreR0);
				Vec2 c1 = WorldToScreen(slash.origin.x + cosf(a1) * coreR1, slash.origin.z + sinf(a1) * coreR1);
				g_Renderer->DrawSolidQuad(o0.x,
				                          o0.z + 24.f,
				                          o1.x,
				                          o1.z + 24.f,
				                          c1.x,
				                          c1.z + 24.f,
				                          c0.x,
				                          c0.z + 24.f,
				                          1.f,
				                          0.98f,
				                          0.94f,
				                          ratio * 0.94f);
			}
		}
		for (const ShellCasing& shell : g_ShellCasings)
		{
			Vec2 screen = WorldToScreen(shell.position.x, shell.position.z);
			if (!IsVisibleOnScreen(screen, 40.f))
			{
				continue;
			}
			float ratio = std::max(0.f, shell.life / shell.maxLife);
			g_Renderer->DrawSolidRect(screen.x, screen.z + shell.height, 4.5f, 2.2f, 0.98f, 0.80f, 0.36f, ratio);
		}
		for (const FieldBeacon& beacon : g_FieldBeacons)
		{
			Vec2 screen = WorldToScreen(beacon.position.x, beacon.position.z);
			if (!IsVisibleOnScreen(screen, 150.f))
			{
				continue;
			}
			float pulse = 0.72f + 0.28f * sinf(g_WorldTime * 3.5f + beacon.position.x);
			float r = beacon.purified ? 0.24f : 0.98f;
			float g = beacon.purified ? 0.90f : 0.22f;
			float b = beacon.purified ? 0.96f : 0.18f;
			// Ground energy ring + skyward tactical beacon beam
			g_Renderer->DrawEllipse(screen.x, screen.z + 2.f, 44.f * pulse, 20.f * pulse, r, g, b, 0.28f, 28);
			g_Renderer->DrawEllipse(screen.x, screen.z + 2.f, 20.f, 9.f, r, g, b, 0.62f, 18);
			g_Renderer->DrawSolidRect(screen.x, screen.z + 115.f, 18.f * pulse, 230.f, r, g, b, 0.22f);
			g_Renderer->DrawSolidRect(screen.x, screen.z + 120.f, 5.f, 240.f, 1.f, 0.96f, 0.94f, 0.56f * pulse);
			g_Renderer->DrawSprite(1, 10, screen.x, screen.z, 84.f, 84.f);
			std::wstring status = beacon.purified
			                          ? (beacon.label + L" [정화됨]")
			                          : (beacon.label + L" (" + std::to_wstring(beacon.killsProgress) + L"/" +
			                             std::to_wstring(beacon.killsRequired) + L")");
			float tw = g_FontRenderer.Measure(status, 13);
			g_Renderer->DrawSolidRect(screen.x, screen.z + 93.f, tw + 14.f, 20.f, 0.04f, 0.07f, 0.10f, 0.84f);
			DrawText(static_cast<int>(screen.x + g_WindowWidth * 0.5f - tw * 0.5f),
			         static_cast<int>(screen.z + g_WindowHeight * 0.5f + 86.f),
			         status,
			         beacon.purified ? 0.42f : 1.f,
			         beacon.purified ? 0.96f : 0.64f,
			         beacon.purified ? 0.98f : 0.52f,
			         13,
			         true);
		}
		for (const MagneticOrb& orb : g_MagneticOrbs)
		{
			Vec2 screen = WorldToScreen(orb.position.x, orb.position.z);
			if (!IsVisibleOnScreen(screen, 60.f))
			{
				continue;
			}
			g_Renderer->DrawEllipse(
			    screen.x, screen.z + orb.height, 10.f, 10.f, orb.red, orb.green, orb.blue, 0.34f, 12);
			g_Renderer->DrawEllipse(screen.x, screen.z + orb.height, 4.5f, 4.5f, 1.f, 0.99f, 0.92f, 0.96f, 10);
		}
		for (const BeamTrail& beam : g_BeamTrails)
		{
			float ratio = std::max(0.f, beam.life / beam.maxLife);
			Vec2 a = WorldToScreen(beam.start.x, beam.start.z);
			Vec2 b = WorldToScreen(beam.end.x, beam.end.z);
			float dx = b.x - a.x;
			float dy = b.z - a.z;
			float length = sqrtf(dx * dx + dy * dy);
			if (length < 0.01f)
			{
				continue;
			}
			float nx = -dy / length;
			float ny = dx / length;
			float outer = beam.width * (0.55f + 0.45f * ratio);
			float inner = outer * 0.36f;
			g_Renderer->DrawSolidQuad(a.x + nx * outer,
			                          a.z + 22.f + ny * outer,
			                          b.x + nx * outer,
			                          b.z + 22.f + ny * outer,
			                          b.x - nx * outer,
			                          b.z + 22.f - ny * outer,
			                          a.x - nx * outer,
			                          a.z + 22.f - ny * outer,
			                          beam.red,
			                          beam.green,
			                          beam.blue,
			                          ratio * 0.42f);
			g_Renderer->DrawSolidQuad(a.x + nx * inner,
			                          a.z + 22.f + ny * inner,
			                          b.x + nx * inner,
			                          b.z + 22.f + ny * inner,
			                          b.x - nx * inner,
			                          b.z + 22.f - ny * inner,
			                          a.x - nx * inner,
			                          a.z + 22.f - ny * inner,
			                          1.f,
			                          0.97f,
			                          0.92f,
			                          ratio * 0.95f);
		}
		for (const CombatParticle& p : g_Particles)
		{
			float ratio = std::max(0.f, p.life / p.maxLife);
			Vec2 screen = WorldToScreen(p.position.x, p.position.z);
			if (!IsVisibleOnScreen(screen, 80.f))
			{
				continue;
			}
			if (p.ring)
			{
				float expand = 1.f - ratio;
				float rx = p.size * (0.35f + expand * 1.15f);
				float ry = rx * 0.48f;
				g_Renderer->DrawEllipse(
				    screen.x, screen.z + p.height, rx, ry, p.red, p.green, p.blue, ratio * 0.48f, 24);
			}
			else
			{
				float sz = p.size * (0.4f + 0.6f * ratio);
				g_Renderer->DrawEllipse(
				    screen.x, screen.z + p.height, sz, sz, p.red, p.green, p.blue, ratio * 0.92f, 10);
			}
		}
		for (const EnemyProjectile& bolt : g_EnemyProjectiles)
		{
			Vec2 screen = WorldToScreen(bolt.position.x, bolt.position.z);
			if (!IsVisibleOnScreen(screen, 60.f))
			{
				continue;
			}
			DrawSoftShadow(screen, 8.f, 3.f);
			g_Renderer->DrawEllipse(screen.x, screen.z + 20.f, 14.f, 14.f, bolt.red, bolt.green, bolt.blue, 0.36f, 16);
			g_Renderer->DrawEllipse(screen.x, screen.z + 20.f, 7.f, 7.f, 1.f, 0.94f, 0.96f, 0.98f, 12);
		}
		for (const FloatingText& item : g_FloatingTexts)
		{
			Vec2 screen = WorldToScreen(item.position.x, item.position.z);
			if (!IsVisibleOnScreen(screen, 90.f))
			{
				continue;
			}
			float elapsed = item.maxLife - item.life;
			float x = screen.x + g_WindowWidth * 0.5f + item.vx * elapsed;
			float y = screen.z + g_WindowHeight * 0.5f + item.height;
			int fontSize = 18;
			bool bold = false;
			float r = 0.95f;
			float g = 0.96f;
			float b = 0.98f;
			if (item.kind == FCT_CRIT)
			{
				fontSize = 23;
				bold = true;
				r = 1.f;
				g = 0.58f;
				b = 0.18f;
			}
			else if (item.kind == FCT_RESIST)
			{
				fontSize = 14;
				r = 0.64f;
				g = 0.74f;
				b = 0.80f;
			}
			else if (item.kind == FCT_PLAYER_HIT)
			{
				fontSize = 21;
				bold = true;
				r = 1.f;
				g = 0.28f;
				b = 0.24f;
			}
			else if (item.kind == FCT_HEAL)
			{
				fontSize = 16;
				bold = true;
				r = 0.38f;
				g = 0.96f;
				b = 0.56f;
			}
			else if (item.kind == FCT_STATUS)
			{
				fontSize = 15;
				bold = true;
				r = 0.36f;
				g = 0.92f;
				b = 0.98f;
			}
			float textW = g_FontRenderer.Measure(item.text, fontSize);
			int drawX = static_cast<int>(x - textW * 0.5f);
			int drawY = static_cast<int>(y);
			DrawText(drawX + 1, drawY - 1, item.text, 0.03f, 0.05f, 0.08f, fontSize, bold);
			DrawText(drawX, drawY, item.text, r, g, b, fontSize, bold);
		}
	}

	void DrawCrosshair()
	{
		if (!g_MouseAimActive || g_Title || g_Journal || g_Talk.open || g_ShowWorldMap || g_InventoryOpen ||
		    g_PauseMenuOpen || g_EndingChoiceOpen || g_EndingReportOpen)
		{
			return;
		}
		float cx = static_cast<float>(g_MouseX) - g_WindowWidth * 0.5f;
		float cy = g_WindowHeight * 0.5f - static_cast<float>(g_MouseY);
		float spread = 7.f + g_CrosshairSpread * 12.f;
		float red = 0.34f;
		float green = 0.93f;
		float blue = 0.96f;
		if (g_SelectedCoreAbility == CORE_ABILITY_PIERCE)
		{
			red = 1.f;
			green = 0.68f;
			blue = 0.24f;
		}
		else if (g_SelectedCoreAbility == CORE_ABILITY_SIPHON)
		{
			red = 0.42f;
			green = 0.96f;
			blue = 0.54f;
		}
		else if (g_SelectedCoreAbility == CORE_ABILITY_OVERLOAD)
		{
			red = 1.f;
			green = 0.34f;
			blue = 0.22f;
		}
		g_Renderer->DrawEllipse(cx, cy, 2.2f, 2.2f, 1.f, 0.98f, 0.94f, 0.95f, 12);
		g_Renderer->DrawSolidRect(cx - spread - 5.f, cy, 8.f, 2.f, red, green, blue, 0.92f);
		g_Renderer->DrawSolidRect(cx + spread + 5.f, cy, 8.f, 2.f, red, green, blue, 0.92f);
		g_Renderer->DrawSolidRect(cx, cy + spread + 5.f, 2.f, 8.f, red, green, blue, 0.92f);
		g_Renderer->DrawSolidRect(cx, cy - spread - 5.f, 2.f, 8.f, red, green, blue, 0.92f);
	}

	void DrawWorldActors()
	{
		std::vector<Actor*> renderQueue;

		{
			ScopedPerformanceStage queueBuildStage(g_PerformanceProfiler,
			                                       PERFORMANCE_STAGE_RENDER_QUEUE_BUILD);
			g_SceneGraph.BuildRenderQueue(renderQueue);
		}

		g_RenderQueueActorCount = renderQueue.size();
		g_ActorsOutsideView = 0;

		for (size_t index = 0; index < renderQueue.size(); ++index)
		{
			if (IsActorOutsideView(*renderQueue[index]))
			{
				++g_ActorsOutsideView;
				continue;
			}

			DrawActor(*renderQueue[index]);
			if (renderQueue[index]->GetType() == ACTOR_TERRAIN)
			{
				DrawGroundScorches();
			}
		}

		DrawCombatEffects();
	}

	void UiPanel(float left,
	             float top,
	             float width,
	             float height,
	             float accentRed = 0.25f,
	             float accentGreen = 0.83f,
	             float accentBlue = 0.87f,
	             float alphaScale = 1.f)
	{
		float x = left + width * 0.5f - g_WindowWidth * 0.5f;
		float y = g_WindowHeight * 0.5f - top - height * 0.5f;
		// Soft drop shadow
		g_Renderer->DrawSolidRect(
		    x + 2.f, y - 3.f, width + 2.f, height + 2.f, 0.0f, 0.01f, 0.02f, 0.42f * alphaScale);
		// Outer subtle tactical frame
		g_Renderer->DrawSolidRect(x, y, width, height, 0.24f, 0.45f, 0.52f, 0.62f * alphaScale);
		// Dark translucent slate interior
		g_Renderer->DrawSolidRect(x,
		                          y,
		                          std::max(0.f, width - 2.f),
		                          std::max(0.f, height - 2.f),
		                          0.043f,
		                          0.070f,
		                          0.102f,
		                          0.86f * alphaScale);
		// Top accent strip
		g_Renderer->DrawSolidRect(
		    x, y + height * 0.5f - 1.5f, width, 3.f, accentRed, accentGreen, accentBlue, 0.96f * alphaScale);
		// Bottom tactical corner ticks
		float tick = std::min(10.f, width * 0.18f);
		float leftEdge = x - width * 0.5f;
		float rightEdge = x + width * 0.5f;
		float bottomEdge = y - height * 0.5f;
		g_Renderer->DrawSolidRect(leftEdge + tick * 0.5f,
		                          bottomEdge + 1.f,
		                          tick,
		                          2.f,
		                          accentRed,
		                          accentGreen,
		                          accentBlue,
		                          0.9f * alphaScale);
		g_Renderer->DrawSolidRect(leftEdge + 1.f,
		                          bottomEdge + tick * 0.5f,
		                          2.f,
		                          tick,
		                          accentRed,
		                          accentGreen,
		                          accentBlue,
		                          0.9f * alphaScale);
		g_Renderer->DrawSolidRect(rightEdge - tick * 0.5f,
		                          bottomEdge + 1.f,
		                          tick,
		                          2.f,
		                          accentRed,
		                          accentGreen,
		                          accentBlue,
		                          0.9f * alphaScale);
		g_Renderer->DrawSolidRect(rightEdge - 1.f,
		                          bottomEdge + tick * 0.5f,
		                          2.f,
		                          tick,
		                          accentRed,
		                          accentGreen,
		                          accentBlue,
		                          0.9f * alphaScale);
	}

	void UiText(float left,
	            float top,
	            const std::wstring& text,
	            float red = 0.88f,
	            float green = 0.93f,
	            float blue = 0.95f,
	            int size = 18,
	            bool bold = false)
	{
		DrawText(static_cast<int>(left),
		         static_cast<int>(g_WindowHeight - top - size),
		         text,
		         red,
		         green,
		         blue,
		         size,
		         bold);
	}

	void UiWrappedText(float left,
	                   float top,
	                   float width,
	                   const std::wstring& text,
	                   float red = 0.86f,
	                   float green = 0.92f,
	                   float blue = 0.94f,
	                   int size = 17)
	{
		std::wstring line;
		float lineHeight = static_cast<float>(size) + 7.f;
		for (wchar_t letter : text)
		{
			std::wstring candidate = line + letter;
			float measured = g_FontRenderer.Measure(candidate, size);
			if ((measured > width || letter == L'\n') && !line.empty())
			{
				UiText(left, top, line, red, green, blue, size);
				top += lineHeight;
				line.clear();
			}
			if (letter != L'\n')
			{
				line += letter;
			}
		}
		if (!line.empty())
		{
			UiText(left, top, line, red, green, blue, size);
		}
	}

	struct RecipeSpec
	{
		const wchar_t* title;
		const wchar_t* effect;
		ItemId matA;
		int countA;
		ItemId matB;
		int countB;
		int currentLevel;
		int maxLevel;
		int iconCell;
	};

	RecipeSpec GetRecipeSpec(int index)
	{
		switch (index)
		{
		case 0:
			return {L"의료 나노킷 제작", L"즉시 체력 60% 회복 ([H])", ITEM_ALLOY_SCRAP, 2, ITEM_ENERGY_CELL, 1, g_Inventory[ITEM_NANO_MEDKIT], 99, 3};
		case 1:
			return {L"과충전 앰플 제작", L"12초 무한 과충전 + 공+35% ([G])", ITEM_ENERGY_CELL, 2, ITEM_OVERCHARGE_CAP, 1, g_Inventory[ITEM_OVERDRIVE_AMP], 99, 1};
		case 2:
			return {L"무기 출력 강화", L"영구 공격력 +4", ITEM_ALLOY_SCRAP, 3 + g_UpgradeLevels[0] * 2, ITEM_ENERGY_CELL, 1 + g_UpgradeLevels[0], g_UpgradeLevels[0], 6, 1};
		case 3:
			return {L"외골격 장갑 강화", L"영구 최대 HP +25 · 방어 +2", ITEM_ALLOY_SCRAP, 3 + g_UpgradeLevels[1] * 2, ITEM_BULWARK_PLATE, 1 + g_UpgradeLevels[1], g_UpgradeLevels[1], 6, 3};
		case 4:
			return {L"코어 냉각기 개조", L"모든 스킬 쿨타임 -10%", ITEM_ENERGY_CELL, 2 + g_UpgradeLevels[2] * 2, ITEM_OVERCHARGE_CAP, 1 + g_UpgradeLevels[2] / 2, g_UpgradeLevels[2], 4, 2};
		default:
			return {L"추력 부스터 개조", L"이동 속도 +0.35 · 대시 쿨 감소", ITEM_ALLOY_SCRAP, 3 + g_UpgradeLevels[3] * 2, ITEM_BULWARK_PLATE, 1 + g_UpgradeLevels[3], g_UpgradeLevels[3], 4, 4};
		}
	}

	bool UseConsumable(ItemId id)
	{
		if (id == ITEM_NANO_MEDKIT)
		{
			if (g_Inventory[ITEM_NANO_MEDKIT] <= 0)
			{
				SetMessage(L"의료 나노킷이 없습니다. [I] 인벤토리에서 합금 파편+에너지 셀로 제작하세요.", 3.f);
				return false;
			}
			if (g_PlayerStats.health >= g_PlayerStats.maxHealth - 0.5f)
			{
				SetMessage(L"체력이 이미 가득 차 있습니다.", 2.f);
				return false;
			}
			--g_Inventory[ITEM_NANO_MEDKIT];
			float heal = g_PlayerStats.maxHealth * 0.60f;
			g_PlayerStats.health = std::min(g_PlayerStats.maxHealth, g_PlayerStats.health + heal);
			g_PlayerDisplayHealth = g_PlayerStats.health;
			if (g_PlayerActor != NULL)
			{
				Vec2 pos = GetActorPosition(g_PlayerActor);
				SpawnBurst(pos, 22.f, 16, 5.2f, 4.6f, 0.40f, 0.34f, 0.98f, 0.54f, true);
				SpawnFloatingText(pos, 96.f, L"+" + std::to_wstring(static_cast<int>(ceilf(heal))) + L" HP", FCT_HEAL);
			}
			CombatSound(L"Assets/Audio/skill.wav");
			SetMessage(L"의료 나노킷 사용! 체력을 60% 회복했습니다.", 2.5f);
			return true;
		}
		if (id == ITEM_OVERDRIVE_AMP)
		{
			if (g_Inventory[ITEM_OVERDRIVE_AMP] <= 0)
			{
				SetMessage(L"과충전 앰플이 없습니다. [I] 인벤토리에서 에너지 셀+축전기로 제작하세요.", 3.f);
				return false;
			}
			--g_Inventory[ITEM_OVERDRIVE_AMP];
			g_OverdriveTimer = 12.f;
			g_Overcharge = 100.f;
			if (g_PlayerActor != NULL)
			{
				Vec2 pos = GetActorPosition(g_PlayerActor);
				SpawnBurst(pos, 24.f, 22, 7.2f, 5.8f, 0.48f, 1.f, 0.72f, 0.22f, true);
				SpawnFloatingText(pos, 106.f, L"과충전 폭주 12초!", FCT_STATUS);
			}
			AddCameraShake(0.18f, 0.16f);
			CombatSound(L"Assets/Audio/breach.wav");
			SetMessage(L"전술 과충전 앰플 주입! 12초간 무한 과충전과 공격력 +35%가 유지됩니다.", 3.5f);
			return true;
		}
		return false;
	}

	bool TryCraftRecipe(int index)
	{
		if (index < 0 || index >= 6)
		{
			return false;
		}
		RecipeSpec spec = GetRecipeSpec(index);
		if (index >= 2 && spec.currentLevel >= spec.maxLevel)
		{
			SetMessage(std::wstring(spec.title) + L" · 이미 최대 강화 단계입니다.", 2.5f);
			return false;
		}
		if (g_Inventory[spec.matA] < spec.countA || g_Inventory[spec.matB] < spec.countB)
		{
			SetMessage(L"재료가 부족합니다. 필드 병기·정예·비컨에서 재료를 수집하세요.", 2.5f);
			return false;
		}
		g_Inventory[spec.matA] -= spec.countA;
		g_Inventory[spec.matB] -= spec.countB;
		if (index == 0)
		{
			AddItem(ITEM_NANO_MEDKIT, 1, false);
			SetMessage(L"의료 나노킷 1개를 제작했습니다! 전투 중 [H]로 즉시 회복하세요.", 3.f);
		}
		else if (index == 1)
		{
			AddItem(ITEM_OVERDRIVE_AMP, 1, false);
			SetMessage(L"전술 과충전 앰플 1개를 제작했습니다! 전투 중 [G]로 사용하세요.", 3.f);
		}
		else if (index == 2)
		{
			++g_UpgradeLevels[0];
			g_PlayerStats.attackPower += 4.f;
			SetMessage(L"무기 출력 강화 완료! 공격력이 " +
			               std::to_wstring(static_cast<int>(g_PlayerStats.attackPower)) + L"으로 상승했습니다.",
			           3.5f);
		}
		else if (index == 3)
		{
			++g_UpgradeLevels[1];
			g_PlayerStats.maxHealth += 25.f;
			g_PlayerStats.health = std::min(g_PlayerStats.maxHealth, g_PlayerStats.health + 25.f);
			g_PlayerDisplayHealth = g_PlayerStats.health;
			g_PlayerStats.defense += 2.f;
			SetMessage(L"외골격 장갑 강화 완료! 최대 HP +25, 방어력 +2 상승했습니다.", 3.5f);
		}
		else if (index == 4)
		{
			++g_UpgradeLevels[2];
			SetMessage(L"코어 냉각기 개조 완료! 모든 스킬 쿨타임이 영구 감소했습니다.", 3.5f);
		}
		else if (index == 5)
		{
			++g_UpgradeLevels[3];
			g_PlayerStats.moveSpeed += 0.35f;
			SetMessage(L"추력 부스터 개조 완료! 이동 속도와 대시 회전율이 향상되었습니다.", 3.5f);
		}
		if (g_PlayerActor != NULL)
		{
			Vec2 pos = GetActorPosition(g_PlayerActor);
			SpawnBurst(pos, 22.f, 18, 6.f, 5.f, 0.40f, 0.98f, 0.76f, 0.28f, true);
		}
		CombatSound(L"Assets/Audio/skill.wav");
		return true;
	}

	bool IsGroundPositionWalkable(Vec2 position);
	void SaveJourney();
	void GainExperience(int amount);
	void DamageEnemy(size_t enemyIndex, float damage, CoreAbility coreAbility);
	void Transmission(const std::wstring& speaker, const std::wstring& line);

#include "PauseAndEndingUi.inl"
#include "FrontierFeatures.inl"
#include "InventoryUi.inl"

	void DrawConversation()
	{
		g_Renderer->DrawSolidRect(0.f,
		                          0.f,
		                          static_cast<float>(g_WindowWidth),
		                          static_cast<float>(g_WindowHeight),
		                          0.01f,
		                          0.02f,
		                          0.035f,
		                          0.45f);
		float width = std::min(790.f, g_WindowWidth - 24.f);
		float left = (g_WindowWidth - width) * 0.5f;
		float top = g_WindowHeight - 216.f;
		UiPanel(left, top, width, 198.f, 0.28f, 0.85f, 0.89f);
		float inset = width >= 480.f ? 124.f : 18.f;
		if (width >= 480.f && g_Talk.portrait >= 0)
		{
			float portraitX = left + 62.f - g_WindowWidth * 0.5f;
			float portraitY = g_WindowHeight * 0.5f - top - 99.f;
			g_Renderer->DrawSolidRect(portraitX, portraitY, 96.f, 152.f, 0.08f, 0.14f, 0.19f, 0.90f);
			g_Renderer->DrawSprite(
			    0, g_Talk.portrait, portraitX, g_WindowHeight * 0.5f - top - 154.f, 112.f, 112.f);
		}
		UiText(
		    left + inset, top + 16.f, g_Talk.speaker + L"  ·  " + g_Talk.role, 0.38f, 0.88f, 0.92f, 20, true);
		UiWrappedText(left + inset, top + 52.f, width - inset - 20.f, g_Talk.line, 0.90f, 0.94f, 0.96f, 17);
		g_TalkChoiceRects[0] = {};
		g_TalkChoiceRects[1] = {};
		if (!g_Talk.question.empty())
		{
			g_TalkChoiceRects[0] = {left + inset - 6.f, top + 120.f, width - inset - 16.f, 24.f};
			UiText(left + inset, top + 124.f, L"[1] " + g_Talk.question, 0.98f, 0.78f, 0.36f, 16, true);
		}
		if (g_Talk.routing || g_Choice == 1 || g_Choice == 2)
		{
			g_TalkChoiceRects[1] = {left + inset - 6.f, top + 144.f, width - inset - 16.f, 24.f};
			UiText(left + inset,
			       top + 148.f,
			       g_Choice == 1   ? L"[2] 객실 녹음 복구"
			       : g_Choice == 2 ? L"[E] 오늘은 명부를 보관한다"
			                       : L"[2] 새벽 초소로 구조 신호 전송",
			       0.98f,
			       0.78f,
			       0.36f,
			       16,
			       true);
		}
		g_TalkCloseRect = {left + inset - 6.f, top + 169.f, 220.f, 24.f};
		UiText(left + inset, top + 173.f, L"E / Esc / 클릭  대화 마치기", 0.56f, 0.68f, 0.73f, 14);
	}

	bool GetTrackedObjective(Vec2& target, std::wstring& label)
	{
		if (g_HasCustomPin && !g_TrackBoss)
		{
			target = g_CustomPin;
			label = L"사용자 핀 · 목적지";
			return true;
		}
		if (SignalTracked())
		{
			if (g_Signal == Signal::Beacon)
			{
				target = g_Trip.arrived || g_Trip.walking ? GetActorPosition(g_NpcActors[Patient()])
				                                          : Site(g_Trip.found ? "gate" : "truck");
				label = g_Trip.arrived   ? L"구호등 아래 운반원"
				        : g_Trip.walking ? L"귀환 중인 운반원"
				        : g_Trip.found   ? L"정비문 또는 호출기"
				                         : L"전복된 수송차";
				return true;
			}
			if (g_Signal == Signal::Archived)
			{
				target = GetActorPosition(g_NpcActors[0]);
				label = L"한서윤 · 피난민 명부";
				return true;
			}
			Actor* site = g_PurifierActor;
			label = L"호숫가 중계기";
			if (g_Signal == Signal::Module)
			{
				site = g_ExchangeActor;
				label = L"나루터 전력 분배기";
			}
			if (g_Signal == Signal::Rescue)
			{
				site = g_Receiver;
				label = L"새벽 초소 수신기";
			}
			target = GetActorPosition(site);
			return true;
		}
		if ((g_TrackBoss || g_Quest == QUEST_COMPLETE) && !g_BossDefeated)
		{
			for (size_t i = 0; i < g_Enemies.size() && i < g_EnemyActors.size(); ++i)
			{
				if (g_Enemies[i].alive && g_Enemies[i].archetype == ENEMY_ALPHA)
				{
					target = GetActorPosition(g_EnemyActors[i]);
					label = L"봉인 수호기 A-03";
					return true;
				}
			}
		}
		switch (g_Quest)
		{
		case QUEST_MEET_ARCHIVIST:
		case QUEST_RETURN_TO_ARCHIVIST:
			target = GetActorPosition(g_NpcActors[0]);
			label = L"기록관 한서윤";
			return true;
		case QUEST_COLLECT_CORES:
		{
			float closest = 10000.f;
			for (int i = 0; i < 3; ++i)
			{
				if (!g_CoreCollected[i])
				{
					Vec2 point = GetActorPosition(g_QuestCoreActors[i]);
					float distance = Distance(point, GetActorPosition(g_PlayerActor));
					if (distance < closest)
					{
						closest = distance;
						target = point;
					}
				}
			}
			label = L"잔류 코어 " + std::to_wstring(g_CoreCount) + L" / 3";
			return closest < 10000.f;
		}
		case QUEST_EXCHANGE_CORES:
			target = GetActorPosition(g_ExchangeActor);
			label = L"교환자 단말기";
			return true;
		case QUEST_CLEANSE_LAKE:
			target = GetActorPosition(g_PurifierActor);
			label = L"호숫가 정화 장치";
			return true;
		default:
			for (int t = 1; t < 5 && t < static_cast<int>(g_World.towns.size()); ++t)
			{
				if (!g_TownReclaimed[t])
				{
					target = {g_World.towns[t].center.x, g_World.towns[t].center.z};
					label = L"미개척 거점 · " + Utf8ToWide(g_World.towns[t].name);
					return true;
				}
			}
			target = {g_World.towns[4].center.x, g_World.towns[4].center.z};
			label = L"개척 완료 · 별빛 성소";
			return true;
		}
	}

	Vec2 MapPosition(Vec2 point, float centerX, float centerY)
	{
		return {centerX + (point.x - point.z) * 0.50f, centerY - (point.x + point.z) * 0.25f};
	}

	void DrawHud()
	{
		g_Renderer->SetDrawCallCategory(DRAW_CATEGORY_UI);
		glDisable(GL_DEPTH_TEST);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		if (g_Title)
		{
			g_Renderer->DrawSolidRect(0.f,
			                          0.f,
			                          static_cast<float>(g_WindowWidth),
			                          static_cast<float>(g_WindowHeight),
			                          0.010f,
			                          0.018f,
			                          0.032f,
			                          0.78f);
			float w = std::min(620.f, g_WindowWidth - 28.f);
			float x = (g_WindowWidth - w) * 0.5f;
			float y = g_WindowHeight * 0.22f;
			UiPanel(x, y, w, 336.f, 0.28f, 0.88f, 0.94f);
			UiText(x + 26.f, y + 20.f, L"잔광의 항로  //  AFTERLIGHT", 0.40f, 0.92f, 0.96f, 26, true);
			UiText(x + 26.f,
			       y + 56.f,
			       L"우주 전쟁 이후의 개척형 2.5D 오픈월드 액션 RPG",
			       0.66f,
			       0.80f,
			       0.86f,
			       15);
			g_TitleContinueRect = {x + 24.f, y + 102.f, w - 48.f, 46.f};
			UiPanel(x + 24.f,
			        y + 102.f,
			        w - 48.f,
			        46.f,
			        g_HasSave ? 0.98f : 0.34f,
			        g_HasSave ? 0.78f : 0.40f,
			        g_HasSave ? 0.32f : 0.46f);
			UiText(x + 42.f,
			       y + 114.f,
			       g_HasSave ? L"[1 / 클릭]  저장된 항로 이어하기" : L"[1]  기록된 항로가 없습니다",
			       g_HasSave ? 1.f : 0.50f,
			       g_HasSave ? 0.86f : 0.56f,
			       g_HasSave ? 0.40f : 0.62f,
			       18,
			       g_HasSave);
			g_TitleNewRect = {x + 24.f, y + 160.f, w - 48.f, 46.f};
			UiPanel(x + 24.f, y + 160.f, w - 48.f, 46.f, 0.34f, 0.90f, 0.96f);
			UiText(x + 42.f, y + 172.f, L"[2 / 클릭]  새 개척 여정 시작", 0.94f, 0.97f, 0.99f, 18, true);
			UiWrappedText(x + 26.f,
			              y + 224.f,
			              w - 52.f,
			              L"WASD 이동 · LMB 사격 · RMB 패링 베기 · Shift 대시 · F 코어 기술 · I 제작/모듈 · M 실시간 지도",
			              0.68f,
			              0.82f,
			              0.88f,
			              13);
			UiText(x + 26.f, y + 296.f, L"ESC 종료   ·   [B] 배경음 전환", 0.52f, 0.66f, 0.72f, 14);
			return;
		}
		if (g_Journal)
		{
			DrawCodexJournal();
			return;
		}
		if (g_InventoryOpen)
		{
			DrawInventoryPanel();
			return;
		}
		if (g_Talk.open)
		{
			DrawConversation();
			return;
		}
		Vec2 player = GetActorPosition(g_PlayerActor);
		int region = g_World.TownAt(WorldPoint(player.x, player.z));
		std::wstring place = region >= 0 ? Utf8ToWide(g_World.towns[region].name) : L"잊힌 항로 · 외곽 폐허";

		Vec2 target;
		std::wstring targetName;
		bool tracked = GetTrackedObjective(target, targetName);
		float distance = tracked ? Distance(player, target) : 0.f;

		// Top-left: Compact tactical mission tracker
		UiPanel(18.f, 18.f, 298.f, 108.f, 0.25f, 0.83f, 0.87f);
		UiText(32.f, 28.f, place, 0.36f, 0.89f, 0.92f, 15, true);
		UiWrappedText(32.f,
		              51.f,
		              270.f,
		              SignalTracked() ? L"표시된 장치에서 E로 무전을 확인하세요."
		              : g_TrackBoss   ? L"봉인 수호기 A-03 제압"
		                              : QuestObjective(),
		              0.92f,
		              0.95f,
		              0.97f,
		              16);
		UiText(32.f,
		       98.f,
		       targetName + L" · " + std::to_wstring(static_cast<int>(ceilf(distance))) + L"m",
		       0.98f,
		       0.78f,
		       0.34f,
		       14,
		       true);
		UiText(198.f, 28.f, L"[T] 보스  [N] 수첩", 0.56f, 0.70f, 0.76f, 13);

		// On-screen directional objective pip
		if (tracked && distance > 1.5f)
		{
			Vec2 screen = WorldToScreen(target.x, target.z);
			float x =
			    std::max(-g_WindowWidth * 0.5f + 332.f, std::min(g_WindowWidth * 0.5f - 270.f, screen.x));
			float y = std::max(-g_WindowHeight * 0.5f + 130.f,
			                   std::min(g_WindowHeight * 0.5f - 110.f, screen.z + 96.f));
			float pulse = sinf(g_WorldTime * 3.f) * 2.f;
			g_Renderer->DrawEllipse(x, y + pulse, 15.f, 15.f, 0.05f, 0.11f, 0.15f, 0.88f, 24);
			float angle = atan2f(screen.z - y, screen.x - x);
			g_Renderer->DrawSolidTriangle(x + cosf(angle) * 11.f,
			                              y + sinf(angle) * 11.f + pulse,
			                              x + cosf(angle + 2.4f) * 7.f,
			                              y + sinf(angle + 2.4f) * 7.f + pulse,
			                              x + cosf(angle - 2.4f) * 7.f,
			                              y + sinf(angle - 2.4f) * 7.f + pulse,
			                              1.f,
			                              0.80f,
			                              0.28f,
			                              1.f);
		}

		std::vector<MapMarker> mapMarkers;
		for (size_t i = 0; i < g_World.towns.size(); ++i)
		{
			const auto& town = g_World.towns[i];
			MapMarker marker;
			marker.position = town.center;
			bool reclaimed = (i < 5) ? g_TownReclaimed[i] : true;
			marker.label = Utf8ToWide(town.name) + (reclaimed ? L"" : L" [미개척]");
			marker.kind = reclaimed ? 0 : 5;
			mapMarkers.push_back(marker);
		}
		MapMarker lakeMarker;
		lakeMarker.position = g_World.lake;
		lakeMarker.label = L"잿빛 호수";
		lakeMarker.kind = 1;
		mapMarkers.push_back(lakeMarker);
		for (size_t i = 0; i < g_Enemies.size(); ++i)
		{
			if (g_Enemies[i].alive && g_Enemies[i].archetype == ENEMY_ALPHA)
			{
				Vec2 p = GetActorPosition(g_EnemyActors[i]);
				MapMarker marker;
				marker.position = {p.x, p.z};
				marker.label = GetEnemyLabel(g_Enemies[i]);
				marker.kind = 2;
				mapMarkers.push_back(marker);
			}
		}
		for (const FieldBeacon& beacon : g_FieldBeacons)
		{
			if (!beacon.purified)
			{
				MapMarker marker;
				marker.position = {beacon.position.x, beacon.position.z};
				marker.label = beacon.label;
				marker.kind = 2;
				mapMarkers.push_back(marker);
			}
		}
		if (tracked)
		{
			MapMarker marker;
			marker.position = {target.x, target.z};
			marker.label = targetName;
			marker.kind = 3;
			mapMarkers.push_back(marker);
		}
		if (g_HasCustomPin)
		{
			MapMarker pinMarker;
			pinMarker.position = {g_CustomPin.x, g_CustomPin.z};
			pinMarker.label = L"목적지 핀";
			pinMarker.kind = 6;
			mapMarkers.push_back(pinMarker);
		}
		MapMarker playerMarker;
		playerMarker.position = {player.x, player.z};
		playerMarker.facing = {g_PlayerFacing.x, g_PlayerFacing.z};
		playerMarker.label = L"현재 위치";
		playerMarker.kind = 4;
		mapMarkers.push_back(playerMarker);

		// Top-right: Compact dark tactical radar
		float mapWidth = 236.f;
		float mapLeft = static_cast<float>(g_WindowWidth) - mapWidth - 18.f;
		UiPanel(mapLeft, 18.f, mapWidth, 180.f, 0.25f, 0.83f, 0.87f);
		UiText(mapLeft + 12.f, 27.f, L"전술 레이더", 0.36f, 0.89f, 0.92f, 15, true);
		UiText(mapLeft + mapWidth - 94.f, 29.f, L"[M] 전체 지도", 0.56f, 0.70f, 0.76f, 13);
		g_TacticalMap.Draw(*g_Renderer,
		                   g_FontRenderer,
		                   g_WindowWidth,
		                   g_WindowHeight,
		                   mapLeft + 8.f,
		                   52.f,
		                   mapWidth - 16.f,
		                   136.f,
		                   {player.x, player.z},
		                   4.8f,
		                   mapMarkers,
		                   false);

		// Top-center: Boss encounter bar
		for (size_t i = 0; i < g_Enemies.size(); ++i)
		{
			const auto& enemy = g_Enemies[i];
			if (!enemy.alive || enemy.archetype != ENEMY_ALPHA ||
			    Distance(player, GetActorPosition(g_EnemyActors[i])) > 16.f)
			{
				continue;
			}
			float bossWidth = std::min(360.f, g_WindowWidth * 0.34f);
			UiPanel(g_WindowWidth * 0.5f - bossWidth * 0.5f, 18.f, bossWidth, 54.f, 0.93f, 0.30f, 0.25f);
			UiText(g_WindowWidth * 0.5f - bossWidth * 0.5f + 16.f,
			       26.f,
			       GetBossBannerTitle(enemy),
			       0.98f,
			       0.56f,
			       0.48f,
			       14,
			       true);
			float ratio = std::max(0.f, enemy.health / enemy.maxHealth);
			float delayed = std::max(ratio, std::min(1.f, enemy.displayHealth / enemy.maxHealth));
			float barLen = bossWidth - 32.f;
			float y = g_WindowHeight * 0.5f - 54.f;
			g_Renderer->DrawSolidRect(0.f, y, barLen, 10.f, 0.12f, 0.08f, 0.10f, 0.95f);
			g_Renderer->DrawSolidRect(
			    -barLen * 0.5f * (1.f - delayed), y, barLen * delayed, 8.f, 0.96f, 0.90f, 0.74f, 0.85f);
			g_Renderer->DrawSolidRect(
			    -barLen * 0.5f * (1.f - ratio), y, barLen * ratio, 8.f, 0.92f, 0.27f, 0.22f, 1.f);
		}

		// Bottom-left: Player vitals with white damage delay bar & dodge stamina
		float bottom = static_cast<float>(g_WindowHeight) - 102.f;
		float statusWidth = std::min(336.f, g_WindowWidth * 0.29f);
		UiPanel(18.f, bottom, statusWidth, 84.f, 0.25f, 0.83f, 0.87f);
		UiText(32.f,
		       bottom + 10.f,
		       L"LV." + std::to_wstring(g_PlayerStats.level) + L"  기억을 잃은 병기",
		       0.92f,
		       0.96f,
		       0.98f,
		       16,
		       true);
		std::wstring hpLabel = std::to_wstring(static_cast<int>(ceilf(std::max(0.f, g_PlayerStats.health)))) +
		                       L" / " + std::to_wstring(static_cast<int>(g_PlayerStats.maxHealth));
		float hpLabelW = g_FontRenderer.Measure(hpLabel, 14);
		UiText(18.f + statusWidth - hpLabelW - 14.f, bottom + 12.f, hpLabel, 0.98f, 0.55f, 0.48f, 14, true);

		float health = std::max(0.f, std::min(1.f, g_PlayerStats.health / g_PlayerStats.maxHealth));
		float delayedHealth =
		    std::max(health, std::min(1.f, g_PlayerDisplayHealth / g_PlayerStats.maxHealth));
		float dodgeReady = 1.f - std::max(0.f, std::min(1.f, g_DodgeCooldown / GetDodgeCooldownMax()));
		float xp = std::max(
		    0.f, std::min(1.f, static_cast<float>(g_PlayerStats.experience) / g_PlayerStats.experienceToNextLevel));
		float barWidth = statusWidth - 28.f;
		float barX = 18.f + statusWidth * 0.5f - g_WindowWidth * 0.5f;
		float barY = g_WindowHeight * 0.5f - bottom - 41.f;
		g_Renderer->DrawSolidRect(barX, barY, barWidth, 12.f, 0.11f, 0.14f, 0.18f, 0.95f);
		g_Renderer->DrawSolidRect(barX - barWidth * 0.5f * (1.f - delayedHealth),
		                          barY,
		                          barWidth * delayedHealth,
		                          10.f,
		                          0.97f,
		                          0.91f,
		                          0.78f,
		                          0.88f);
		g_Renderer->DrawSolidRect(
		    barX - barWidth * 0.5f * (1.f - health), barY, barWidth * health, 10.f, 0.89f, 0.27f, 0.24f, 1.f);
		// Dodge gauge
		UiText(32.f, bottom + 53.f, L"회피", 0.58f, 0.74f, 0.80f, 13);
		float dodgeBarW = barWidth - 42.f;
		float dodgeBarX = 32.f + 42.f + dodgeBarW * 0.5f - g_WindowWidth * 0.5f;
		float dodgeBarY = g_WindowHeight * 0.5f - bottom - 60.f;
		g_Renderer->DrawSolidRect(dodgeBarX, dodgeBarY, dodgeBarW, 6.f, 0.09f, 0.14f, 0.18f, 0.95f);
		g_Renderer->DrawSolidRect(dodgeBarX - dodgeBarW * 0.5f * (1.f - dodgeReady),
		                          dodgeBarY,
		                          dodgeBarW * dodgeReady,
		                          5.f,
		                          dodgeReady >= 0.99f ? 0.30f : 0.22f,
		                          dodgeReady >= 0.99f ? 0.87f : 0.56f,
		                          dodgeReady >= 0.99f ? 0.90f : 0.64f,
		                          1.f);
		// Slim XP bar along bottom
		float xpY = g_WindowHeight * 0.5f - bottom - 74.f;
		g_Renderer->DrawSolidRect(barX, xpY, barWidth, 4.f, 0.10f, 0.14f, 0.18f, 0.95f);
		g_Renderer->DrawSolidRect(
		    barX - barWidth * 0.5f * (1.f - xp), xpY, barWidth * xp, 3.f, 0.96f, 0.74f, 0.28f, 1.f);

		// Bottom-center: 4 core weapon slots + F active skill gauge
		float clusterWidth = 4.f * 74.f + 108.f;
		float slotLeft = std::max(statusWidth + 32.f, (g_WindowWidth - clusterWidth) * 0.5f);
		const wchar_t* names[] = {L"관통", L"정지", L"흡수", L"과부하"};
		for (int i = 0; i < 4; ++i)
		{
			CoreAbility ability = static_cast<CoreAbility>(i + 1);
			bool active = g_SelectedCoreAbility == ability;
			bool unlocked = g_UnlockedCoreAbilities[ability];
			float x = slotLeft + i * 74.f;
			UiPanel(x,
			        bottom,
			        68.f,
			        84.f,
			        active ? 0.98f : 0.22f,
			        active ? 0.66f : 0.62f,
			        active ? 0.22f : 0.68f);
			g_Renderer->DrawSprite(3,
			                       static_cast<int>(ability),
			                       x + 34.f - g_WindowWidth * 0.5f,
			                       g_WindowHeight * 0.5f - bottom - 47.f,
			                       36.f,
			                       36.f,
			                       false,
			                       unlocked ? 1.f : 0.25f);
			UiText(x + 7.f, bottom + 6.f, std::to_wstring(i + 1), 0.56f, 0.70f, 0.76f, 13, true);
			UiText(x + 9.f,
			       bottom + 62.f,
			       unlocked ? names[i] : L"잠김",
			       active ? 0.99f : (unlocked ? 0.86f : 0.45f),
			       active ? 0.82f : (unlocked ? 0.92f : 0.52f),
			       active ? 0.44f : (unlocked ? 0.94f : 0.56f),
			       14,
			       active);
		}
		float skillX = slotLeft + 4.f * 74.f;
		float skillMaxCd = (g_SelectedCoreAbility == CORE_ABILITY_PIERCE     ? 3.f
		                    : g_SelectedCoreAbility == CORE_ABILITY_STASIS   ? 5.f
		                    : g_SelectedCoreAbility == CORE_ABILITY_SIPHON   ? 6.f
		                    : g_SelectedCoreAbility == CORE_ABILITY_OVERLOAD ? 8.f
		                                                                     : 4.f) *
		                   GetSkillCooldownScale();
		float skillRatio =
		    1.f - std::max(0.f, std::min(1.f, g_SkillCooldown[g_SelectedCoreAbility] / skillMaxCd));
		bool skillReady = g_SkillCooldown[g_SelectedCoreAbility] <= 0.f;
		float skillPulse = skillReady ? (0.78f + 0.22f * sinf(g_WorldTime * 5.f)) : 0.45f;
		UiPanel(skillX, bottom, 114.f, 84.f, 0.28f * skillPulse, 0.90f * skillPulse, 0.96f * skillPulse);
		UiText(skillX + 10.f, bottom + 8.f, L"[F] 코어 기술", 0.36f, 0.89f, 0.92f, 13, true);
		UiText(skillX + 10.f,
		       bottom + 31.f,
		       SKILL_NAMES[g_SelectedCoreAbility],
		       0.95f,
		       0.98f,
		       1.f,
		       15,
		       true);
		float sBarW = 94.f;
		float sBarX = skillX + 57.f - g_WindowWidth * 0.5f;
		float sBarY = g_WindowHeight * 0.5f - bottom - 67.f;
		g_Renderer->DrawSolidRect(sBarX, sBarY, sBarW, 10.f, 0.10f, 0.16f, 0.20f, 0.95f);
		g_Renderer->DrawSolidRect(sBarX - sBarW * 0.5f * (1.f - skillRatio),
		                          sBarY,
		                          sBarW * skillRatio,
		                          8.f,
		                          skillReady ? 0.36f : 0.22f,
		                          skillReady ? 0.94f : 0.62f,
		                          skillReady ? 1.f : 0.72f,
		                          1.f);
		if (!skillReady)
		{
			UiText(skillX + 44.f,
			       bottom + 60.f,
			       std::to_wstring(static_cast<int>(ceilf(g_SkillCooldown[g_SelectedCoreAbility]))) + L"s",
			       0.98f,
			       0.84f,
			       0.46f,
			       12,
			       true);
		}

		// Right-middle combat combo & overcharge gauge (appears dynamically during combat)
		if (g_ComboHits >= 2 || g_Overcharge >= 12.f)
		{
			float cx = static_cast<float>(g_WindowWidth) - 216.f;
			float cy = 216.f;
			bool hot = g_Overcharge >= 50.f;
			UiPanel(cx, cy, 198.f, 66.f, hot ? 1.f : 0.32f, hot ? 0.66f : 0.86f, hot ? 0.20f : 0.94f);
			UiText(cx + 12.f,
			       cy + 9.f,
			       std::to_wstring(std::max(1, g_ComboHits)) + L" HIT  " + (hot ? L"과충전!" : L"콤보"),
			       hot ? 1.f : 0.42f,
			       hot ? 0.78f : 0.94f,
			       hot ? 0.30f : 0.98f,
			       17,
			       true);
			float ocW = 174.f;
			float ocX = cx + 99.f - g_WindowWidth * 0.5f;
			float ocY = g_WindowHeight * 0.5f - cy - 48.f;
			float ocRatio = std::max(0.f, std::min(1.f, g_Overcharge / 100.f));
			g_Renderer->DrawSolidRect(ocX, ocY, ocW, 8.f, 0.10f, 0.14f, 0.18f, 0.95f);
			g_Renderer->DrawSolidRect(ocX - ocW * 0.5f * (1.f - ocRatio),
			                          ocY,
			                          ocW * ocRatio,
			                          6.f,
			                          hot ? 1.f : 0.32f,
			                          hot ? 0.68f : 0.88f,
			                          hot ? 0.22f : 0.96f,
			                          1.f);
		}

		// Bottom-right: Quick-use consumables + Inventory/Craft & keycaps
		if (g_WindowWidth >= 1060)
		{
			float keyW = 248.f;
			float keyX = static_cast<float>(g_WindowWidth) - keyW - 18.f;
			UiPanel(keyX, bottom, keyW, 84.f, 0.25f, 0.83f, 0.87f);
			UiText(keyX + 12.f,
			       bottom + 9.f,
			       L"[H] 나노킷 ×" + std::to_wstring(g_Inventory[ITEM_NANO_MEDKIT]) + L"   [G] 앰플 ×" +
			           std::to_wstring(g_Inventory[ITEM_OVERDRIVE_AMP]),
			       0.38f,
			       0.96f,
			       0.62f,
			       13,
			       true);
			UiText(keyX + 12.f, bottom + 34.f, L"[I/Tab] 인벤토리 · 제작/강화", 0.98f, 0.80f, 0.36f, 13, true);
			UiText(keyX + 12.f, bottom + 58.f, L"[LMB] 사격  [RMB] 베기  [Shift] 대시", 0.64f, 0.78f, 0.84f, 12);
		}
		DrawLootToasts();
		DrawAmbientMotesAndBanners(player);

		// Slim transient toast notification (only when message is active)
		if (g_MessageTimer > 0.f && !g_Message.empty())
		{
			float textWidth = g_FontRenderer.Measure(g_Message, 15);
			float width = std::min(std::max(340.f, textWidth + 36.f), static_cast<float>(g_WindowWidth) - 48.f);
			float height = textWidth > width - 32.f ? 62.f : 38.f;
			float left = (g_WindowWidth - width) * 0.5f;
			float top = bottom - height - 14.f;
			UiPanel(left, top, width, height, 0.96f, 0.70f, 0.28f);
			UiWrappedText(left + 16.f, top + 10.f, width - 32.f, g_Message, 0.96f, 0.92f, 0.80f, 15);
		}

		if (g_ShowWorldMap)
		{
			float backdropAlpha = std::max(0.14f, std::min(0.76f, (g_MapOpacity - 0.18f) * 1.02f));
			g_Renderer->DrawSolidRect(0.f,
			                          0.f,
			                          static_cast<float>(g_WindowWidth),
			                          static_cast<float>(g_WindowHeight),
			                          0.012f,
			                          0.025f,
			                          0.040f,
			                          backdropAlpha);
			float left = 42.f, top = 38.f;
			float width = static_cast<float>(g_WindowWidth) - 84.f;
			float height = static_cast<float>(g_WindowHeight) - 76.f;
			UiPanel(left, top, width, height, 0.28f, 0.86f, 0.90f, g_MapOpacity);
			UiText(left + 22.f, top + 16.f, L"항로 탐색  //  PLANET SURVEY", 0.36f, 0.89f, 0.92f, 23, true);
			UiText(left + width - 350.f,
			       top + 24.f,
			       L"탐사율 " + std::to_wstring(g_TacticalMap.ExploredPercent()) + L"%   ·   M / ESC 닫기",
			       0.62f,
			       0.76f,
			       0.82f,
			       15);
			g_TacticalMap.Draw(*g_Renderer,
			                   g_FontRenderer,
			                   g_WindowWidth,
			                   g_WindowHeight,
			                   left + 16.f,
			                   top + 64.f,
			                   width - 32.f,
			                   height - 154.f,
			                   g_MapFocus,
			                   g_MapZoom,
			                   mapMarkers,
			                   true,
			                   g_MapOpacity);
			UiText(left + 22.f,
			       top + height - 74.f,
			       L"추적 중  " + targetName + L"  /  " + std::to_wstring(static_cast<int>(ceilf(distance))) +
			           L"m",
			       0.98f,
			       0.78f,
			       0.34f,
			       17,
			       true);
			UiText(left + 22.f,
			       top + height - 38.f,
			       L"WASD 반투명 이동   개척 거점 클릭: 빠른 이동   우클릭: 핀 찍기   휠 확대   T 보스",
			       0.62f,
			       0.76f,
			       0.82f,
			       14);
			UiText(left + width - 410.f,
			       top + height - 72.f,
			       L"청록 거점   파랑 호수   빨강 수호기   하늘 핀",
			       0.62f,
			       0.76f,
			       0.82f,
			       14);
		}
		if (g_EndingChoiceOpen)
		{
			DrawEndingChoiceUi();
		}
		else if (g_EndingReportOpen)
		{
			DrawEndingReportUi();
		}
		else if (g_PauseMenuOpen)
		{
			DrawPauseMenu();
		}
		DrawCrosshair();
	}

	void RenderScene()
	{
		RendererProfileSnapshot rendererSnapshot;

		{
			ScopedPerformanceStage renderStage(g_PerformanceProfiler, PERFORMANCE_STAGE_RENDER_TOTAL);
			g_Renderer->BeginScene();
			glClearColor(0.015f, 0.025f, 0.055f, 1.f);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			DrawWorldActors();
			if (g_PlayerActor != NULL)
			{
				DrawExplorationWorldObjects(GetActorPosition(g_PlayerActor));
			}

			{
				ScopedPerformanceStage postProcessStage(g_PerformanceProfiler,
				                                        PERFORMANCE_STAGE_POST_PROCESS_CPU);
				g_Renderer->PresentWorld(g_WorldTime, g_PlayerHitFlash);
			}

			{
				ScopedPerformanceStage uiStage(g_PerformanceProfiler, PERFORMANCE_STAGE_UI_RENDER);
				DrawHud();
			}

			g_Renderer->FinishFrame();

			if (g_ResourceSmokeTest && ++g_ResourceSmokeFrames == 20)
			{
				std::vector<unsigned char> pixels(g_WindowWidth * g_WindowHeight * 3);
				glPixelStorei(GL_PACK_ALIGNMENT, 1);
				glReadPixels(0, 0, g_WindowWidth, g_WindowHeight, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
				const char* snapshot =
				    g_ModulesSmokeTest     ? "../output/integration/modules.ppm"
				    : g_PauseSmokeTest     ? "../output/integration/pause.ppm"
				    : g_JournalSmokeTest   ? "../output/integration/journal.ppm"
				    : g_EndingSmokeTest    ? "../output/integration/ending.ppm"
				    : g_InventorySmokeTest ? "../output/integration/inventory.ppm"
				    : g_MapSmokeTest       ? "../output/integration/map.ppm"
				    : g_LakeSmokeTest
				        ? "../output/integration/lake.ppm"
				        : (g_SmallSmokeTest ? "../output/integration/small.ppm"
				                            : (g_WildlifeSmokeTest ? "../output/integration/wildlife.ppm"
				                                                   : "../output/integration/runtime.ppm"));
				std::ofstream image(snapshot, std::ios::binary);
				image << "P6\n" << g_WindowWidth << " " << g_WindowHeight << "\n255\n";
				image.write(reinterpret_cast<const char*>(pixels.data()), pixels.size());
				GLenum error = glGetError();
				std::cout << "\n[smoke] gl_error=" << error << " art_textures=5"
				          << " npcs=" << g_World.npcs.size() << " mobs=" << g_Enemies.size() << std::endl;
				glutLeaveMainLoop();
			}

			{
				ScopedPerformanceStage swapStage(g_PerformanceProfiler, PERFORMANCE_STAGE_SWAP_WAIT);
				glutSwapBuffers();
			}

			rendererSnapshot = g_Renderer->GetProfileSnapshot();
		}

		PerformanceFrameContext context;
		context.sceneNodesTotal = g_SceneGraph.GetNodeCount();
		context.actorsTotal = g_SceneGraph.GetActorCount();
		context.actorsActive = g_SceneGraph.GetActiveActorCount();
		context.renderQueueActors = g_RenderQueueActorCount;
		context.actorsOutsideView = g_ActorsOutsideView;
		g_PerformanceProfiler.SubmitFrame(rendererSnapshot, context);
	}

	void SelectCoreAbility(CoreAbility ability)
	{
		if (ability <= CORE_ABILITY_NONE || ability >= CORE_ABILITY_COUNT)
		{
			return;
		}

		if (!g_UnlockedCoreAbilities[ability])
		{
			SetMessage(std::wstring(GetCoreAbilityName(ability)) + L"를 아직 획득하지 못했습니다.", 3.f);
			return;
		}

		g_SelectedCoreAbility = ability;
		SetMessage(std::wstring(GetCoreAbilityName(ability)) + L" 장착. 공격 방식이 변경됩니다.", 3.f);
	}

	void TryDodge()
	{
		if (g_DodgeCooldown > 0.f || g_PlayerActor == NULL)
		{
			return;
		}

		Vec2 moveInput = {0.f, 0.f};
		if (g_KeyDown['w'])
		{
			moveInput.x -= 1.f;
			moveInput.z -= 1.f;
		}
		if (g_KeyDown['s'])
		{
			moveInput.x += 1.f;
			moveInput.z += 1.f;
		}
		if (g_KeyDown['a'])
		{
			moveInput.x -= 1.f;
			moveInput.z += 1.f;
		}
		if (g_KeyDown['d'])
		{
			moveInput.x += 1.f;
			moveInput.z -= 1.f;
		}
		Vec2 direction = Length(moveInput) > 0.01f ? Normalize(moveInput) : GetAimDirection();
		if (Length(direction) <= 0.0001f)
		{
			return;
		}

		g_DodgeDirection = direction;
		g_DodgeTimer = DODGE_DURATION;
		g_DodgeCooldown = GetDodgeCooldownMax();
		g_DashEmpowerTimer = 0.95f;
		g_PlayerInvulnerabilityTimer = DODGE_INVULNERABILITY;
		g_DashGhostTimer = 0.f;
		Vec2 dashOrigin = GetActorPosition(g_PlayerActor);
		if (IsModuleEquipped(MOD_AFTERIMAGE_MINE))
		{
			g_AfterimageMines.push_back({dashOrigin, 0.45f, 0.45f});
		}
		SpawnBurst(dashOrigin, 10.f, 10, 4.8f, 4.2f, 0.30f, 0.34f, 0.90f, 0.96f, true);
		CombatSound(L"Assets/Audio/skill.wav");
	}

	void DamagePlayer(float rawDamage, const wchar_t* message)
	{
		Vec2 playerPos = g_PlayerActor != NULL ? GetActorPosition(g_PlayerActor) : PLAYER_START;
		if (g_PlayerInvulnerabilityTimer > 0.f)
		{
			if (g_DodgeTimer > 0.f)
			{
				++g_TotalJustDodges;
				g_AttackCooldown = 0.f;
				SpawnFloatingText(playerPos, 96.f, L"회피 반격!", FCT_STATUS);
				SpawnBurst(playerPos, 20.f, 10, 4.8f, 4.2f, 0.30f, 0.32f, 0.92f, 0.98f, true);
				CombatSound(L"Assets/Audio/skill.wav");
				SetMessage(L"저스트 회피! 즉시 반격 가능합니다.", 2.f);
			}
			return;
		}

		float damage = std::max(1.f, rawDamage - g_PlayerStats.defense);
		g_PlayerStats.health -= damage;
		g_PlayerInvulnerabilityTimer = 0.36f;
		g_PlayerHitFlash = 0.90f;
		AddCameraShake(0.24f, 0.20f);
		TriggerHitStop(0.030f);
		CombatSound(L"Assets/Audio/impact.wav");
		SpawnBurst(playerPos, 24.f, 10, 5.2f, 4.5f, 0.32f, 0.98f, 0.24f, 0.18f, false);
		SpawnFloatingText(
		    playerPos, 88.f, L"-" + std::to_wstring(static_cast<int>(ceilf(damage))), FCT_PLAYER_HIT);
		SetMessage(message, 2.f);
	}

	void GainExperience(int amount)
	{
		g_PlayerStats.experience += amount;

		while (g_PlayerStats.experience >= g_PlayerStats.experienceToNextLevel)
		{
			g_PlayerStats.experience -= g_PlayerStats.experienceToNextLevel;
			++g_PlayerStats.level;
			g_PlayerStats.experienceToNextLevel += 40;
			g_PlayerStats.maxHealth += 20.f;
			g_PlayerStats.health = g_PlayerStats.maxHealth;
			g_PlayerDisplayHealth = g_PlayerStats.maxHealth;
			g_PlayerStats.attackPower += 5.f;
			g_PlayerStats.defense += 1.f;
			g_PlayerStats.moveSpeed += 0.15f;
			TriggerLevelUpBanner(g_PlayerStats.level);

			std::wostringstream message;
			message << L"레벨 " << g_PlayerStats.level
			        << L" 달성! 체력, 공격력, 방어력, 이동 속도가 상승했습니다.";
			SetMessage(message.str(), 7.f);
		}
	}

	void DropLoot(Vec2 position, CoreAbility coreAbility, bool guaranteedCore)
	{
		LootDrop loot = {};
		loot.spawnPosition = position;
		loot.type = guaranteedCore || NextRandom() % 100 < 70 ? LOOT_CORE : LOOT_MEDICINE;
		loot.coreAbility = coreAbility;
		loot.active = true;
		for (size_t index = 0; index < g_LootDrops.size(); ++index)
		{
			if (g_LootDrops[index].active)
			{
				continue;
			}
			g_LootDrops[index] = loot;
			Actor* actor = g_LootActors[index];
			SetActorPosition(actor, position);
			actor->SetModelName(loot.type == LOOT_CORE ? "core_item" : "medicine_item");
			actor->SetActive(true);
			return;
		}
		g_LootDrops.push_back(loot);
		CreateLootActor(g_LootDrops.size() - 1);
	}

	void AlertEnemySquad(size_t sourceIndex, Vec2 alertOrigin)
	{
		for (size_t i = 0; i < g_Enemies.size() && i < g_EnemyActors.size(); ++i)
		{
			Enemy& ally = g_Enemies[i];
			if (!ally.alive || ally.peaceful)
			{
				continue;
			}
			Vec2 pos = GetActorPosition(g_EnemyActors[i]);
			if (i == sourceIndex || Distance(alertOrigin, pos) <= 11.f)
			{
				if (!ally.provoked)
				{
					ally.provoked = true;
					ally.alertTimer = 0.90f;
				}
			}
		}
	}

	void NotifyBeaconKill(Vec2 killPosition)
	{
		for (FieldBeacon& beacon : g_FieldBeacons)
		{
			if (beacon.purified || Distance(killPosition, beacon.position) > 22.f)
			{
				continue;
			}
			++beacon.killsProgress;
			if (beacon.killsProgress >= beacon.killsRequired)
			{
				beacon.purified = true;
				SpawnBurst(beacon.position, 24.f, 32, 9.f, 7.2f, 0.58f, 0.28f, 0.94f, 1.f, true);
				SpawnScorch(beacon.position, 2.4f, 8.f, 0.28f, 0.90f, 1.f, false);
				SpawnMagneticOrbs(beacon.position, 12, 6, 0.34f, 0.94f, 1.f);
				DropLoot(beacon.position, static_cast<CoreAbility>(1 + (NextRandom() % 3)), true);
				GainExperience(65);
				AddCameraShake(0.32f, 0.26f);
				CombatSound(L"Assets/Audio/breach.wav");
				SpawnFloatingText(beacon.position, 118.f, L"비컨 정화 완료!", FCT_STATUS);
				SetMessage(beacon.label + L" 정화 완료! 주변 위협이 약화되고 코어가 분리되었습니다.", 5.f);
			}
		}
	}

	void DamageEnemy(size_t enemyIndex, float damage, CoreAbility coreAbility)
	{
		if (enemyIndex >= g_Enemies.size() || enemyIndex >= g_EnemyActors.size())
		{
			return;
		}

		Enemy& enemy = g_Enemies[enemyIndex];

		if (!enemy.alive)
		{
			return;
		}

		Vec2 enemyPosForFx = GetActorPosition(g_EnemyActors[enemyIndex]);
		bool exposedSpitter = enemy.archetype == ENEMY_SPITTER && enemy.attackState == ENEMY_ATTACK_RECOVERY;
		bool exposedBulwark =
		    enemy.archetype == ENEMY_BULWARK && (enemy.attackState == ENEMY_ATTACK_WINDUP || enemy.stunTimer > 0.f);
		bool resisted = false;
		bool critical = false;
		bool shieldBroken = false;

		if (enemy.archetype == ENEMY_BULWARK)
		{
			if (exposedBulwark)
			{
				damage *= 1.75f;
				critical = true;
			}
			else if (enemy.shield > 0.f)
			{
				enemy.shield = std::max(0.f, enemy.shield - damage * 0.85f);
				if (enemy.shield <= 0.f)
				{
					shieldBroken = true;
					enemy.stunTimer = 1.25f;
					enemy.attackState = ENEMY_ATTACK_RECOVERY;
					enemy.attackStateTimer = 1.25f;
					critical = true;
				}
				else
				{
					damage *= 0.48f;
					resisted = true;
				}
			}
		}

		if (exposedSpitter)
		{
			damage *= 1.65f;
			critical = true;
		}
		else if (!resisted && !critical && (NextRandom() % 100) < 15)
		{
			damage *= 1.35f;
			critical = true;
		}

		if (IsModuleEquipped(MOD_EXECUTIONER_OPTICS) && !resisted &&
		    (enemy.health <= enemy.maxHealth * 0.40f || enemy.stunTimer > 0.f || shieldBroken))
		{
			damage *= 1.6f;
			critical = true;
			SpawnFloatingText(enemyPosForFx, 114.f, L"처형 치명!", FCT_CRIT);
		}

		CombatSound(critical || shieldBroken ? L"Assets/Audio/breach.wav" : L"Assets/Audio/impact.wav");
		if (coreAbility == CORE_ABILITY_STASIS)
		{
			enemy.slowTimer = std::max(enemy.slowTimer, 2.7f);
		}
		else if (coreAbility == CORE_ABILITY_SIPHON)
		{
			float heal = 3.f;
			g_PlayerStats.health = std::min(g_PlayerStats.maxHealth, g_PlayerStats.health + heal);
			if (g_PlayerActor != NULL)
			{
				SpawnFloatingText(
				    GetActorPosition(g_PlayerActor), 86.f, L"+" + std::to_wstring(static_cast<int>(heal)), FCT_HEAL);
			}
		}

		if (!enemy.peaceful)
		{
			AlertEnemySquad(enemyIndex, enemyPosForFx);
		}
		else
		{
			enemy.provoked = true;
		}
		enemy.health -= damage;
		enemy.hitFlash = 0.14f;
		enemy.lastDamage = static_cast<int>(ceilf(damage));
		enemy.damageTextTimer = 0.7f;
		RegisterComboHit(critical ? 14.f : 7.f);

		if (shieldBroken)
		{
			SpawnFloatingText(enemyPosForFx, 108.f, L"약점 브레이크!", FCT_STATUS);
			SpawnFloatingText(enemyPosForFx, 88.f, std::to_wstring(enemy.lastDamage) + L"!", FCT_CRIT);
			SpawnBurst(enemyPosForFx, 26.f, 16, 7.f, 5.5f, 0.42f, 0.36f, 0.90f, 1.f, true);
			AddCameraShake(0.22f, 0.18f);
			TriggerHitStop(0.036f);
		}
		else if (critical)
		{
			SpawnFloatingText(enemyPosForFx, 92.f, std::to_wstring(enemy.lastDamage) + L"!", FCT_CRIT);
			SpawnBurst(enemyPosForFx, 26.f, 12, 6.5f, 5.f, 0.36f, 1.f, 0.62f, 0.18f, true);
			AddCameraShake(0.16f, 0.14f);
			TriggerHitStop(0.026f);
		}
		else if (resisted)
		{
			SpawnFloatingText(enemyPosForFx, 84.f, std::to_wstring(enemy.lastDamage) + L" 방어", FCT_RESIST);
			SpawnBurst(enemyPosForFx, 24.f, 7, 5.f, 3.6f, 0.24f, 0.32f, 0.84f, 1.f, false);
		}
		else
		{
			SpawnFloatingText(enemyPosForFx, 86.f, std::to_wstring(enemy.lastDamage), FCT_NORMAL);
			if (coreAbility == CORE_ABILITY_STASIS)
			{
				SpawnBurst(enemyPosForFx, 22.f, 7, 4.2f, 4.f, 0.32f, 0.42f, 0.92f, 1.f, false);
			}
			else if (coreAbility == CORE_ABILITY_SIPHON)
			{
				SpawnBurst(enemyPosForFx, 22.f, 6, 3.8f, 3.8f, 0.30f, 0.38f, 0.98f, 0.56f, false);
			}
			else
			{
				SpawnBurst(enemyPosForFx, 22.f, 6, 4.5f, 3.5f, 0.24f, 1.f, 0.86f, 0.46f, false);
			}
		}

		if (enemy.archetype == ENEMY_ALPHA && !enemy.phaseTwo && enemy.health > 0.f &&
		    enemy.health <= enemy.maxHealth * 0.5f)
		{
			enemy.phaseTwo = true;
			SpawnFloatingText(enemyPosForFx, 138.f, L"2페이즈 과부하!", FCT_STATUS);
			SpawnBurst(enemyPosForFx, 28.f, 22, 8.f, 6.5f, 0.52f, 1.f, 0.24f, 0.16f, true);
			AddCameraShake(0.32f, 0.26f);
			SetMessage(std::wstring(GetEnemyLabel(enemy)) + L" 출력 상승! 강화된 패턴에 주의하세요.", 4.f);
		}

		if (enemy.health > 0.f)
		{
			if (exposedBulwark && !shieldBroken)
			{
				SetMessage(L"방벽형 기체의 약점 코어를 타격했습니다!", 2.f);
			}
			return;
		}

		Vec2 enemyPosition = GetActorPosition(g_EnemyActors[enemyIndex]);
		bool isBoss = enemy.archetype == ENEMY_ALPHA;
		if (!enemy.peaceful)
		{
			++g_TotalKills;
			if (IsModuleEquipped(MOD_VAMPIRIC_MATRIX) && g_PlayerActor != NULL)
			{
				float vampHeal = std::max(6.f, g_PlayerStats.maxHealth * 0.08f);
				g_PlayerStats.health = std::min(g_PlayerStats.maxHealth, g_PlayerStats.health + vampHeal);
				g_HealFlashTimer = 0.25f;
				Vec2 pPos = GetActorPosition(g_PlayerActor);
				SpawnBurst(pPos, 20.f, 8, 4.5f, 3.8f, 0.28f, 0.36f, 0.96f, 0.56f, true);
				SpawnFloatingText(pPos, 92.f, L"흡혈 +" + std::to_wstring(static_cast<int>(vampHeal)), FCT_HEAL);
			}
		}
		SpawnBurst(enemyPosition,
		           24.f,
		           isBoss ? 28 : 16,
		           isBoss ? 8.5f : 6.2f,
		           isBoss ? 7.f : 5.f,
		           isBoss ? 0.62f : 0.44f,
		           1.f,
		           0.46f,
		           0.16f,
		           true);
		SpawnBurst(enemyPosition,
		           16.f,
		           isBoss ? 14 : 8,
		           4.f,
		           isBoss ? 5.5f : 4.f,
		           0.48f,
		           0.32f,
		           0.88f,
		           0.96f,
		           false);
		AddCameraShake(isBoss ? 0.42f : 0.22f, isBoss ? 0.34f : 0.18f);
		TriggerHitStop(isBoss ? 0.065f : 0.036f);
		CombatSound(L"Assets/Audio/breach.wav");
		RegisterComboHit(isBoss ? 50.f : 18.f);
		SpawnScorch(enemyPosition, isBoss ? 2.6f : 1.35f, isBoss ? 10.f : 6.f, 1.f, 0.42f, 0.14f, true);
		SpawnMagneticOrbs(enemyPosition,
		                  isBoss ? 16 : (enemy.elite ? 9 : 5),
		                  isBoss ? 5 : 2,
		                  isBoss ? 1.f : 0.36f,
		                  isBoss ? 0.72f : 0.94f,
		                  isBoss ? 0.24f : 1.f);
		if (!enemy.peaceful)
		{
			NotifyBeaconKill(enemyPosition);
		}
		enemy.alive = false;
		g_World.spawns[enemyIndex].position = WorldPoint(enemyPosition.x, enemyPosition.z);
		enemy.respawnTimer = RandomRange(g_World.respawnMinimumSeconds, g_World.respawnMaximumSeconds);
		g_World.RecordEvent(enemy.archetype == ENEMY_ALPHA ? "boss_defeated" : "wildlife_hunted",
		                    enemy.archetype == ENEMY_ALPHA
		                        ? "방랑자가 봉인 수호기 A-03를 처치했습니다."
		                        : "방랑자가 거점 사이의 자동 병기를 정지시켰습니다.",
		                    WorldPoint(enemyPosition.x, enemyPosition.z),
		                    g_WorldTime);
		g_EnemyActors[enemyIndex]->SetActive(true);
		GainExperience(enemy.experienceReward);
		if (enemy.peaceful)
		{
			DropLoot(enemyPosition, CORE_ABILITY_NONE, false);
			AddItem(ITEM_NANO_MEDKIT, 1, !g_ResourceSmokeTest);
			SetMessage(L"변이 사슴에게서 의료 나노킷 재료를 확보했습니다.", 3.f);
			return;
		}
		if (!g_ResourceSmokeTest)
		{
			AddItem(ITEM_ALLOY_SCRAP, isBoss ? 5 : (enemy.elite ? 3 : 1), true);
			if (enemy.archetype == ENEMY_SPITTER)
			{
				AddItem(ITEM_ENERGY_CELL, enemy.elite ? 2 : 1, true);
			}
			else if (enemy.archetype == ENEMY_BULWARK)
			{
				AddItem(ITEM_BULWARK_PLATE, enemy.elite ? 2 : 1, true);
			}
			if (enemy.elite || isBoss)
			{
				AddItem(ITEM_OVERCHARGE_CAP, isBoss ? 2 : 1, true);
			}
		}
		CoreAbility rewardAbility = GetEnemyCoreAbility(enemy.archetype);
		bool guaranteedCore =
		    enemy.archetype == ENEMY_ALPHA || enemy.elite || !g_UnlockedCoreAbilities[rewardAbility];
		DropLoot(enemyPosition, rewardAbility, guaranteedCore);

		if (enemy.archetype == ENEMY_ALPHA)
		{
			if (enemy.finalBoss)
			{
				g_FinalBossDefeated = true;
				SetMessage(L"중앙 감시자 Ω-00 격파! 별빛 성소의 봉인이 풀렸습니다. 단말기를 점화하세요!", 8.f);
			}
			else
			{
				g_BossDefeated = true;
				g_FirstLevelComplete = true;
				SetMessage(L"수호기: 최고 지휘권자의 귀환을 확인했습니다. 봉인 해제. [과부하 코어 E 회수]", 8.f);
			}
		}
		else if (enemy.elite)
		{
			SetMessage(L"정예 병기 격파! 고출력 전투 코어가 분리되었습니다. [E 회수]", 4.f);
		}
		else
		{
			SetMessage(L"적의 전투 코어가 분리되었습니다. E 키로 회수하십시오.", 4.f);
		}
	}

	void DeactivateProjectile(size_t projectileIndex)
	{
		if (projectileIndex >= g_Projectiles.size())
		{
			return;
		}

		g_Projectiles[projectileIndex].active = false;
		g_Projectiles[projectileIndex].remainingLifetime = 0.f;

		if (projectileIndex < g_ProjectileActors.size())
		{
			g_ProjectileActors[projectileIndex]->SetActive(false);
		}
	}

	bool SpawnSingleProjectile(Vec2 direction,
	                           float speed,
	                           float lifetime,
	                           float damage,
	                           CoreAbility ability,
	                           int remainingHits,
	                           bool empowered = false)
	{
		if (Length(direction) <= 0.0001f || g_PlayerActor == NULL)
		{
			return false;
		}
		direction = Normalize(direction);
		for (size_t index = 0; index < g_Projectiles.size() && index < g_ProjectileActors.size(); ++index)
		{
			Projectile& projectile = g_Projectiles[index];
			if (projectile.active)
			{
				continue;
			}
			Vec2 playerPosition = GetActorPosition(g_PlayerActor);
			Vec2 spawnPosition = {playerPosition.x + direction.x * 0.72f,
			                      playerPosition.z + direction.z * 0.72f};
			projectile.velocity = {direction.x * speed, direction.z * speed};
			projectile.coreAbility = ability;
			projectile.damage = damage;
			projectile.remainingHits = remainingHits;
			projectile.lastHitEnemyIndex = -1;
			projectile.empowered = empowered;
			projectile.remainingLifetime = lifetime;
			projectile.active = true;
			SetActorPosition(g_ProjectileActors[index], spawnPosition);
			g_ProjectileActors[index]->SetActive(true);
			return true;
		}
		return false;
	}

	bool SpawnProjectile()
	{
		Vec2 direction = GetAimDirection();
		if (Length(direction) <= 0.0001f || g_PlayerActor == NULL)
		{
			return false;
		}
		g_PlayerFacing = direction;
		Vec2 playerPosition = GetActorPosition(g_PlayerActor);
		Vec2 muzzlePosition = {playerPosition.x + direction.x * 0.78f,
		                       playerPosition.z + direction.z * 0.78f};

		// 3-shot overcharge rhythm + post-dash empowered shot
		int shotStep = g_ShotComboCount;
		bool thirdShot = (shotStep == 2);
		bool dashBoost = g_DashEmpowerTimer > 0.f;
		bool empowered = thirdShot || dashBoost;
		float overchargeBonus =
		    1.f + (g_Overcharge >= 50.f ? 0.18f : 0.f) + (g_OverdriveTimer > 0.f ? 0.35f : 0.f);
		float baseDamage = g_PlayerStats.attackPower * overchargeBonus * (empowered ? 1.42f : 1.f);
		float coreR = 0.32f;
		float coreG = 0.90f;
		float coreB = 0.98f;
		GetAbilityColor(g_SelectedCoreAbility, coreR, coreG, coreB);

		bool fired = false;
		if (g_SelectedCoreAbility == CORE_ABILITY_PIERCE)
		{
			fired = SpawnSingleProjectile(
			    direction, empowered ? 34.f : 30.f, 0.78f, baseDamage * 1.15f, CORE_ABILITY_PIERCE, empowered ? 6 : 4, empowered);
			if (fired)
			{
				Vec2 beamEnd = {muzzlePosition.x + direction.x * (empowered ? 12.f : 9.5f),
				                muzzlePosition.z + direction.z * (empowered ? 12.f : 9.5f)};
				SpawnBeam(muzzlePosition, beamEnd, empowered ? 0.20f : 0.14f, empowered ? 8.5f : 5.5f, 1.f, 0.62f, 0.18f);
				SpawnBurst(muzzlePosition, 22.f, empowered ? 10 : 6, 5.f, 3.6f, 0.20f, 1.f, 0.72f, 0.25f, empowered);
				AddCameraShake(empowered ? 0.17f : 0.11f, 0.11f);
			}
		}
		else if (g_SelectedCoreAbility == CORE_ABILITY_STASIS)
		{
			const float spreads[] = {-0.26f, -0.13f, 0.f, 0.13f, 0.26f};
			int count = empowered ? 5 : 4;
			for (int p = 0; p < count; ++p)
			{
				float angle = empowered ? spreads[p] : (-0.22f + 0.146f * static_cast<float>(p));
				float c = cosf(angle);
				float s = sinf(angle);
				Vec2 pelletDir = {direction.x * c - direction.z * s, direction.x * s + direction.z * c};
				if (SpawnSingleProjectile(
				        pelletDir, 17.5f, 0.68f, baseDamage * 0.42f, CORE_ABILITY_STASIS, empowered ? 2 : 1, empowered))
				{
					fired = true;
				}
			}
			if (fired)
			{
				SpawnBurst(muzzlePosition, 22.f, empowered ? 12 : 7, 4.8f, 3.8f, 0.22f, 0.42f, 0.92f, 1.f, empowered);
				AddCameraShake(empowered ? 0.15f : 0.09f, 0.10f);
			}
		}
		else if (g_SelectedCoreAbility == CORE_ABILITY_SIPHON)
		{
			float jitter = (static_cast<float>(NextRandom() % 100) / 100.f - 0.5f) * 0.08f;
			float c = cosf(jitter);
			float s = sinf(jitter);
			Vec2 rapidDir = {direction.x * c - direction.z * s, direction.x * s + direction.z * c};
			fired = SpawnSingleProjectile(
			    rapidDir, 21.5f, 0.98f, baseDamage * 0.64f, CORE_ABILITY_SIPHON, empowered ? 2 : 1, empowered);
			if (fired)
			{
				if (empowered)
				{
					Vec2 side = {-direction.z * 0.22f, direction.x * 0.22f};
					SpawnSingleProjectile(
					    Normalize({direction.x + side.x, direction.z + side.z}), 21.f, 0.9f, baseDamage * 0.48f, CORE_ABILITY_SIPHON, 1, false);
				}
				SpawnBurst(muzzlePosition, 22.f, 5, 3.8f, 3.2f, 0.16f, 0.36f, 0.98f, 0.56f, empowered);
				AddCameraShake(empowered ? 0.09f : 0.045f, 0.06f);
			}
		}
		else if (g_SelectedCoreAbility == CORE_ABILITY_OVERLOAD)
		{
			fired = SpawnSingleProjectile(
			    direction, empowered ? 16.5f : 14.5f, 1.15f, baseDamage * 1.45f, CORE_ABILITY_OVERLOAD, 1, empowered);
			if (fired)
			{
				SpawnBurst(muzzlePosition, 22.f, empowered ? 14 : 8, 5.8f, 4.6f, 0.26f, 1.f, 0.36f, 0.14f, true);
				AddCameraShake(empowered ? 0.22f : 0.16f, 0.15f);
			}
		}
		else
		{
			fired = SpawnSingleProjectile(direction,
			                              empowered ? 24.f : PROJECTILE_SPEED,
			                              PROJECTILE_LIFETIME,
			                              baseDamage,
			                              CORE_ABILITY_NONE,
			                              empowered ? 2 : 1,
			                              empowered);
			if (fired)
			{
				if (empowered)
				{
					Vec2 beamEnd = {muzzlePosition.x + direction.x * 8.5f, muzzlePosition.z + direction.z * 8.5f};
					SpawnBeam(muzzlePosition, beamEnd, 0.16f, 6.f, 0.36f, 0.92f, 1.f);
				}
				SpawnBurst(muzzlePosition, 22.f, empowered ? 10 : 5, 4.4f, 3.4f, 0.18f, coreR, coreG, coreB, empowered);
				AddCameraShake(empowered ? 0.12f : 0.055f, 0.08f);
			}
		}

		if (fired)
		{
			// Tactical drone fires a synchronized micro-bolt on overcharge or 3rd shot
			if (empowered || g_Overcharge >= 55.f)
			{
				Vec2 side = {-direction.z * 0.14f, direction.x * 0.14f};
				SpawnSingleProjectile(Normalize({direction.x + side.x, direction.z + side.z}),
				                      23.f,
				                      0.82f,
				                      g_PlayerStats.attackPower * 0.42f,
				                      g_SelectedCoreAbility,
				                      1,
				                      false);
			}
			SpawnShellCasing(playerPosition, direction);
			g_PlayerRecoilTimer = empowered ? 0.10f : 0.065f;
			g_PlayerRecoilDir = direction;
			g_ShotComboCount = (g_ShotComboCount + 1) % 3;
			if (dashBoost)
			{
				g_DashEmpowerTimer = 0.f;
				SpawnFloatingText(playerPosition, 92.f, L"대시 강화탄!", FCT_STATUS);
			}
		}
		return fired;
	}

	void TryAttack()
	{
		if (g_AttackCooldown > 0.f || g_DodgeTimer > 0.f)
		{
			return;
		}

		bool wasThird = (g_ShotComboCount == 2) || (g_DashEmpowerTimer > 0.f);
		if (SpawnProjectile())
		{
			CombatSound(wasThird ? L"Assets/Audio/breach.wav" : L"Assets/Audio/shot.wav");
			float cooldown = 0.24f;
			if (g_SelectedCoreAbility == CORE_ABILITY_PIERCE)
			{
				cooldown = 0.40f;
			}
			else if (g_SelectedCoreAbility == CORE_ABILITY_STASIS)
			{
				cooldown = 0.45f;
			}
			else if (g_SelectedCoreAbility == CORE_ABILITY_SIPHON)
			{
				cooldown = 0.15f;
			}
			else if (g_SelectedCoreAbility == CORE_ABILITY_OVERLOAD)
			{
				cooldown = 0.65f;
			}
			if (g_Overcharge >= 50.f)
			{
				cooldown *= 0.84f;
			}
			if (IsModuleEquipped(MOD_OVERDRIVE_CAPACITOR) && g_Overcharge >= 75.f)
			{
				cooldown *= 0.78f;
			}
			g_AttackCooldown = cooldown;
			g_AttackEffectTimer = 0.12f;
			g_PlayerAttackStart = g_WorldTime;
			g_PlayerFacing = GetAimDirection();
			g_CombatFaceTimer = 0.22f;
			g_CrosshairSpread = std::min(1.f, g_CrosshairSpread + (wasThird ? 0.85f : 0.50f));
		}
	}

	void TryMeleeSlash()
	{
		if (g_MeleeCooldown > 0.f || g_DodgeTimer > 0.f || g_PlayerActor == NULL)
		{
			return;
		}
		Vec2 origin = GetActorPosition(g_PlayerActor);
		Vec2 aim = GetAimDirection();
		g_PlayerFacing = aim;
		g_CombatFaceTimer = 0.24f;
		float red = 0.34f;
		float green = 0.92f;
		float blue = 1.f;
		GetAbilityColor(g_SelectedCoreAbility, red, green, blue);

		const float slashRadius = 3.1f;
		int parriedCount = 0;
		// Parry and reflect incoming enemy projectiles back as empowered friendly bolts
		for (size_t i = 0; i < g_EnemyProjectiles.size();)
		{
			EnemyProjectile& bolt = g_EnemyProjectiles[i];
			Vec2 toBolt = {bolt.position.x - origin.x, bolt.position.z - origin.z};
			float dist = Length(toBolt);
			if (dist <= slashRadius + 0.8f)
			{
				Vec2 reflectDir = aim;
				if (bolt.ownerIndex < g_Enemies.size() && g_Enemies[bolt.ownerIndex].alive)
				{
					Vec2 ownerPos = GetActorPosition(g_EnemyActors[bolt.ownerIndex]);
					reflectDir = Normalize({ownerPos.x - origin.x, ownerPos.z - origin.z});
				}
				SpawnSingleProjectile(
				    reflectDir, 28.f, 1.1f, g_PlayerStats.attackPower * 2.4f, CORE_ABILITY_PIERCE, 3, true);
				SpawnBeam(origin, {origin.x + reflectDir.x * 8.f, origin.z + reflectDir.z * 8.f}, 0.18f, 7.f, 1.f, 0.86f, 0.28f);
				SpawnBurst(bolt.position, 22.f, 14, 6.5f, 5.f, 0.36f, 1.f, 0.88f, 0.32f, true);
				g_EnemyProjectiles.erase(g_EnemyProjectiles.begin() + static_cast<std::ptrdiff_t>(i));
				++parriedCount;
				continue;
			}
			++i;
		}

		// Hit nearby enemies in wide forward arc
		int hitCount = 0;
		for (size_t i = 0; i < g_Enemies.size() && i < g_EnemyActors.size(); ++i)
		{
			if (!g_Enemies[i].alive)
			{
				continue;
			}
			Vec2 enemyPos = GetActorPosition(g_EnemyActors[i]);
			Vec2 toEnemy = {enemyPos.x - origin.x, enemyPos.z - origin.z};
			float dist = Length(toEnemy);
			if (dist > slashRadius + g_Enemies[i].scale * 0.55f)
			{
				continue;
			}
			Vec2 dir = dist > 0.001f ? Normalize(toEnemy) : aim;
			float dot = dir.x * aim.x + dir.z * aim.z;
			if (dist > 1.35f && dot < 0.05f)
			{
				continue;
			}
			if (g_Enemies[i].archetype != ENEMY_ALPHA)
			{
				g_Enemies[i].pushDirection = dir;
				g_Enemies[i].pushTime = 0.18f;
			}
			DamageEnemy(i, g_PlayerStats.attackPower * 1.48f, g_SelectedCoreAbility);
			++hitCount;
		}

		SpawnSlashArc(origin, aim, slashRadius, 0.22f, parriedCount > 0 ? 1.f : red, parriedCount > 0 ? 0.84f : green, parriedCount > 0 ? 0.28f : blue, parriedCount > 0);
		SpawnBurst({origin.x + aim.x * 1.4f, origin.z + aim.z * 1.4f}, 20.f, 10, 5.5f, 4.2f, 0.26f, red, green, blue, false);
		g_PlayerRecoilTimer = 0.08f;
		g_PlayerRecoilDir = {-aim.x, -aim.z};
		g_PlayerAttackStart = g_WorldTime;
		g_MeleeCooldown = parriedCount > 0 ? 0.24f : 0.46f;
		if (parriedCount > 0)
		{
			g_TotalParries += parriedCount;
			RegisterComboHit(24.f);
			SpawnFloatingText(origin, 102.f, L"패링 반사!", FCT_STATUS);
			if (IsModuleEquipped(MOD_PARRY_OVERCLOCK))
			{
				g_DodgeCooldown = 0.f;
				g_PlayerStats.health = std::min(g_PlayerStats.maxHealth, g_PlayerStats.health + 15.f);
				g_Overcharge = std::min(100.f, g_Overcharge + 35.f);
				g_HealFlashTimer = 0.36f;
				SpawnFloatingText(origin, 122.f, L"반사 증폭! +15 HP", FCT_HEAL);
			}
			AddCameraShake(0.24f, 0.18f);
			TriggerHitStop(0.045f);
			CombatSound(L"Assets/Audio/breach.wav");
			SetMessage(L"적의 포탄을 에너지 블레이드로 되받아쳤습니다!", 2.2f);
		}
		else
		{
			AddCameraShake(hitCount > 0 ? 0.15f : 0.07f, 0.10f);
			CombatSound(L"Assets/Audio/skill.wav");
		}
	}

	void UpdateProjectiles(float deltaTime)
	{
		for (size_t projectileIndex = 0;
		     projectileIndex < g_Projectiles.size() && projectileIndex < g_ProjectileActors.size();
		     ++projectileIndex)
		{
			Projectile& projectile = g_Projectiles[projectileIndex];

			if (!projectile.active)
			{
				continue;
			}

			Actor* projectileActor = g_ProjectileActors[projectileIndex];
			Vec2 currentPosition = GetActorPosition(projectileActor);
			float movementTime = std::min(deltaTime, projectile.remainingLifetime);
			Vec2 nextPosition = {currentPosition.x + projectile.velocity.x * movementTime,
			                     currentPosition.z + projectile.velocity.z * movementTime};
			projectile.remainingLifetime -= movementTime;
			size_t hitEnemyIndex = g_Enemies.size();
			float closestHitFraction = 2.f;

			for (size_t enemyIndex = 0; enemyIndex < g_Enemies.size() && enemyIndex < g_EnemyActors.size();
			     ++enemyIndex)
			{
				const Enemy& enemy = g_Enemies[enemyIndex];

				if (!enemy.alive || static_cast<int>(enemyIndex) == projectile.lastHitEnemyIndex)
				{
					continue;
				}

				Vec2 enemyPosition = GetActorPosition(g_EnemyActors[enemyIndex]);
				float collisionRadius = PROJECTILE_HIT_RADIUS + enemy.scale * 0.62f;
				float hitFraction = 0.f;

				if (!FindSegmentCircleHitFraction(
				        currentPosition, nextPosition, enemyPosition, collisionRadius, &hitFraction))
				{
					continue;
				}

				if (hitFraction < closestHitFraction)
				{
					closestHitFraction = hitFraction;
					hitEnemyIndex = enemyIndex;
				}
			}

			if (hitEnemyIndex < g_Enemies.size())
			{
				Vec2 hitPosition = {
				    currentPosition.x + (nextPosition.x - currentPosition.x) * closestHitFraction,
				    currentPosition.z + (nextPosition.z - currentPosition.z) * closestHitFraction};
				SetActorPosition(projectileActor, hitPosition);
				Vec2 impactDir = Normalize(projectile.velocity);
				if (g_Enemies[hitEnemyIndex].archetype != ENEMY_ALPHA &&
				    g_Enemies[hitEnemyIndex].pushTime <= 0.f)
				{
					g_Enemies[hitEnemyIndex].pushDirection = impactDir;
					g_Enemies[hitEnemyIndex].pushTime =
					    projectile.coreAbility == CORE_ABILITY_OVERLOAD ? 0.14f : 0.045f;
				}
				DamageEnemy(hitEnemyIndex, projectile.damage, projectile.coreAbility);

				if (projectile.empowered && projectile.coreAbility != CORE_ABILITY_OVERLOAD)
				{
					float er = 0.34f;
					float eg = 0.90f;
					float eb = 1.f;
					GetAbilityColor(projectile.coreAbility, er, eg, eb);
					SpawnBurst(hitPosition, 20.f, 12, 6.2f, 5.f, 0.36f, er, eg, eb, true);
					SpawnScorch(hitPosition, 0.85f, 3.2f, er, eg, eb, false);
				}

				if (projectile.empowered && IsModuleEquipped(MOD_CHAIN_ARC))
				{
					int arcs = 0;
					for (size_t e = 0; e < g_Enemies.size() && e < g_EnemyActors.size() && arcs < 2; ++e)
					{
						if (e == hitEnemyIndex || !g_Enemies[e].alive || g_Enemies[e].peaceful)
						{
							continue;
						}
						Vec2 otherPos = GetActorPosition(g_EnemyActors[e]);
						if (Distance(hitPosition, otherPos) <= 6.5f)
						{
							SpawnBeam(hitPosition, otherPos, 0.22f, 5.5f, 0.42f, 0.92f, 1.f);
							SpawnBurst(otherPos, 24.f, 8, 5.f, 4.2f, 0.26f, 0.44f, 0.94f, 1.f, true);
							DamageEnemy(e, projectile.damage * 0.65f, projectile.coreAbility);
							++arcs;
						}
					}
					if (arcs > 0)
					{
						SpawnFloatingText(hitPosition, 112.f, L"연쇄 아크!", FCT_STATUS);
					}
				}

				if (projectile.coreAbility == CORE_ABILITY_OVERLOAD)
				{
					SpawnBurst(hitPosition, 20.f, 22, 7.6f, 6.6f, 0.48f, 1.f, 0.34f, 0.12f, true);
					SpawnScorch(hitPosition, 1.85f, 5.5f, 1.f, 0.36f, 0.12f, true);
					AddCameraShake(0.24f, 0.20f);
					for (size_t splashIndex = 0; splashIndex < g_Enemies.size(); ++splashIndex)
					{
						if (splashIndex == hitEnemyIndex || !g_Enemies[splashIndex].alive)
						{
							continue;
						}

						Vec2 splashPosition = GetActorPosition(g_EnemyActors[splashIndex]);
						if (Distance(hitPosition, splashPosition) <= 3.2f)
						{
							g_Enemies[splashIndex].pushDirection = Normalize(
							    {splashPosition.x - hitPosition.x, splashPosition.z - hitPosition.z});
							g_Enemies[splashIndex].pushTime = 0.16f;
							DamageEnemy(splashIndex, projectile.damage * 0.60f, CORE_ABILITY_NONE);
						}
					}
				}

				--projectile.remainingHits;
				if (projectile.remainingHits > 0)
				{
					Vec2 direction = Normalize(projectile.velocity);
					projectile.lastHitEnemyIndex = static_cast<int>(hitEnemyIndex);
					SetActorPosition(
					    projectileActor,
					    {hitPosition.x + direction.x * 0.2f, hitPosition.z + direction.z * 0.2f});
				}
				else
				{
					DeactivateProjectile(projectileIndex);
				}
				continue;
			}

			bool outsideWorld = fabsf(nextPosition.x) > WORLD_HALF_EXTENT + 1.f ||
			                    fabsf(nextPosition.z) > WORLD_HALF_EXTENT + 1.f;

			if (projectile.remainingLifetime <= 0.f || outsideWorld)
			{
				DeactivateProjectile(projectileIndex);
				continue;
			}

			SetActorPosition(projectileActor, nextPosition);
		}
	}

	void Transmission(const std::wstring& speaker, const std::wstring& line)
	{
		g_Talk = {};
		g_Talk.open = true;
		g_Talk.portrait = -1;
		g_Talk.speaker = speaker;
		g_Talk.role = L"비상 통신";
		g_Talk.line = line;
		g_AttackRequested = false;
		g_DodgeRequested = false;
		g_KeyDown[' '] = false;
	}

	void RouteSignal(bool rescue)
	{
		if (g_Signal != Signal::Module)
		{
			return;
		}
		g_Signal = rescue ? Signal::Rescue : Signal::Beacon;
		g_Receiver->SetActive(rescue);
		if (!rescue)
		{
			auto& patient = g_World.npcs[Patient()];
			auto truck = Site("truck");
			patient.position = {truck.x + 1.f, truck.z};
			patient.traveling = false;
			patient.path.clear();
			patient.waypoint = 0;
			SetActorPosition(g_NpcActors[Patient()], {patient.position.x, patient.position.z});
		}
		Vec2 p = GetActorPosition(g_ExchangeActor);
		g_World.RecordEvent(rescue ? "rescue_transmitted" : "beacon_restored",
		                    rescue ? "새벽 초소로 피난선 신호를 전송했습니다."
		                           : "나루터 구호등에 다시 불이 켜졌습니다.",
		                    WorldPoint(p.x, p.z),
		                    g_WorldTime);
		Transmission(
		    L"전력 분배기",
		    rescue ? L"새벽 초소에서 응답이 왔다. 그곳의 수신기에 피난선의 마지막 녹음이 남아 있다."
		           : L"구호등 점등. 의무 장치가 가동됩니다. 다쳤을 때 이곳에 돌아오면 치료받을 수 있습니다.");
	}

	bool SendWalker(size_t index, Vec2 destination)
	{
		auto& npc = g_World.npcs[index];
		auto path = g_World.FindPath(npc.position, {destination.x, destination.z});
		if (path.empty())
		{
			return false;
		}
		npc.path = path;
		npc.waypoint = 0;
		npc.traveling = true;
		return true;
	}

	void RecoverManifest(bool cabin)
	{
		if (g_Signal != Signal::Rescue)
		{
			return;
		}
		g_Signal = Signal::Archived;
		g_Trip.cabin = cabin;
		auto p = GetActorPosition(g_Receiver);
		g_World.RecordEvent(
		    "manifest_recovered", "새벽 초소에서 피난민 명부를 복원했습니다.", {p.x, p.z}, g_WorldTime);
		g_Trip.manifest = g_World.events.back().id;
		size_t runner = g_World.npcs.size();
		float nearest = 1e9f;
		for (size_t i = 1; i < g_World.npcs.size(); ++i)
		{
			const auto& npc = g_World.npcs[i];
			if (!npc.memories.count(g_Trip.manifest))
			{
				continue;
			}
			float d = WorldDistance(npc.position, {p.x, p.z});
			if (d < nearest)
			{
				nearest = d;
				runner = i;
			}
		}
		if (runner < g_World.npcs.size())
		{
			SendWalker(runner, GetActorPosition(g_NpcActors[0]));
		}
		GainExperience(45);
		Transmission(L"피난민 명부",
		             cabin ? L"객실 녹음 · ‘08번 좌석, 한이솔. 살아 있으면 나루터에서 만나요.’ 명부가 "
		                     L"복구됐다. 경험치 +45"
		                   : L"함교 답신 · ‘철수 명령을 취소한다. 열일곱 호를 기다려라.’ 최고 지휘권자의 "
		                     L"목소리는 당신의 것이다. 경험치 +45");
		SaveJourney();
	}

	bool ExploreSite(Vec2 p)
	{
		for (const auto& site : g_World.episodeSites)
		{
			if (Distance(p, Site(site.first.c_str())) > 2.4f)
			{
				continue;
			}
			const auto& id = site.first;
			if (id == "tag")
			{
				g_Trip.tag = true;
				Transmission(L"금속 이름표",
				             g_Trip.manifest ? L"좌석 08 · 한이솔. 명부와 같은 이름이다."
				                             : L"열일곱 호 / 좌석 08. 울타리에 묶인 이름표를 수첩에 옮겼다.");
			}
			else if (id == "antenna")
			{
				Transmission(L"회전 안테나",
				             g_Trip.decoded ? L"돌아오지 말라는 명령을 어겨 줘서 고마워요, 지휘관."
				                            : L"…고마워요, 지휘관. 수신 각도는 맞는다. 너무 빨리 지나간다.");
			}
			else if (id == "fork" || id == "platform")
			{
				Transmission(
				    L"갈림길 표지",
				    L"황색 유도선은 수송로, 푸른 섬광은 호숫가 정비로. 두 길 모두 새벽 초소로 이어진다.");
			}
			else if (id == "truck")
			{
				g_Trip.bag = true;
				if (g_Signal == Signal::Beacon && !g_Trip.arrived)
				{
					g_Trip.found = true;
					Transmission(L"부상당한 운반원",
					             L"내 가방을 찾았군요. 수송로 정비문을 열거나 정비로 호출기를 켜 주세요. "
					             L"나루터까지 갈 수 있어요.");
				}
				else
				{
					Transmission(L"배달 가방",
					             L"가방의 임자는 나루터 운반원이다. 손잡이에 구급 표지가 달려 있다.");
				}
			}
			else
			{
				if (id == "gate")
				{
					g_Trip.gate = true;
				}
				if (g_Trip.found && !g_Trip.walking && !g_Trip.arrived)
				{
					auto& patient = g_World.npcs[Patient()];
					Vec2 via = Site(id.c_str()), clinic = GetActorPosition(g_ExchangeActor);
					auto first = g_World.FindPath(patient.position, {via.x, via.z});
					auto last = g_World.FindPath({via.x, via.z}, {clinic.x, clinic.z});
					if (!first.empty() && !last.empty())
					{
						first.insert(first.end(), last.begin(), last.end());
						patient.path = std::move(first);
						patient.waypoint = 0;
						patient.traveling = g_Trip.walking = true;
					}
				}
				Transmission(
				    id == "gate" ? L"수송로 정비문" : L"정비로 호출기",
				    g_Trip.walking ? L"귀환로 확보. 부상자가 나루터 의무 장치로 이동한다. 먼저 돌아가도 된다."
				    : id == "gate" ? L"빗장을 풀었다. 정비문을 통과할 수 있다."
				                   : L"정비공이 응답했다. 부상자를 발견하면 여기서 지원을 요청하자.");
			}
			SaveJourney();
			return true;
		}
		return false;
	}

	void InteractWithWorld()
	{
		Vec2 playerPosition = GetActorPosition(g_PlayerActor);

		for (size_t index = 0; index < g_LootDrops.size(); ++index)
		{
			LootDrop& loot = g_LootDrops[index];

			Vec2 lootPosition =
			    index < g_LootActors.size() ? GetActorPosition(g_LootActors[index]) : loot.spawnPosition;

			if (!loot.active || Distance(playerPosition, lootPosition) > INTERACTION_DISTANCE)
			{
				continue;
			}

			loot.active = false;

			if (index < g_LootActors.size())
			{
				g_LootActors[index]->SetActive(false);
			}

			if (loot.type == LOOT_CORE)
			{
				++g_CombatCoreCount;
				bool newlyUnlocked = !g_UnlockedCoreAbilities[loot.coreAbility];
				g_UnlockedCoreAbilities[loot.coreAbility] = true;
				g_SelectedCoreAbility = loot.coreAbility;
				float cr = 0.34f, cg = 0.90f, cb = 1.f;
				GetAbilityColor(loot.coreAbility, cr, cg, cb);

				if (newlyUnlocked)
				{
					const wchar_t* coreUsage =
					    loot.coreAbility == CORE_ABILITY_PIERCE
					        ? L"사용처: [1] 레일건 장착 · [F] 오비탈 레일 초대형 광선"
					    : loot.coreAbility == CORE_ABILITY_STASIS
					        ? L"사용처: [2] 크라이오 산탄 장착 · [F] 빙결 돔 & 안테나 복원"
					    : loot.coreAbility == CORE_ABILITY_SIPHON
					        ? L"사용처: [3] 플라즈마 연사 장착 · [F] 연쇄 번개 흡수"
					        : L"사용처: [4] 폭발 유탄 장착 · [F] 슈퍼노바 충격파";
					PushLootToast(std::wstring(L"[전투 코어 해금] ") + GetCoreAbilityName(loot.coreAbility),
					              coreUsage,
					              static_cast<int>(loot.coreAbility),
					              cr,
					              cg,
					              cb);
					SetMessage(std::wstring(GetCoreAbilityName(loot.coreAbility)) + L" 획득 · F " +
					               SKILL_NAMES[loot.coreAbility],
					           6.f);
				}
				else
				{
					AddItem(ITEM_ENERGY_CELL, 1, !g_ResourceSmokeTest);
					SetMessage(std::wstring(GetCoreAbilityName(loot.coreAbility)) +
					               L" 잔류 에너지를 전술 에너지 셀로 회수했습니다.",
					           3.f);
				}
			}
			else
			{
				AddItem(ITEM_NANO_MEDKIT, 1, !g_ResourceSmokeTest);
				g_PlayerStats.health = std::min(g_PlayerStats.maxHealth, g_PlayerStats.health + 20.f);
				g_PlayerDisplayHealth = g_PlayerStats.health;
				SetMessage(L"의료 나노킷을 인벤토리에 보관하고 응급 처치를 했습니다. ([H] 즉시 사용)", 3.f);
			}

			return;
		}

		if (g_Quest == QUEST_COLLECT_CORES)
		{
			for (int i = 0; i < 3; ++i)
			{
				Vec2 corePosition = GetActorPosition(g_QuestCoreActors[i]);

				if (!g_CoreCollected[i] && Distance(playerPosition, corePosition) <= INTERACTION_DISTANCE)
				{
					g_CoreCollected[i] = true;
					g_QuestCoreActors[i]->SetActive(false);
					++g_CoreCount;
					PushLootToast(L"[퀘스트 재료] 잔류 코어 (" + std::to_wstring(g_CoreCount) + L"/3)",
					              L"사용처: 잿빛 나루터 교환 장치에서 호수 정화기로 등가교환",
					              0,
					              0.98f,
					              0.76f,
					              0.28f);
					if (g_CoreCount == 3)
					{
						g_Quest = QUEST_EXCHANGE_CORES;
						SetMessage(L"세 개의 기억을 회수했습니다. 교환 장치로 돌아가십시오.", 5.f);
					}
					else
					{
						SetMessage(L"잔류 코어를 회수했습니다.");
					}
					return;
				}
			}
		}

		if (g_Quest == QUEST_CLEANSE_LAKE &&
		    Distance(playerPosition, GetActorPosition(g_PurifierActor)) <= INTERACTION_DISTANCE)
		{
			g_Quest = QUEST_RETURN_TO_ARCHIVIST;
			g_World.RecordEvent("lake_purified",
			                    "잿빛 나루터의 호수가 회복되었습니다.",
			                    WorldPoint(playerPosition.x, playerPosition.z),
			                    g_WorldTime);
			SetMessage(L"붉은 신호가 사라집니다. 호수가 다시 숨쉬기 시작합니다.", 6.f);
			return;
		}

		if (TryInteractExplorationObjects(playerPosition))
		{
			return;
		}
		if (g_Signal == Signal::Heard &&
		    Distance(playerPosition, GetActorPosition(g_PurifierActor)) <= INTERACTION_DISTANCE)
		{
			g_Signal = Signal::Module;
			Transmission(L"피난선 열일곱 호",
			             L"…아이들 이름부터 읽겠다. 받아 적을 사람이 있는가? 녹음이 끊긴다. 단말에서 예비 "
			             L"전력 모듈을 회수했다. 나루터 분배기로 가져가자.");
			return;
		}
		if (g_Signal == Signal::Rescue &&
		    Distance(playerPosition, GetActorPosition(g_Receiver)) <= INTERACTION_DISTANCE)
		{
			Transmission(L"열일곱 호 수신기",
			             L"함교에서는 철수 명령이, 객실에서는 승객의 목소리가 들린다. 어느 쪽에 응답할까?");
			g_Talk.question = L"함교의 호출부호 복구";
			g_Choice = 1;
			return;
		}
		if (Distance(playerPosition, GetActorPosition(g_ExchangeActor)) <= INTERACTION_DISTANCE &&
		    !(g_Trip.arrived && !g_Trip.thanked &&
		      Distance(playerPosition, GetActorPosition(g_NpcActors[Patient()])) <= INTERACTION_DISTANCE))
		{
			if (g_Quest == QUEST_EXCHANGE_CORES)
			{
				g_CoreCount = 0;
				g_Quest = QUEST_CLEANSE_LAKE;
				SetMessage(
				    L"교환자: 코어의 기억을 정화 장치로 재구성했습니다. 이전 소유자의 기록을 전송합니다.",
				    6.f);
			}
			else
			{
				if (g_Signal == Signal::Module)
				{
					Transmission(L"전력 분배기",
					             L"예비 모듈은 하나입니다. 나루터 구호등과 의무 장치를 계속 켜거나, 마지막 "
					             L"전력으로 피난선의 신호를 새벽 초소에 전송할 수 있습니다.");
					g_Talk.routing = true;
					g_Talk.question = L"나루터 구호등과 의무 장치 복구";
					return;
				}
				if (g_Signal == Signal::Beacon)
				{
					g_PlayerStats.health = g_PlayerStats.maxHealth;
					SetMessage(L"구호등 아래에서 치료를 마쳤습니다.", 3.f);
					return;
				}
				SetMessage(L"교환 장치: 모든 복원에는 같은 무게의 기억이 필요합니다.", 5.f);
			}
			return;
		}
		if (g_Signal == Signal::Archived &&
		    Distance(playerPosition, GetActorPosition(g_Receiver)) <= INTERACTION_DISTANCE)
		{
			Transmission(L"피난민 명부",
			             g_Trip.tag ? L"좌석 08 한이솔. 울타리에서 발견한 이름표와 일치한다."
			                        : L"열일곱 호 / 객실 명부 · 좌석 08 한이솔.");
			return;
		}
		if (g_Trip.arrived &&
		    Distance(playerPosition, GetActorPosition(g_NpcActors[Patient()])) <= INTERACTION_DISTANCE &&
		    g_Signal == Signal::Beacon && !g_Trip.thanked)
		{
			g_Trip.thanked = true;
			Transmission(Utf8ToWide(g_World.npcs[Patient()].name),
			             g_Trip.bag ? L"붕대를 감던 운반원이 고개를 든다. ‘내 가방까지 찾아 주셨네요. 오늘 "
			                          L"편지는 내가 꼭 전할게요.’"
			                        : L"‘불빛이 보일 때야 살았구나 싶었어요.’");
			return;
		}
		if (ExploreSite(playerPosition))
		{
			return;
		}
		// Settlement Grace / Reclamation terminals (towns 1..4)
		for (int townIdx = 1; townIdx < 5 && townIdx < static_cast<int>(g_World.towns.size()); ++townIdx)
		{
			if (g_GraceActors[townIdx] == NULL)
			{
				continue;
			}
			Vec2 gracePos = GetActorPosition(g_GraceActors[townIdx]);
			if (Distance(playerPosition, gracePos) > 2.4f)
			{
				continue;
			}
			std::wstring townName = Utf8ToWide(g_World.towns[townIdx].name);
			if (!g_TownReclaimed[townIdx])
			{
				if (townIdx == 4 && !g_FinalBossDefeated)
				{
					SetMessage(L"별빛 성소 앞의 최종 보스 ‘중앙 감시자 Ω-00’를 먼저 격파해야 점화할 수 있습니다.", 4.f);
					return;
				}
				int remainingHostiles = 0;
				for (size_t e = 0; e < g_Enemies.size() && e < g_EnemyActors.size(); ++e)
				{
					if (!g_Enemies[e].alive || g_Enemies[e].peaceful)
					{
						continue;
					}
					if (Distance(gracePos, GetActorPosition(g_EnemyActors[e])) <= 28.f)
					{
						++remainingHostiles;
					}
				}
				if (remainingHostiles > 0)
				{
					SetMessage(townName + L" 주변의 점령 병기 " + std::to_wstring(remainingHostiles) +
					               L"체를 먼저 제압하세요!",
					           4.f);
					return;
				}
				g_TownReclaimed[townIdx] = true;
				g_ActiveRespawnTown = townIdx;
				g_TacticalMap.RevealArea({gracePos.x, gracePos.z}, 38.f);
				if (townIdx == 1)
				{
					g_DawnOutpostDiscovered = true;
				}
				g_PlayerStats.health = g_PlayerStats.maxHealth;
				g_PlayerDisplayHealth = g_PlayerStats.maxHealth;
				SpawnBurst(gracePos, 24.f, 36, 9.5f, 7.6f, 0.65f, 0.98f, 0.78f, 0.28f, true);
				SpawnBurst(gracePos, 20.f, 20, 6.5f, 5.5f, 0.55f, 0.32f, 0.94f, 1.f, true);
				SpawnMagneticOrbs(gracePos, 14, 6, 0.98f, 0.80f, 0.30f);
				AddCameraShake(0.32f, 0.28f);
				CombatSound(L"Assets/Audio/breach.wav");
				SpawnFloatingText(gracePos, 126.f, L"거점 개척 완료!", FCT_STATUS);
				GainExperience(90);
				AddItem(ITEM_ALLOY_SCRAP, 3, !g_ResourceSmokeTest);
				AddItem(ITEM_ENERGY_CELL, 2, !g_ResourceSmokeTest);
				AddItem(ITEM_OVERCHARGE_CAP, 1, !g_ResourceSmokeTest);
				g_World.RecordEvent("settlement_reclaimed",
				                    g_World.towns[townIdx].name + "의 전력이 복구되어 거점이 개척되었습니다.",
				                    {gracePos.x, gracePos.z},
				                    g_WorldTime);
				if (townIdx == 4)
				{
					g_SanctumEndingReached = true;
					g_EndingChoiceOpen = true;
					g_EndingChoiceSelected = 0;
					SetMessage(L"별빛 성소가 점화되었습니다! 성간문 앞에서 최종 등가교환 결말을 선택하세요.", 6.f);
				}
				else
				{
					SetMessage(townName + L" 전력 점화 완료! 부활·빠른 이동 거점으로 등록되고 생존자들이 정착했습니다.", 6.f);
				}
				return;
			}
			else
			{
				if (townIdx == 4 && g_FinalBossDefeated && g_ChosenEnding == 0)
				{
					g_EndingChoiceOpen = true;
					g_EndingChoiceSelected = 0;
					return;
				}
				g_ActiveRespawnTown = townIdx;
				g_PlayerStats.health = g_PlayerStats.maxHealth;
				g_PlayerDisplayHealth = g_PlayerStats.maxHealth;
				bool refilledKit = false;
				if (g_Inventory[ITEM_NANO_MEDKIT] < 2)
				{
					g_Inventory[ITEM_NANO_MEDKIT] = 2;
					refilledKit = true;
				}
				SpawnBurst(gracePos, 20.f, 16, 5.f, 4.5f, 0.36f, 0.98f, 0.82f, 0.34f, true);
				CombatSound(L"Assets/Audio/skill.wav");
				SpawnFloatingText(playerPosition,
				                  96.f,
				                  refilledKit ? L"체력 회복 · 나노킷 보충!" : L"체력 완전 회복!",
				                  FCT_HEAL);
				SetMessage(townName + L" 봉화 휴식 완료 · [X] 지휘관 등가교환 · [I] 제작/강화", 4.5f);
				SaveJourney();
				return;
			}
		}
		size_t closest = g_World.npcs.size();
		float nearest = INTERACTION_DISTANCE;
		for (size_t i = 0; i < g_World.npcs.size(); ++i)
		{
			int homeIdx = g_World.TownIndex(g_World.npcs[i].home);
			if (homeIdx >= 1 && homeIdx < 5 && !g_TownReclaimed[homeIdx] && !g_World.npcs[i].traveling)
			{
				continue;
			}
			float distance = Distance(playerPosition, GetActorPosition(g_NpcActors[i]));
			if (distance <= nearest)
			{
				nearest = distance;
				closest = i;
			}
		}
		if (closest < g_World.npcs.size())
		{
			const auto& npc = g_World.npcs[closest];
			g_Talk = {};
			g_Talk.open = true;
			g_Talk.portrait = 4 + static_cast<int>(closest % 4);
			g_Talk.speaker = Utf8ToWide(npc.name);
			g_Talk.role = Utf8ToWide(npc.role);
			g_Talk.question = L"최근에 무슨 일이 있었나요?";
			g_Talk.answer = npc.memories.empty()
			                    ? L"아직 직접 들은 소식은 없어요. 다음 운반원이 올 때를 기다리는 중이에요."
			                    : Utf8ToWide(g_World.events.at(*npc.memories.rbegin() - 1).description);
			g_Talk.line =
			    npc.courier
			        ? L"다음 마을까지 편지를 운반해요. 길이 끊겨도 사람들 사이의 소식까지 끊길 순 없잖아요."
			        : L"밤이면 호숫가에서 오래된 무전 소리가 들려요. 전쟁이 끝난 뒤에도 누군가는 계속 듣고 "
			          L"있었나 봐요.";
			if (closest == 0 && g_Quest == QUEST_MEET_ARCHIVIST)
			{
				g_Quest = QUEST_COLLECT_CORES;
				g_Talk.line = L"수송선에서 당신을 끌어냈을 때도 그 무전이 울렸어요. 먼저 숲의 잔류 코어 세 "
				              L"개로 호수 정화기를 살려 주세요.";
				g_Talk.question = L"코어엔 무엇이 들어 있죠?";
				g_Talk.answer =
				    L"죽은 기계가 마지막으로 기억한 순간이요. 교환자는 그 기억을 읽고 부품을 다시 만들어요.";
			}
			else if (closest == 0 && g_Quest == QUEST_RETURN_TO_ARCHIVIST)
			{
				g_Quest = QUEST_COMPLETE;
				g_Signal = Signal::Heard;
				g_Talk.line = L"물이 맑아지자 무전 하나가 잡혔어요. ‘열일곱 호, 아직 수신 중.’ 호숫가 "
				              L"정화기에서 E로 응답해 주세요.";
				g_Talk.question = L"수호기의 신호인가요?";
				g_Talk.answer = L"다른 주파수예요. 수호기는 당신의 옛 식별번호에 반응했어요. T로 그쪽을 먼저 "
				                L"추적해도 돼요.";
			}
			if (closest == 0 && g_Trip.manifest)
			{
				if (npc.memories.count(g_Trip.manifest))
				{
					g_Talk.line =
					    L"한서윤이 수신기를 내려놓는다. ‘열일곱 번째 이름, 한 번만 더 읽어 주세요.’";
					g_Trip.told = true;
				}
				else
				{
					g_Talk.line = L"초소의 소식은 아직인가요? 오늘도 이름을 기다리는 가족들이 있어요.";
					g_Talk.question = L"복원한 피난민 명부를 건넨다";
					g_Choice = 2;
				}
			}
			if (closest == Patient() && g_Trip.arrived)
			{
				g_Talk.line = g_Trip.bag ? L"이 손잡이… 내 가방이군요. 덕분에 오늘도 편지를 배달할 수 있어요."
				                         : L"구호등이 보일 때야 살았다는 생각이 들었어요.";
				g_Trip.thanked = true;
			}
			if (closest != 0 && npc.role == "정비사")
			{
				g_Talk.line = L"합금 파편과 에너지 셀을 모아 오시면 무기 출력, 외골격 장갑, 코어 냉각기를 바로 "
				              L"개조해 드립니다.";
				g_Talk.question = L"제작 · 장비 강화 창 열기 ([1])";
				g_Choice = 3;
			}
			else if (closest != 0 && npc.role == "의료인")
			{
				g_PlayerStats.health = g_PlayerStats.maxHealth;
				g_PlayerDisplayHealth = g_PlayerStats.maxHealth;
				if (g_Inventory[ITEM_NANO_MEDKIT] == 0)
				{
					AddItem(ITEM_NANO_MEDKIT, 1, !g_ResourceSmokeTest);
				}
				g_Talk.line = L"손상된 장갑과 조직을 응급 봉합했습니다. 체력을 모두 회복해 두었으니 조심히 "
				              L"다녀오세요.";
			}
			g_World.TellNpc(closest, g_Trip.manifest);
			g_AttackRequested = false;
			g_DodgeRequested = false;
			g_KeyDown[' '] = false;
			return;
		}
		SetMessage(L"주변에서 반응하는 대상이 없습니다.", 2.f);
	}

	void TryInteract()
	{
		InteractWithWorld();
		SaveJourney();
	}

	void MoveEnemy(size_t enemyIndex, Vec2 direction, float speed, float deltaTime)
	{
		if (enemyIndex >= g_EnemyActors.size())
		{
			return;
		}

		Vec2 position = GetActorPosition(g_EnemyActors[enemyIndex]);
		g_Enemies[enemyIndex].yaw = atan2f(direction.x, direction.z);
		g_Enemies[enemyIndex].moving = true;
		Vec2 nextX = {position.x + direction.x * speed * deltaTime, position.z};
		if (IsGroundPositionWalkable(nextX) && !IsInsideProtectedArea(nextX))
		{
			position = nextX;
		}

		Vec2 nextZ = {position.x, position.z + direction.z * speed * deltaTime};
		if (IsGroundPositionWalkable(nextZ) && !IsInsideProtectedArea(nextZ))
		{
			position = nextZ;
		}

		SetActorPosition(g_EnemyActors[enemyIndex], position);
	}

	float GetEnemyAttackWindup(EnemyArchetype archetype)
	{
		switch (archetype)
		{
		case ENEMY_STALKER:
			return 0.38f;
		case ENEMY_SPITTER:
			return 0.72f;
		case ENEMY_BULWARK:
			return 0.82f;
		case ENEMY_ALPHA:
			return 0.94f;
		}

		return 0.5f;
	}

	float GetEnemyRecoveryTime(EnemyArchetype archetype)
	{
		switch (archetype)
		{
		case ENEMY_STALKER:
			return 0.65f;
		case ENEMY_SPITTER:
			return 1.05f;
		case ENEMY_BULWARK:
			return 1.25f;
		case ENEMY_ALPHA:
			return 1.1f;
		}

		return 0.8f;
	}

	void BeginEnemyAttack(Enemy* enemy, Vec2 playerPosition)
	{
		enemy->attackState = ENEMY_ATTACK_WINDUP;
		enemy->attackStateTimer = GetEnemyAttackWindup(enemy->archetype);
		enemy->attackTarget = playerPosition;
	}

	void ResolveEnemyAttack(size_t enemyIndex, Enemy* enemy, Vec2 playerPosition)
	{
		Vec2 enemyPosition = GetActorPosition(g_EnemyActors[enemyIndex]);
		float tierDamageScale = (1.f + static_cast<float>(enemy->level - 1) * 0.16f) * (enemy->elite ? 1.30f : 1.f);

		switch (enemy->archetype)
		{
		case ENEMY_STALKER:
		{
			Vec2 dashDir = Normalize({enemy->attackTarget.x - enemyPosition.x, enemy->attackTarget.z - enemyPosition.z});
			if (Length(dashDir) > 0.01f)
			{
				enemy->dashDirection = dashDir;
				enemy->dashTime = enemy->hound ? 0.24f : 0.18f;
			}
			SpawnBurst(enemyPosition, 16.f, 7, 4.5f, 3.8f, 0.24f, 1.f, 0.42f, 0.18f, false);
			if (Distance(enemyPosition, playerPosition) <= 1.85f ||
			    Distance(enemy->attackTarget, playerPosition) <= 1.25f)
			{
				DamagePlayer((enemy->hound ? 11.f : 9.f) * tierDamageScale,
				             enemy->hound ? L"기계 사냥개의 고속 돌진에 베였습니다."
				                          : L"추적형 정찰기의 돌진 베기에 맞았습니다.");
			}
			break;
		}

		case ENEMY_SPITTER:
		{
			// Start 3-round plasma burst (player can dodge or blade-parry)
			Vec2 shotDir = Normalize({enemy->attackTarget.x - enemyPosition.x, enemy->attackTarget.z - enemyPosition.z});
			SpawnEnemyProjectile(enemyPosition,
			                     shotDir,
			                     enemy->elite ? 11.5f : 9.2f,
			                     10.f * tierDamageScale,
			                     1.45f,
			                     true,
			                     enemyIndex,
			                     0.82f,
			                     0.26f,
			                     0.98f);
			enemy->burstRemaining = enemy->elite ? 3 : 2;
			enemy->burstTimer = 0.17f;
			SpawnBurst(enemyPosition, 24.f, 7, 4.2f, 3.6f, 0.22f, 0.85f, 0.30f, 1.f, false);
			CombatSound(L"Assets/Audio/shot.wav");
			break;
		}

		case ENEMY_BULWARK:
		{
			SpawnBurst(enemyPosition, 16.f, 16, 6.4f, 5.4f, 0.38f, 0.30f, 0.82f, 1.f, true);
			SpawnScorch(enemyPosition, 1.5f, 4.f, 0.30f, 0.82f, 1.f, false);
			AddCameraShake(0.18f, 0.14f);
			// Launch 3-way seismic shockwave bolts toward player
			Vec2 baseDir = Normalize({playerPosition.x - enemyPosition.x, playerPosition.z - enemyPosition.z});
			const float waveAngles[] = {-0.32f, 0.f, 0.32f};
			for (float a : waveAngles)
			{
				float c = cosf(a);
				float s = sinf(a);
				Vec2 d = {baseDir.x * c - baseDir.z * s, baseDir.x * s + baseDir.z * c};
				SpawnEnemyProjectile(
				    enemyPosition, d, 8.8f, 11.f * tierDamageScale, 0.95f, false, enemyIndex, 0.32f, 0.84f, 1.f);
			}
			if (Distance(enemyPosition, playerPosition) <= 2.15f)
			{
				DamagePlayer(15.f * tierDamageScale, L"방벽 기체의 충격파에 맞았습니다.");
			}
			break;
		}

		case ENEMY_ALPHA:
		{
			const wchar_t* bossName = GetEnemyLabel(*enemy);
			bool escalatedOmega = (enemy->finalBoss && g_ExchangeEscalation >= 2);
			if (enemy->bossPattern == 0)
			{
				// Variant 3 (Phantom Stalker S-09): shadow-blink flank + 5-way crescent volley
				if (enemy->bossVariant == 3)
				{
					Vec2 flank = Normalize({enemyPosition.x - playerPosition.x, enemyPosition.z - playerPosition.z});
					Vec2 blinkPos = {playerPosition.x - flank.x * 3.2f, playerPosition.z - flank.z * 3.2f};
					if (IsGroundPositionWalkable(blinkPos) && !IsInsideProtectedArea(blinkPos))
					{
						SpawnBurst(enemyPosition, 20.f, 12, 5.f, 4.5f, 0.30f, 0.62f, 0.32f, 1.f, true);
						SetActorPosition(g_EnemyActors[enemyIndex], blinkPos);
						enemyPosition = blinkPos;
					}
					Vec2 aim = Normalize({playerPosition.x - enemyPosition.x, playerPosition.z - enemyPosition.z});
					for (int b = -2; b <= 2; ++b)
					{
						float a = static_cast<float>(b) * 0.22f;
						Vec2 d = {aim.x * cosf(a) - aim.z * sinf(a), aim.x * sinf(a) + aim.z * cosf(a)};
						SpawnEnemyProjectile(
						    enemyPosition, d, 12.f, 13.f, 1.4f, false, enemyIndex, 0.72f, 0.36f, 1.f);
					}
					CombatSound(L"Assets/Audio/skill.wav");
				}
				else
				{
					// Leap / Vanguard Charge slam shockwave
					float slamRadius = enemy->bossVariant == 2 ? 3.2f : 2.5f;
					SpawnBurst(enemyPosition, 18.f, 24, 8.2f, 7.0f, 0.48f, 1.f, 0.28f, 0.16f, true);
					AddCameraShake(0.32f, 0.24f);
					CombatSound(L"Assets/Audio/breach.wav");
					if (Distance(enemyPosition, playerPosition) <= slamRadius)
					{
						std::wstring msg = std::wstring(bossName) + L"의 충격파에 맞았습니다.";
						DamagePlayer(enemy->finalBoss ? 26.f : 22.f, msg.c_str());
					}
					if (enemy->bossVariant == 2)
					{
						// Siege Artillery B-07 leaves a burning hazard field on impact
						enemy->fieldCenter = enemyPosition;
						enemy->fieldTime = 2.6f;
					}
				}
			}
			else if (enemy->bossPattern == 1)
			{
				// Radial plasma barrage (scales by variant, phaseTwo, and Omega escalation)
				Vec2 baseDir = Normalize({playerPosition.x - enemyPosition.x, playerPosition.z - enemyPosition.z});
				int count = enemy->bossVariant == 2 ? (enemy->phaseTwo ? 7 : 5) : (enemy->phaseTwo ? 5 : 3);
				if (escalatedOmega)
				{
					count += 2;
				}
				float step = enemy->bossVariant == 2 ? 0.20f : (enemy->phaseTwo ? 0.24f : 0.30f);
				float startAngle = -step * static_cast<float>(count - 1) * 0.5f;
				for (int b = 0; b < count; ++b)
				{
					float a = startAngle + step * static_cast<float>(b);
					float c = cosf(a);
					float s = sinf(a);
					Vec2 d = {baseDir.x * c - baseDir.z * s, baseDir.x * s + baseDir.z * c};
					SpawnEnemyProjectile(enemyPosition,
					                     d,
					                     enemy->phaseTwo ? 11.8f : 9.6f,
					                     enemy->finalBoss ? 17.f : 15.f,
					                     1.8f,
					                     enemy->bossVariant == 2 && (b == count / 2),
					                     enemyIndex,
					                     1.f,
					                     0.36f,
					                     0.18f);
				}
				SpawnBurst(enemyPosition, 28.f, 12, 5.f, 4.5f, 0.28f, 1.f, 0.42f, 0.18f, false);
				CombatSound(L"Assets/Audio/shot.wav");
			}
			else
			{
				// High-speed sniper rail shot (triple fan beam for escalated Omega-00)
				Vec2 aimDir = Normalize({enemy->attackTarget.x - enemyPosition.x, enemy->attackTarget.z - enemyPosition.z});
				int beams = escalatedOmega ? 3 : 1;
				for (int r = 0; r < beams; ++r)
				{
					float a = beams == 3 ? (static_cast<float>(r - 1) * 0.18f) : 0.f;
					Vec2 d = {aimDir.x * cosf(a) - aimDir.z * sinf(a), aimDir.x * sinf(a) + aimDir.z * cosf(a)};
					SpawnEnemyProjectile(
					    enemyPosition, d, 17.5f, enemy->finalBoss ? 22.f : 19.f, 1.2f, true, enemyIndex, 1.f, 0.18f, 0.22f);
					Vec2 beamEnd = {enemyPosition.x + d.x * 11.f, enemyPosition.z + d.z * 11.f};
					SpawnBeam(enemyPosition, beamEnd, 0.22f, 7.f, 1.f, 0.22f, 0.18f);
				}
				AddCameraShake(0.24f, 0.18f);
				CombatSound(L"Assets/Audio/breach.wav");
			}
			enemy->bossPattern = (enemy->bossPattern + 1) % 3;
			break;
		}
		}

		enemy->attackState = ENEMY_ATTACK_RECOVERY;
		float recovery = GetEnemyRecoveryTime(enemy->archetype);
		if (enemy->archetype == ENEMY_ALPHA && enemy->phaseTwo)
		{
			recovery *= 0.78f;
		}
		enemy->attackStateTimer = recovery;
	}

	void CastCoreSkill()
	{
		CoreAbility ability = g_SelectedCoreAbility;
		if (!g_UnlockedCoreAbilities[ability] || g_SkillCooldown[ability] > 0.f || g_DodgeTimer > 0.f)
		{
			return;
		}

		Vec2 origin = GetActorPosition(g_PlayerActor);
		Vec2 facing = GetAimDirection();
		g_PlayerFacing = facing;
		g_CombatFaceTimer = 0.28f;
		SkillEffect& effect = g_Skills[ability];
		float range = ability == CORE_ABILITY_STASIS ? 5.5f : 13.f;
		effect.end = {origin.x + facing.x * range, origin.z + facing.z * range};
		effect.target = g_Enemies.size();
		float nearest = 5.5f;

		if (ability == CORE_ABILITY_NONE)
		{
			// PULSE NOVA: shockwave + knockback + clear enemy projectiles
			for (size_t i = 0; i < g_Enemies.size(); ++i)
			{
				if (!g_Enemies[i].alive)
				{
					continue;
				}
				Vec2 pos = GetActorPosition(g_EnemyActors[i]);
				if (Distance(origin, pos) <= 3.8f)
				{
					g_Enemies[i].pushDirection = Normalize({pos.x - origin.x, pos.z - origin.z});
					g_Enemies[i].pushTime = 0.22f;
					DamageEnemy(i, g_PlayerStats.attackPower * 1.25f, CORE_ABILITY_NONE);
				}
			}
			for (size_t i = 0; i < g_EnemyProjectiles.size();)
			{
				if (Distance(origin, g_EnemyProjectiles[i].position) <= 4.2f)
				{
					SpawnBurst(g_EnemyProjectiles[i].position, 20.f, 6, 4.f, 3.5f, 0.24f, 0.36f, 0.94f, 1.f);
					g_EnemyProjectiles.erase(g_EnemyProjectiles.begin() + static_cast<std::ptrdiff_t>(i));
					continue;
				}
				++i;
			}
		}
		else
		{
			for (size_t i = 0; i < g_Enemies.size(); ++i)
			{
				if (!g_Enemies[i].alive)
				{
					continue;
				}
				Vec2 position = GetActorPosition(g_EnemyActors[i]);
				float distance = Distance(origin, position);
				float hit = 0.f;
				if (ability == CORE_ABILITY_STASIS &&
				    FindSegmentCircleHitFraction(origin, effect.end, position, 0.85f, &hit))
				{
					effect.end = {origin.x + (effect.end.x - origin.x) * hit,
					              origin.z + (effect.end.z - origin.z) * hit};
				}
				if (ability == CORE_ABILITY_PIERCE &&
				    FindSegmentCircleHitFraction(origin, effect.end, position, 1.15f, &hit))
				{
					DamageEnemy(i, g_PlayerStats.attackPower * 2.1f, CORE_ABILITY_NONE);
				}
				if (ability == CORE_ABILITY_SIPHON && distance <= nearest)
				{
					nearest = distance;
					effect.target = i;
					effect.end = position;
				}
				if (ability == CORE_ABILITY_OVERLOAD && distance <= 5.2f)
				{
					DamageEnemy(i, g_PlayerStats.attackPower * 2.2f, CORE_ABILITY_NONE);
					g_Enemies[i].pushDirection = Normalize({position.x - origin.x, position.z - origin.z});
					g_Enemies[i].pushTime = 0.28f;
				}
			}
		}
		if (ability == CORE_ABILITY_SIPHON && effect.target == g_Enemies.size())
		{
			SetMessage(L"사이펀 스톰 · 5.5m 안에 대상이 필요합니다.", 2.f);
			return;
		}
		const float duration[] = {0.40f, 0.30f, 2.25f, 1.8f, 0.48f};
		const float cooldown[] = {4.f, 3.f, 5.f, 6.f, 8.f};
		effect.remaining = duration[ability];
		effect.pulse = 0.f;
		g_SkillCooldown[ability] = cooldown[ability] * GetSkillCooldownScale();
		SetActorPosition(effect.actor, origin);
		effect.actor->SetActive(true);
		if (ability == CORE_ABILITY_NONE)
		{
			SpawnBurst(origin, 20.f, 24, 7.8f, 5.8f, 0.44f, 0.32f, 0.92f, 1.f, true);
			SpawnScorch(origin, 1.8f, 4.f, 0.28f, 0.88f, 1.f, false);
			AddCameraShake(0.24f, 0.20f);
			TriggerHitStop(0.032f);
		}
		else if (ability == CORE_ABILITY_PIERCE)
		{
			SpawnBeam(origin, effect.end, 0.32f, 11.f, 1.f, 0.72f, 0.22f);
			for (int step = 1; step <= 5; ++step)
			{
				float t = static_cast<float>(step) / 5.f;
				Vec2 pt = {origin.x + (effect.end.x - origin.x) * t, origin.z + (effect.end.z - origin.z) * t};
				SpawnBurst(pt, 22.f, 7, 5.5f, 4.8f, 0.34f, 1.f, 0.68f, 0.20f, true);
				SpawnScorch(pt, 0.95f, 4.5f, 1.f, 0.56f, 0.16f, true);
			}
			AddCameraShake(0.30f, 0.22f);
			TriggerHitStop(0.045f);
		}
		else if (ability == CORE_ABILITY_STASIS)
		{
			SpawnBurst(origin, 22.f, 10, 4.5f, 4.f, 0.26f, 0.40f, 0.92f, 1.f);
			AddCameraShake(0.14f, 0.12f);
		}
		else if (ability == CORE_ABILITY_SIPHON)
		{
			SpawnBurst(origin, 22.f, 14, 5.f, 4.2f, 0.34f, 0.32f, 0.98f, 0.54f, true);
			AddCameraShake(0.16f, 0.14f);
		}
		else if (ability == CORE_ABILITY_OVERLOAD)
		{
			for (size_t i = 0; i < g_EnemyProjectiles.size();)
			{
				if (Distance(origin, g_EnemyProjectiles[i].position) <= 5.8f)
				{
					g_EnemyProjectiles.erase(g_EnemyProjectiles.begin() + static_cast<std::ptrdiff_t>(i));
					continue;
				}
				++i;
			}
			SpawnBurst(origin, 22.f, 34, 9.5f, 7.6f, 0.56f, 1.f, 0.36f, 0.12f, true);
			SpawnBurst(origin, 18.f, 18, 6.2f, 5.4f, 0.48f, 1.f, 0.86f, 0.34f, true);
			SpawnScorch(origin, 3.1f, 8.5f, 1.f, 0.36f, 0.12f, true);
			AddCameraShake(0.42f, 0.32f);
			TriggerHitStop(0.060f);
		}
		CombatSound(ability == CORE_ABILITY_OVERLOAD || ability == CORE_ABILITY_PIERCE ? L"Assets/Audio/breach.wav"
		                                                                               : L"Assets/Audio/skill.wav");
	}

	void UpdateCoreSkills(float dt)
	{
		Vec2 player = GetActorPosition(g_PlayerActor);
		g_PlayerSlow = std::max(0.f, g_PlayerSlow - dt);
		for (int i = 0; i < CORE_ABILITY_COUNT; ++i)
		{
			g_SkillCooldown[i] = std::max(0.f, g_SkillCooldown[i] - dt);
			SkillEffect& effect = g_Skills[i];
			if (effect.remaining <= 0.f)
			{
				continue;
			}
			float before = effect.remaining;
			effect.remaining = std::max(0.f, before - dt);
			if (i == CORE_ABILITY_STASIS)
			{
				Vec2 current = GetActorPosition(effect.actor);
				float blend = before > 2.f ? std::min(1.f, dt / (before - 2.f)) : 1.f;
				SetActorPosition(effect.actor,
				                 {current.x + (effect.end.x - current.x) * blend,
				                  current.z + (effect.end.z - current.z) * blend});
				if (before > 2.f && effect.remaining <= 2.f)
				{
					SpawnBurst(effect.end, 18.f, 20, 6.5f, 5.2f, 0.44f, 0.40f, 0.94f, 1.f, true);
					SpawnScorch(effect.end, 2.2f, 4.f, 0.34f, 0.88f, 1.f, false);
					AddCameraShake(0.18f, 0.14f);
				}
				if (effect.remaining <= 2.f)
				{
					if (!g_Trip.decoded && Distance(effect.end, Site("antenna")) <= FIELD_RADIUS)
					{
						g_Trip.decoded = true;
						SetMessage(L"수신 성공 · 돌아오지 말라는 명령을 어겨 줘서 고마워요, 지휘관. [N 수첩]",
						           6.f);
						SaveJourney();
					}
					effect.pulse -= dt;
					bool frostTick = effect.pulse <= 0.f;
					if (frostTick)
					{
						effect.pulse += 0.45f;
						SpawnBurst(effect.end, 14.f, 5, 3.8f, 3.6f, 0.36f, 0.46f, 0.94f, 1.f);
					}
					for (size_t j = 0; j < g_Enemies.size(); ++j)
					{
						if (g_Enemies[j].alive &&
						    Distance(GetActorPosition(g_EnemyActors[j]), effect.end) <= FIELD_RADIUS)
						{
							g_Enemies[j].slowTimer = std::max(g_Enemies[j].slowTimer, 0.25f);
							if (frostTick)
							{
								DamageEnemy(j, g_PlayerStats.attackPower * 0.26f, CORE_ABILITY_STASIS);
							}
						}
					}
					// Freeze and vaporize enemy bolts entering the cryo dome
					for (size_t b = 0; b < g_EnemyProjectiles.size();)
					{
						if (Distance(g_EnemyProjectiles[b].position, effect.end) <= FIELD_RADIUS)
						{
							SpawnBurst(
							    g_EnemyProjectiles[b].position, 20.f, 6, 3.5f, 3.5f, 0.24f, 0.44f, 0.95f, 1.f);
							g_EnemyProjectiles.erase(g_EnemyProjectiles.begin() + static_cast<std::ptrdiff_t>(b));
							continue;
						}
						++b;
					}
				}
			}
			if (i == CORE_ABILITY_SIPHON)
			{
				effect.end = GetActorPosition(g_EnemyActors[effect.target]);
				SetActorPosition(effect.actor, player);
				if (!g_Enemies[effect.target].alive || Distance(player, effect.end) > 5.8f)
				{
					effect.remaining = 0.f;
				}
				else
				{
					effect.pulse -= dt;
					if (effect.pulse <= 0.f)
					{
						DamageEnemy(effect.target, g_PlayerStats.attackPower * 0.42f, CORE_ABILITY_SIPHON);
						SpawnBurst(effect.end, 22.f, 6, 4.2f, 3.8f, 0.28f, 0.34f, 0.98f, 0.56f);
						// Chain lightning pulse to up to 2 extra enemies within 5.5m
						int extra = 0;
						for (size_t j = 0; j < g_Enemies.size() && extra < 2; ++j)
						{
							if (j == effect.target || !g_Enemies[j].alive)
							{
								continue;
							}
							Vec2 pos = GetActorPosition(g_EnemyActors[j]);
							if (Distance(player, pos) <= 5.5f)
							{
								DamageEnemy(j, g_PlayerStats.attackPower * 0.28f, CORE_ABILITY_SIPHON);
								SpawnBurst(pos, 22.f, 5, 3.8f, 3.4f, 0.26f, 0.34f, 0.98f, 0.56f);
								++extra;
							}
						}
						effect.pulse += 0.42f;
					}
				}
			}
			if (effect.actor != nullptr)
			{
				effect.actor->SetActive(effect.remaining > 0.f);
			}
		}
	}

	void UpdateEnemies(float deltaTime)
	{
		Vec2 playerPosition = GetActorPosition(g_PlayerActor);

		for (size_t index = 0; index < g_Enemies.size(); ++index)
		{
			Enemy& enemy = g_Enemies[index];
			enemy.damageTextTimer = std::max(0.f, enemy.damageTextTimer - deltaTime);
			enemy.alertTimer = std::max(0.f, enemy.alertTimer - deltaTime);
			if (enemy.displayHealth > enemy.health)
			{
				enemy.displayHealth =
				    std::max(enemy.health, enemy.displayHealth - enemy.maxHealth * 0.55f * deltaTime);
			}
			else
			{
				enemy.displayHealth = enemy.health;
			}

			enemy.moving = false;
			if (index >= g_EnemyActors.size())
			{
				continue;
			}
			if (!enemy.alive)
			{
				enemy.respawnTimer -= deltaTime;
				if (enemy.respawnTimer <= 0.f)
				{
					WorldPoint spawn;
					bool available = g_World.ChooseRespawn(index,
					                                       WorldPoint(playerPosition.x, playerPosition.z),
					                                       WorldPoint(g_CameraPosition.x, g_CameraPosition.z),
					                                       g_WindowWidth * 0.5f,
					                                       g_WindowHeight * 0.5f,
					                                       NextRandom(),
					                                       spawn);
					for (size_t other = 0; available && other < g_Enemies.size(); ++other)
					{
						if (other != index && g_Enemies[other].alive &&
						    Distance({spawn.x, spawn.z}, GetActorPosition(g_EnemyActors[other])) < 2.f)
						{
							available = false;
						}
					}
					if (available)
					{
						EnemyArchetype archetype =
						    enemy.archetype == ENEMY_ALPHA ? ENEMY_STALKER : enemy.archetype;
						ConfigureEnemy(
						    &enemy, archetype, enemy.level, enemy.elite, enemy.peaceful, enemy.hound);
						enemy.provoked = false;
						ActorTransform respawnTransform = g_EnemyActors[index]->GetLocalTransform();
						respawnTransform.scale = enemy.scale;
						g_EnemyActors[index]->SetLocalTransform(respawnTransform);
						enemy.home = {spawn.x, spawn.z};
						SetActorPosition(g_EnemyActors[index], enemy.home);
						g_EnemyActors[index]->SetActive(true);
					}
					else
					{
						enemy.respawnTimer = 1.f;
					}
				}
				continue;
			}
			Vec2 current = GetActorPosition(g_EnemyActors[index]);
			if (enemy.pushTime > 0.f)
			{
				float step = std::min(enemy.pushTime, deltaTime);
				MoveEnemy(index, enemy.pushDirection, 8.f, step);
				enemy.pushTime -= step;
				continue;
			}
			if (enemy.dashTime > 0.f)
			{
				float step = std::min(enemy.dashTime, deltaTime);
				if (g_DashGhosts.size() < 24 && sinf(g_WorldTime * 60.f) > 0.4f)
				{
					g_DashGhosts.push_back(
					    {current, enemy.hound ? 14 : 8, sinf(enemy.yaw) - cosf(enemy.yaw) < 0.f, 0.16f, 0.16f});
				}
				MoveEnemy(index, enemy.dashDirection, enemy.hound ? 11.5f : 9.f, step);
				enemy.dashTime -= step;
				continue;
			}
			if (enemy.burstRemaining > 0)
			{
				enemy.burstTimer -= deltaTime;
				if (enemy.burstTimer <= 0.f)
				{
					float tierScale =
					    (1.f + static_cast<float>(enemy.level - 1) * 0.16f) * (enemy.elite ? 1.30f : 1.f);
					Vec2 leadDir = Normalize({playerPosition.x - current.x, playerPosition.z - current.z});
					SpawnEnemyProjectile(current,
					                     leadDir,
					                     enemy.elite ? 11.5f : 9.5f,
					                     9.5f * tierScale,
					                     1.4f,
					                     enemy.burstRemaining == 1,
					                     index,
					                     0.82f,
					                     0.26f,
					                     0.98f);
					SpawnBurst(current, 24.f, 4, 3.6f, 3.f, 0.18f, 0.85f, 0.30f, 1.f);
					--enemy.burstRemaining;
					enemy.burstTimer = 0.17f;
				}
			}
			enemy.fieldTime = std::max(0.f, enemy.fieldTime - deltaTime);
			if (enemy.fieldTime > 0.f && Distance(enemy.fieldCenter, playerPosition) <= FIELD_RADIUS &&
			    g_DodgeTimer <= 0.f)
			{
				g_PlayerSlow = 0.16f;
			}
			float playerDistance = Distance(current, playerPosition);
			if (playerDistance > 35.f)
			{
				continue;
			}
			if (enemy.peaceful)
			{
				// Peaceful mutated deer flee instead of engaging in weapon combat
				if (playerDistance < 7.5f || enemy.provoked)
				{
					Vec2 flee = Normalize({current.x - playerPosition.x, current.z - playerPosition.z});
					MoveEnemy(index, flee, 3.6f, deltaTime);
				}
				else if (Distance(current, enemy.home) > 5.f)
				{
					MoveEnemy(index, Normalize({enemy.home.x - current.x, enemy.home.z - current.z}), 0.8f, deltaTime);
				}
				continue;
			}
			if ((index == 6 || index == 9) && !enemy.provoked && playerDistance > 4.f &&
			    Distance(enemy.home, Site("truck")) < 5.f)
			{
				Vec2 patrol = {enemy.home.x + 3.f * sinf(g_WorldTime * 0.45f + index), enemy.home.z};
				MoveEnemy(index, Normalize({patrol.x - current.x, patrol.z - current.z}), 1.4f, deltaTime);
				continue;
			}
			const auto& temperament = g_World.spawns[index].temperament;
			if (enemy.archetype != ENEMY_ALPHA && temperament != "dangerous" && !enemy.provoked)
			{
				if (playerDistance < 5.8f)
				{
					AlertEnemySquad(index, current);
				}
				else
				{
					Vec2 wander = {cosf(g_WorldTime * 0.3f + index), sinf(g_WorldTime * 0.3f + index)};
					if (Distance(current, enemy.home) > 4.f)
					{
						MoveEnemy(index,
						          Normalize({enemy.home.x - current.x, enemy.home.z - current.z}),
						          0.7f,
						          deltaTime);
					}
					else if (sinf(g_WorldTime + index) > 0.f)
					{
						MoveEnemy(index, wander, 0.5f, deltaTime);
					}
					continue;
				}
			}

			enemy.slowTimer = std::max(0.f, enemy.slowTimer - deltaTime);
			enemy.hitFlash = std::max(0.f, enemy.hitFlash - deltaTime);
			if (enemy.stunTimer > 0.f)
			{
				enemy.stunTimer = std::max(0.f, enemy.stunTimer - deltaTime);
				continue;
			}
			float timeScale = enemy.slowTimer > 0.f ? 0.48f : 1.f;
			enemy.attackCooldown = std::max(0.f, enemy.attackCooldown - deltaTime * timeScale);

			if (enemy.attackState != ENEMY_ATTACK_READY)
			{
				enemy.attackStateTimer -= deltaTime * timeScale;

				if (enemy.attackState == ENEMY_ATTACK_LEAP)
				{
					float t = 1.f - std::max(0.f, enemy.attackStateTimer) / LEAP_TIME;
					Vec2 next = {enemy.leapStart.x + (enemy.attackTarget.x - enemy.leapStart.x) * t,
					             enemy.leapStart.z + (enemy.attackTarget.z - enemy.leapStart.z) * t};
					if (IsGroundPositionWalkable(next) && !IsInsideProtectedArea(next))
					{
						SetActorPosition(g_EnemyActors[index], next);
					}
					else
					{
						enemy.attackStateTimer = 0.f;
					}
				}
				if (enemy.attackStateTimer <= 0.f)
				{
					if (enemy.attackState == ENEMY_ATTACK_WINDUP && enemy.archetype == ENEMY_ALPHA &&
					    enemy.bossPattern == 0)
					{
						enemy.attackState = ENEMY_ATTACK_LEAP;
						enemy.leapStart = current;
						enemy.attackStateTimer = LEAP_TIME;
					}
					else if (enemy.attackState == ENEMY_ATTACK_WINDUP ||
					         enemy.attackState == ENEMY_ATTACK_LEAP)
					{
						ResolveEnemyAttack(index, &enemy, playerPosition);
					}
					else
					{
						enemy.attackState = ENEMY_ATTACK_READY;
						enemy.attackCooldown = 0.18f;
					}
				}

				continue;
			}

			Vec2 enemyPosition = GetActorPosition(g_EnemyActors[index]);
			Vec2 toPlayer = {playerPosition.x - enemyPosition.x, playerPosition.z - enemyPosition.z};
			float distanceToPlayer = Length(toPlayer);
			Vec2 direction = distanceToPlayer > 0.001f ? Normalize(toPlayer) : Vec2{0.f, 0.f};
			float movementScale = enemy.slowTimer > 0.f ? 0.42f : 1.f;
			bool shouldAttack = false;

			switch (enemy.archetype)
			{
			case ENEMY_STALKER:
				shouldAttack = distanceToPlayer <= (enemy.hound ? 2.6f : 2.1f);
				if (!shouldAttack && distanceToPlayer < 9.5f)
				{
					Vec2 flank = {-direction.z * enemy.strafeSign * 0.34f, direction.x * enemy.strafeSign * 0.34f};
					Vec2 moveDir = Normalize({direction.x + flank.x, direction.z + flank.z});
					MoveEnemy(index, moveDir, (enemy.hound ? 3.4f : 2.5f) * movementScale, deltaTime);
				}
				break;

			case ENEMY_SPITTER:
				shouldAttack = distanceToPlayer >= 2.3f && distanceToPlayer <= 8.2f;
				if (distanceToPlayer < 2.3f)
				{
					MoveEnemy(index, {-direction.x, -direction.z}, 1.65f * movementScale, deltaTime);
				}
				else if (distanceToPlayer > 6.2f && distanceToPlayer < 9.5f)
				{
					MoveEnemy(index, direction, 1.25f * movementScale, deltaTime);
				}
				break;

			case ENEMY_BULWARK:
				shouldAttack = distanceToPlayer <= 2.15f;
				if (!shouldAttack && distanceToPlayer < 8.f)
				{
					MoveEnemy(index, direction, 1.05f * movementScale, deltaTime);
				}
				break;

			case ENEMY_ALPHA:
				shouldAttack = distanceToPlayer <= (enemy.bossPattern == 0 ? 6.2f : 9.2f);
				if (!shouldAttack && distanceToPlayer < 13.5f)
				{
					MoveEnemy(index, direction, (enemy.phaseTwo ? 1.75f : 1.38f) * movementScale, deltaTime);
				}
				break;
			}

			if (shouldAttack && enemy.attackCooldown <= 0.f)
			{
				BeginEnemyAttack(&enemy, playerPosition);
			}
		}

		if (g_PlayerStats.health <= 0.f)
		{
			Vec2 respawnPoint = PLAYER_START;
			if (g_ActiveRespawnTown >= 0 && g_ActiveRespawnTown < static_cast<int>(g_World.towns.size()))
			{
				respawnPoint = {g_World.towns[g_ActiveRespawnTown].center.x - 1.f,
				                g_World.towns[g_ActiveRespawnTown].center.z + 1.f};
			}
			SetActorPosition(g_PlayerActor, respawnPoint);
			g_PlayerVelocity = {0.f, 0.f};
			g_CameraPosition = respawnPoint;

			for (size_t index = 0; index < g_Projectiles.size(); ++index)
			{
				DeactivateProjectile(index);
			}

			g_PlayerStats.health = g_PlayerStats.maxHealth;
			g_PlayerDisplayHealth = g_PlayerStats.maxHealth;
			g_EnemyProjectiles.clear();
			g_DodgeTimer = 0.f;
			g_DodgeCooldown = 0.f;
			g_PlayerInvulnerabilityTimer = 1.f;
			std::wstring respawnTownName =
			    g_ActiveRespawnTown >= 0 && g_ActiveRespawnTown < static_cast<int>(g_World.towns.size())
			        ? Utf8ToWide(g_World.towns[g_ActiveRespawnTown].name)
			        : L"잿빛 나루터";
			SetMessage(L"쓰러졌습니다. 마지막으로 점화한 거점 ‘" + respawnTownName + L"’에서 복귀합니다.", 6.f);
		}
	}

	void SyncSceneActors()
	{
		for (size_t index = 0; index < g_Enemies.size() && index < g_EnemyActors.size(); ++index)
		{
			g_EnemyActors[index]->SetActive(g_Enemies[index].alive || g_Enemies[index].damageTextTimer > 0.f);
		}

		for (size_t index = 0; index < g_LootDrops.size() && index < g_LootActors.size(); ++index)
		{
			g_LootActors[index]->SetActive(g_LootDrops[index].active);
		}

		for (size_t index = 0; index < g_Projectiles.size() && index < g_ProjectileActors.size(); ++index)
		{
			g_ProjectileActors[index]->SetActive(g_Projectiles[index].active);
		}

		for (int index = 0; index < 3; ++index)
		{
			if (g_QuestCoreActors[index] != NULL)
			{
				g_QuestCoreActors[index]->SetActive(!g_CoreCollected[index]);
			}
		}

		Vec2 player = GetActorPosition(g_PlayerActor);
		int anchorX = static_cast<int>(floorf(player.x / 2.f));
		int anchorZ = static_cast<int>(floorf(player.z / 2.f));
		if (anchorX != g_TerrainAnchorX || anchorZ != g_TerrainAnchorZ)
		{
			g_TerrainAnchorX = anchorX;
			g_TerrainAnchorZ = anchorZ;
			for (size_t i = 0; i < g_TerrainTiles.size(); ++i)
			{
				float x = static_cast<float>((anchorX + static_cast<int>(i / 25) - 12) * 2);
				float z = static_cast<float>((anchorZ + static_cast<int>(i % 25) - 12) * 2);
				Actor* tile = g_TerrainTiles[i];
				SetActorPosition(tile, {x, z});
				bool withinBounds = x >= g_World.minimum.x && x <= g_World.maximum.x &&
				                    z >= g_World.minimum.z && z <= g_World.maximum.z;
				tile->SetActive(withinBounds);
				tile->SetModelName(
				    g_World.OnRoad(WorldPoint(x, z))
				        ? "ground_soil"
				        : (g_World.TownAt(WorldPoint(x, z)) >= 0 ? "ground_stone" : "ground_grass"));
			}
		}
		g_SceneGraph.UpdateWorldTransforms();
	}

	std::string WideToUtf8(const wchar_t* text)
	{
		if (text == NULL || text[0] == L'\0')
		{
			return std::string();
		}

		int byteCount = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
		if (byteCount <= 1)
		{
			return std::string();
		}

		std::string result(static_cast<size_t>(byteCount), '\0');
		WideCharToMultiByte(CP_UTF8, 0, text, -1, &result[0], byteCount, NULL, NULL);
		result.pop_back();
		return result;
	}

	const char* GetQuestId()
	{
		switch (g_Quest)
		{
		case QUEST_MEET_ARCHIVIST:
			return "meet_archivist";

		case QUEST_COLLECT_CORES:
			return "collect_cores";

		case QUEST_EXCHANGE_CORES:
			return "exchange_cores";

		case QUEST_CLEANSE_LAKE:
			return "cleanse_lake";

		case QUEST_RETURN_TO_ARCHIVIST:
			return "return_to_archivist";

		case QUEST_COMPLETE:
			return "complete";
		}

		return "unknown";
	}

	const wchar_t* GetQuestLabel()
	{
		switch (g_Quest)
		{
		case QUEST_MEET_ARCHIVIST:
			return L"기록관 한서윤과 대화";

		case QUEST_COLLECT_CORES:
			return L"숲의 잔류 코어 3개 회수";

		case QUEST_EXCHANGE_CORES:
			return L"교환 장치에서 정화 장치 제작";

		case QUEST_CLEANSE_LAKE:
			return L"호수 정화 장치 작동";

		case QUEST_RETURN_TO_ARCHIVIST:
			return L"한서윤에게 정화 결과 보고";

		case QUEST_COMPLETE:
			return L"잿빛 나루터 호수 정화 완료";
		}

		return L"알 수 없는 상황";
	}

	const wchar_t* GetVillageMood()
	{
		if (g_BossDefeated)
		{
			return L"고무됨";
		}

		switch (g_Quest)
		{
		case QUEST_MEET_ARCHIVIST:
			return L"불안";

		case QUEST_COLLECT_CORES:
		case QUEST_EXCHANGE_CORES:
			return L"긴장";

		case QUEST_CLEANSE_LAKE:
			return L"기대";

		case QUEST_RETURN_TO_ARCHIVIST:
			return L"안도";

		case QUEST_COMPLETE:
			return L"회복";
		}

		return L"불명";
	}

	const wchar_t* GetVillageRumor()
	{
		if (g_BossDefeated)
		{
			return L"방랑자가 우두머리의 과부하 코어를 손에 넣었다.";
		}

		switch (g_Quest)
		{
		case QUEST_MEET_ARCHIVIST:
			return L"호수의 붉은 신호가 밤마다 강해진다.";

		case QUEST_COLLECT_CORES:
			return L"낯선 생존자가 숲의 코어를 찾고 있다.";

		case QUEST_EXCHANGE_CORES:
			return L"교환 장치가 오래된 기억을 다시 읽기 시작했다.";

		case QUEST_CLEANSE_LAKE:
			return L"정화 장치를 작동하면 호수를 되찾을 수 있다.";

		case QUEST_RETURN_TO_ARCHIVIST:
			return L"붉은 빛이 사라지고 물결이 맑아졌다.";

		case QUEST_COMPLETE:
			return L"호수를 살린 방랑자가 다음 항로를 찾고 있다.";
		}

		return L"확인되지 않은 소문만 떠돈다.";
	}

	const wchar_t* GetNpcActivity(size_t index)
	{
		if (index == 0)
		{
			if (g_Quest == QUEST_MEET_ARCHIVIST)
			{
				return L"도움을 요청할 사람 탐색";
			}

			if (g_Quest == QUEST_RETURN_TO_ARCHIVIST)
			{
				return L"정화 결과 보고 대기";
			}

			if (g_Quest == QUEST_COMPLETE)
			{
				return L"회복된 호수 기록 보존";
			}
		}

		if (index == 1)
		{
			if (g_Quest == QUEST_EXCHANGE_CORES)
			{
				return L"코어 등가교환 준비";
			}

			if (g_Quest >= QUEST_CLEANSE_LAKE)
			{
				return L"전송된 기억 코어 분석";
			}
		}

		return NPC_DEFAULT_ACTIVITIES[index];
	}

	void PublishMonitoringSnapshot()
	{
		if (!g_MonitoringServer.IsRunning())
		{
			return;
		}

		MonitoringSnapshot snapshot;
		snapshot.sequence = ++g_MonitoringSequence;
		snapshot.worldTimeSeconds = g_WorldTime;
		snapshot.questId = GetQuestId();
		snapshot.questLabel = WideToUtf8(GetQuestLabel());
		snapshot.mobCount = static_cast<int>(g_Enemies.size());
		snapshot.selectedCore = WideToUtf8(GetCoreAbilityName(g_SelectedCoreAbility));
		snapshot.dodgeCooldownSeconds = g_DodgeCooldown;

		for (int ability = CORE_ABILITY_PIERCE; ability < CORE_ABILITY_COUNT; ++ability)
		{
			if (g_UnlockedCoreAbilities[ability])
			{
				snapshot.unlockedCores.push_back(
				    WideToUtf8(GetCoreAbilityName(static_cast<CoreAbility>(ability))));
			}
		}

		for (const Enemy& enemy : g_Enemies)
		{
			if (enemy.alive)
			{
				++snapshot.activeMobCount;
			}

			if (enemy.archetype == ENEMY_ALPHA)
			{
				snapshot.bossAlive = enemy.alive;
				snapshot.bossHealthRatio = std::max(0.f, enemy.health / enemy.maxHealth);
			}
		}

		for (size_t i = 0; i < g_World.npcs.size(); ++i)
		{
			const auto& source = g_World.npcs[i];
			MonitoringNpcState npc;
			npc.id = source.id;
			npc.name = source.name;
			npc.role = source.role;
			npc.region = source.current;
			npc.faction = source.home + "_survivors";
			npc.status = source.traveling ? "이동 중" : "정상";
			npc.activity = source.traveling ? "소식을 가지고 다른 마을로 이동" : "마을에서 생활";
			npc.positionX = source.position.x;
			npc.positionZ = source.position.z;
			npc.relationship = g_Quest == QUEST_COMPLETE ? 15 : 0;
			snapshot.npcs.push_back(npc);
		}
		snapshot.npcCount = static_cast<int>(g_World.npcs.size());
		snapshot.monitoringEntityCount = snapshot.npcCount;
		for (const auto& source : g_World.towns)
		{
			MonitoringSettlementState town;
			town.id = source.id;
			town.name = source.name;
			town.mood = source.mood;
			town.rumor = source.rumor;
			town.tendency = "전쟁 이후 공동체 생존주의";
			town.population = source.residents;
			town.presentPopulation = source.present;
			town.travelingResidents = source.traveling;
			town.fear = source.fear;
			town.hope = source.hope;
			town.solidarity = source.solidarity;
			town.tension = source.tension;
			town.anger = source.anger;
			town.safety = source.safety;
			town.pollution = source.id == "ash_harbor" && g_Quest < QUEST_RETURN_TO_ARCHIVIST ? 72.f : 18.f;
			town.lastAggregateTime = source.lastAggregateTime;
			town.lastRumorTime = source.lastRumorTime;
			town.lastRumorEvent = source.lastEvent;
			town.rumorPressure = std::min(100.f, static_cast<float>(source.rumors.size()) * 5.f);
			for (const auto& mood : source.distribution)
			{
				town.moodDistribution.push_back(mood);
			}
			snapshot.settlements.push_back(town);
		}
		g_MonitoringServer.Publish(snapshot);
	}

	void UpdateMonitoring(float deltaTime)
	{
		g_MonitoringPublishTimer += deltaTime;
		if (g_MonitoringPublishTimer < MONITORING_PUBLISH_INTERVAL)
		{
			return;
		}

		g_MonitoringPublishTimer = 0.f;
		PublishMonitoringSnapshot();
	}

	void Update(float deltaTime)
	{
		g_PerformanceProfiler.BeginFrame();
		ScopedPerformanceStage updateStage(g_PerformanceProfiler, PERFORMANCE_STAGE_UPDATE_TOTAL);
		if (g_Talk.open || g_Journal || g_Title || g_InventoryOpen || g_PauseMenuOpen || g_EndingChoiceOpen ||
		    g_EndingReportOpen)
		{
			g_LeftMouseDown = false;
			return;
		}
		if (g_ShowWorldMap)
		{
			g_LeftMouseDown = false;
			g_AttackRequested = false;
			g_MeleeRequested = false;
		}
		float realDelta = deltaTime;
		if (g_OverdriveTimer > 0.f)
		{
			g_OverdriveTimer = std::max(0.f, g_OverdriveTimer - realDelta);
			g_Overcharge = 100.f;
		}
		for (size_t i = 0; i < g_LootToasts.size();)
		{
			g_LootToasts[i].life -= realDelta;
			if (g_LootToasts[i].life <= 0.f)
			{
				g_LootToasts.erase(g_LootToasts.begin() + static_cast<std::ptrdiff_t>(i));
				continue;
			}
			++i;
		}
		if (g_HitStopTimer > 0.f)
		{
			g_HitStopTimer = std::max(0.f, g_HitStopTimer - realDelta);
			deltaTime *= 0.08f;
		}
		g_CrosshairSpread = std::max(0.f, g_CrosshairSpread - realDelta * 4.5f);
		if (g_CameraShakeTime > 0.f)
		{
			g_CameraShakeTime = std::max(0.f, g_CameraShakeTime - realDelta);
			float fade = g_CameraShakeTime / std::max(0.01f, g_CameraShakeDuration);
			float amp = g_CameraShakeIntensity * fade;
			g_CameraShakeWorld.x = sinf(g_WorldTime * 95.f + 0.7f) * amp;
			g_CameraShakeWorld.z = cosf(g_WorldTime * 113.f + 1.9f) * amp;
		}
		else
		{
			g_CameraShakeWorld = {0.f, 0.f};
			g_CameraShakeIntensity = 0.f;
		}
		for (size_t i = 0; i < g_Particles.size();)
		{
			CombatParticle& p = g_Particles[i];
			p.life -= realDelta;
			if (p.life <= 0.f)
			{
				g_Particles.erase(g_Particles.begin() + static_cast<std::ptrdiff_t>(i));
				continue;
			}
			p.position.x += p.velocity.x * realDelta;
			p.position.z += p.velocity.z * realDelta;
			p.velocity.x *= std::max(0.f, 1.f - 4.5f * realDelta);
			p.velocity.z *= std::max(0.f, 1.f - 4.5f * realDelta);
			p.height = std::max(2.f, p.height + p.verticalVelocity * realDelta * 12.f);
			p.verticalVelocity -= 18.f * realDelta;
			++i;
		}
		for (size_t i = 0; i < g_BeamTrails.size();)
		{
			g_BeamTrails[i].life -= realDelta;
			if (g_BeamTrails[i].life <= 0.f)
			{
				g_BeamTrails.erase(g_BeamTrails.begin() + static_cast<std::ptrdiff_t>(i));
				continue;
			}
			++i;
		}
		for (size_t i = 0; i < g_DashGhosts.size();)
		{
			g_DashGhosts[i].life -= realDelta;
			if (g_DashGhosts[i].life <= 0.f)
			{
				g_DashGhosts.erase(g_DashGhosts.begin() + static_cast<std::ptrdiff_t>(i));
				continue;
			}
			++i;
		}
		for (size_t i = 0; i < g_FloatingTexts.size();)
		{
			FloatingText& text = g_FloatingTexts[i];
			text.life -= realDelta;
			if (text.life <= 0.f)
			{
				g_FloatingTexts.erase(g_FloatingTexts.begin() + static_cast<std::ptrdiff_t>(i));
				continue;
			}
			text.height += text.vy * realDelta;
			text.vy -= 95.f * realDelta;
			++i;
		}
		for (size_t i = 0; i < g_SlashArcs.size();)
		{
			g_SlashArcs[i].life -= realDelta;
			if (g_SlashArcs[i].life <= 0.f)
			{
				g_SlashArcs.erase(g_SlashArcs.begin() + static_cast<std::ptrdiff_t>(i));
				continue;
			}
			++i;
		}
		for (size_t i = 0; i < g_Scorches.size();)
		{
			g_Scorches[i].life -= realDelta;
			if (g_Scorches[i].life <= 0.f)
			{
				g_Scorches.erase(g_Scorches.begin() + static_cast<std::ptrdiff_t>(i));
				continue;
			}
			++i;
		}
		for (size_t i = 0; i < g_ShellCasings.size();)
		{
			ShellCasing& shell = g_ShellCasings[i];
			shell.life -= realDelta;
			if (shell.life <= 0.f)
			{
				g_ShellCasings.erase(g_ShellCasings.begin() + static_cast<std::ptrdiff_t>(i));
				continue;
			}
			shell.position.x += shell.velocity.x * realDelta;
			shell.position.z += shell.velocity.z * realDelta;
			shell.height = std::max(1.f, shell.height + shell.verticalVelocity * realDelta * 14.f);
			shell.verticalVelocity -= 24.f * realDelta;
			if (shell.height <= 1.2f && shell.verticalVelocity < 0.f)
			{
				shell.verticalVelocity = -shell.verticalVelocity * 0.35f;
				shell.velocity.x *= 0.55f;
				shell.velocity.z *= 0.55f;
			}
			++i;
		}
		if (g_PlayerActor != NULL)
		{
			Vec2 magnetTarget = GetActorPosition(g_PlayerActor);
			for (size_t i = 0; i < g_MagneticOrbs.size();)
			{
				MagneticOrb& orb = g_MagneticOrbs[i];
				orb.life -= realDelta;
				if (orb.life <= 0.f)
				{
					g_MagneticOrbs.erase(g_MagneticOrbs.begin() + static_cast<std::ptrdiff_t>(i));
					continue;
				}
				if (orb.delay > 0.f)
				{
					orb.delay -= realDelta;
					orb.position.x += orb.velocity.x * realDelta;
					orb.position.z += orb.velocity.z * realDelta;
					orb.velocity.x *= std::max(0.f, 1.f - 4.5f * realDelta);
					orb.velocity.z *= std::max(0.f, 1.f - 4.5f * realDelta);
					orb.height = 14.f + sinf(orb.delay * 12.f) * 8.f;
				}
				else
				{
					Vec2 toPlayer = {magnetTarget.x - orb.position.x, magnetTarget.z - orb.position.z};
					float dist = Length(toPlayer);
					if (dist <= 0.85f)
					{
						g_Overcharge = std::min(100.f, g_Overcharge + orb.overchargeValue);
						if (orb.expValue > 0)
						{
							GainExperience(orb.expValue);
						}
						SpawnParticle(magnetTarget, 22.f, {0.f, 0.f}, 1.5f, 0.20f, 5.f, orb.red, orb.green, orb.blue);
						g_MagneticOrbs.erase(g_MagneticOrbs.begin() + static_cast<std::ptrdiff_t>(i));
						continue;
					}
					Vec2 pull = Normalize(toPlayer);
					float pullSpeed = 16.f + (1.f / std::max(0.4f, dist)) * 6.f;
					orb.position.x += pull.x * pullSpeed * realDelta;
					orb.position.z += pull.z * pullSpeed * realDelta;
					orb.height = 18.f;
				}
				++i;
			}
		}
		g_WorldTime += deltaTime;
		Vec2 playerSite = GetActorPosition(g_PlayerActor);
		static int lastTown = -2;
		int town = g_World.TownAt({playerSite.x, playerSite.z});
		size_t siteIndex = 0;
		for (const auto& site : g_World.episodeSites)
		{
			if (Distance(playerSite, Site(site.first.c_str())) < 3.f)
			{
				VisitSite(site.first, siteIndex, playerSite);
			}
			++siteIndex;
		}
		if (town >= 0 && town != lastTown)
		{
			SaveJourney();
		}
		lastTown = town;
		{
			ScopedPerformanceStage simulationStage(g_PerformanceProfiler, PERFORMANCE_STAGE_WORLD_SIMULATION);
			g_World.Update(deltaTime, g_WorldTime);
			if (g_Trip.walking && !g_World.npcs[Patient()].traveling)
			{
				g_Trip.walking = false;
				g_Trip.arrived = true;
				for (size_t i = 1; i < g_World.npcs.size(); ++i)
				{
					if (i != Patient() && !g_World.npcs[i].courier &&
					    g_World.npcs[i].home == g_World.towns[0].id)
					{
						Vec2 clinic = GetActorPosition(g_ExchangeActor);
						if (SendWalker(i, {clinic.x + 1.f, clinic.z}))
						{
							break;
						}
					}
				}
				auto p = GetActorPosition(g_ExchangeActor);
				g_World.RecordEvent("patient_returned",
				                    "나루터 구호등 아래에서 운반원이 치료를 받았습니다.",
				                    {p.x, p.z},
				                    g_WorldTime);
				SaveJourney();
			}
			for (size_t i = 0; i < g_World.npcs.size(); ++i)
			{
				SetActorPosition(g_NpcActors[i], {g_World.npcs[i].position.x, g_World.npcs[i].position.z});
			}
		}
		g_MessageTimer = std::max(0.f, g_MessageTimer - deltaTime);
		g_AttackCooldown = std::max(0.f, g_AttackCooldown - deltaTime);
		g_AttackEffectTimer = std::max(0.f, g_AttackEffectTimer - deltaTime);
		g_MeleeCooldown = std::max(0.f, g_MeleeCooldown - deltaTime);
		g_DodgeTimer = std::max(0.f, g_DodgeTimer - deltaTime);
		g_DodgeCooldown = std::max(0.f, g_DodgeCooldown - deltaTime);
		g_DashEmpowerTimer = std::max(0.f, g_DashEmpowerTimer - deltaTime);
		g_CombatFaceTimer = std::max(0.f, g_CombatFaceTimer - realDelta);
		g_PlayerRecoilTimer = std::max(0.f, g_PlayerRecoilTimer - realDelta);
		g_PlayerInvulnerabilityTimer = std::max(0.f, g_PlayerInvulnerabilityTimer - deltaTime);
		g_PlayerHitFlash = std::max(0.f, g_PlayerHitFlash - deltaTime * 2.6f);
		if (g_ComboTimer > 0.f)
		{
			g_ComboTimer = std::max(0.f, g_ComboTimer - realDelta);
			if (g_ComboTimer <= 0.f)
			{
				g_ComboHits = 0;
			}
		}
		else
		{
			g_Overcharge = std::max(0.f, g_Overcharge - realDelta * 14.f);
		}
		if (g_PlayerDisplayHealth > g_PlayerStats.health)
		{
			g_PlayerDisplayHealth =
			    std::max(g_PlayerStats.health, g_PlayerDisplayHealth - g_PlayerStats.maxHealth * 0.42f * deltaTime);
		}
		else
		{
			g_PlayerDisplayHealth = g_PlayerStats.health;
		}

		if (g_DodgeRequested)
		{
			TryDodge();
		}
		g_DodgeRequested = false;

		if (g_MeleeRequested)
		{
			TryMeleeSlash();
		}
		g_MeleeRequested = false;

		{
			ScopedPerformanceStage enemyAiStage(g_PerformanceProfiler, PERFORMANCE_STAGE_ENEMY_AI);
			UpdateCoreSkills(deltaTime);
			UpdateEnemies(deltaTime);
		}

		Vec2 direction = {0.f, 0.f};
		if (g_KeyDown['w'])
		{
			direction.x -= 1.f;
			direction.z -= 1.f;
		}
		if (g_KeyDown['s'])
		{
			direction.x += 1.f;
			direction.z += 1.f;
		}
		if (g_KeyDown['a'])
		{
			direction.x -= 1.f;
			direction.z += 1.f;
		}
		if (g_KeyDown['d'])
		{
			direction.x += 1.f;
			direction.z -= 1.f;
		}
		float inputLength = Length(direction);

		if (inputLength > 0.f && g_DodgeTimer <= 0.f)
		{
			direction.x /= inputLength;
			direction.z /= inputLength;
			if (g_CombatFaceTimer <= 0.f && !g_LeftMouseDown)
			{
				g_PlayerFacing = direction;
			}
		}
		if ((g_LeftMouseDown || g_CombatFaceTimer > 0.f) && g_MouseAimActive && g_DodgeTimer <= 0.f)
		{
			g_PlayerFacing = GetAimDirection();
		}

		if (g_DodgeTimer > 0.f)
		{
			g_PlayerVelocity = {g_DodgeDirection.x * DODGE_SPEED, g_DodgeDirection.z * DODGE_SPEED};
			g_DashGhostTimer -= deltaTime;
			if (g_DashGhostTimer <= 0.f && g_PlayerActor != NULL)
			{
				g_DashGhostTimer = 0.032f;
				if (g_DashGhosts.size() >= 16)
				{
					g_DashGhosts.erase(g_DashGhosts.begin());
				}
				g_DashGhosts.push_back({GetActorPosition(g_PlayerActor),
				                        1,
				                        g_DodgeDirection.x - g_DodgeDirection.z < 0.f,
				                        0.22f,
				                        0.22f});
			}
		}
		else
		{
			float overchargeSpeed = g_Overcharge >= 50.f ? 1.12f : 1.f;
			float movementSpeed = (g_WalkMode ? 1.6f : g_PlayerStats.moveSpeed * overchargeSpeed) *
			                      (g_PlayerSlow > 0.f ? 0.5f : 1.f);
			Vec2 targetVelocity = {direction.x * movementSpeed, direction.z * movementSpeed};
			float response = inputLength > 0.f ? PLAYER_ACCELERATION_RESPONSE : PLAYER_DECELERATION_RESPONSE;
			float velocityBlend = 1.f - expf(-response * deltaTime);
			g_PlayerVelocity.x += (targetVelocity.x - g_PlayerVelocity.x) * velocityBlend;
			g_PlayerVelocity.z += (targetVelocity.z - g_PlayerVelocity.z) * velocityBlend;
			if (inputLength > 0.f && !g_WalkMode)
			{
				g_DustTimer -= deltaTime;
				if (g_DustTimer <= 0.f && g_PlayerActor != NULL)
				{
					g_DustTimer = 0.14f;
					Vec2 foot = GetActorPosition(g_PlayerActor);
					SpawnParticle(
					    foot, 3.f, {-direction.x * 0.9f, -direction.z * 0.9f}, 0.6f, 0.28f, 3.5f, 0.42f, 0.52f, 0.56f);
				}
			}
		}

		if (Length(g_PlayerVelocity) < 0.015f)
		{
			g_PlayerVelocity = {0.f, 0.f};
		}

		g_PlayerMoving = Length(g_PlayerVelocity) > 0.08f;

		if (g_PlayerMoving)
		{
			Vec2 playerPosition = GetActorPosition(g_PlayerActor);
			Vec2 nextX = {playerPosition.x + g_PlayerVelocity.x * deltaTime, playerPosition.z};

			if (IsGroundPositionWalkable(nextX))
			{
				playerPosition = nextX;
			}
			else
			{
				g_PlayerVelocity.x = 0.f;
			}

			Vec2 nextZ = {playerPosition.x, playerPosition.z + g_PlayerVelocity.z * deltaTime};

			if (IsGroundPositionWalkable(nextZ))
			{
				playerPosition = nextZ;
			}
			else
			{
				g_PlayerVelocity.z = 0.f;
			}

			SetActorPosition(g_PlayerActor, playerPosition);
		}

		Vec2 playerPosition = GetActorPosition(g_PlayerActor);
		if (Distance(playerPosition, g_LastMapRevealPos) >= 1.5f)
		{
			g_TacticalMap.RevealArea({playerPosition.x, playerPosition.z}, 24.f);
			g_LastMapRevealPos = playerPosition;
		}
		if (g_HasCustomPin && Distance(playerPosition, g_CustomPin) <= 4.f)
		{
			g_HasCustomPin = false;
			SetMessage(L"목적지 핀에 도착했습니다.", 3.f);
		}
		// Zone-adaptive procedural BGM (Boss -> Reclaimed Settlement -> Frontier Wasteland)
		BgmMood desiredBgm = BGM_WASTELAND;
		bool bossNearby = false;
		for (size_t i = 0; i < g_Enemies.size() && i < g_EnemyActors.size(); ++i)
		{
			if (g_Enemies[i].alive && g_Enemies[i].archetype == ENEMY_ALPHA &&
			    Distance(playerPosition, GetActorPosition(g_EnemyActors[i])) <= 19.f)
			{
				bossNearby = true;
				break;
			}
		}
		if (bossNearby)
		{
			desiredBgm = BGM_BOSS;
		}
		else
		{
			int townNow = g_World.TownAt({playerPosition.x, playerPosition.z});
			if (townNow >= 0 && townNow < 5 && g_TownReclaimed[townNow])
			{
				desiredBgm = BGM_SETTLEMENT;
			}
		}
		g_AudioEngine.UpdateBgm(desiredBgm, realDelta);
		UpdateExplorationAndModules(realDelta, playerPosition);
		if (g_ShowWorldMap)
		{
			if (inputLength > 0.f && !g_MapDragging)
			{
				g_MapFollowPlayer = true;
			}
			if (g_MapFollowPlayer && !g_MapDragging)
			{
				float mapFollowBlend = 1.f - expf(-8.f * realDelta);
				g_MapFocus.x += (playerPosition.x - g_MapFocus.x) * mapFollowBlend;
				g_MapFocus.z += (playerPosition.z - g_MapFocus.z) * mapFollowBlend;
			}
			float targetOpacity = (g_PlayerMoving || inputLength > 0.f) ? 0.36f : 0.92f;
			float opacityBlend = 1.f - expf(-9.5f * realDelta);
			g_MapOpacity += (targetOpacity - g_MapOpacity) * opacityBlend;
		}
		else
		{
			g_MapOpacity = 0.92f;
		}
		float cameraBlend = 1.f - expf(-CAMERA_FOLLOW_RESPONSE * deltaTime);
		g_CameraPosition.x += (playerPosition.x - g_CameraPosition.x) * cameraBlend;
		g_CameraPosition.z += (playerPosition.z - g_CameraPosition.z) * cameraBlend;

		if (!g_ShowWorldMap && (g_AttackRequested || g_KeyDown[' '] || g_LeftMouseDown))
		{
			TryAttack();
		}
		g_AttackRequested = false;

		{
			ScopedPerformanceStage projectileStage(g_PerformanceProfiler,
			                                       PERFORMANCE_STAGE_PROJECTILE_UPDATE);
			UpdateProjectiles(deltaTime);
			Vec2 currentPlayerPos = GetActorPosition(g_PlayerActor);
			for (size_t i = 0; i < g_EnemyProjectiles.size();)
			{
				EnemyProjectile& bolt = g_EnemyProjectiles[i];
				Vec2 next = {bolt.position.x + bolt.velocity.x * deltaTime,
				             bolt.position.z + bolt.velocity.z * deltaTime};
				bolt.life -= deltaTime;
				float hitFrac = 0.f;
				bool hitPlayer =
				    FindSegmentCircleHitFraction(bolt.position, next, currentPlayerPos, bolt.radius, &hitFrac);
				bool expired = bolt.life <= 0.f || fabsf(next.x) > WORLD_HALF_EXTENT ||
				               fabsf(next.z) > WORLD_HALF_EXTENT;
				if (hitPlayer)
				{
					Vec2 impactPos = {bolt.position.x + (next.x - bolt.position.x) * hitFrac,
					                  bolt.position.z + (next.z - bolt.position.z) * hitFrac};
					SpawnBurst(impactPos, 20.f, 10, 5.f, 4.5f, 0.30f, bolt.red, bolt.green, bolt.blue, true);
					if (bolt.leavesField && bolt.ownerIndex < g_Enemies.size())
					{
						g_Enemies[bolt.ownerIndex].fieldCenter = impactPos;
						g_Enemies[bolt.ownerIndex].fieldTime = 2.2f;
					}
					DamagePlayer(bolt.damage, L"적의 플라즈마 포탄에 맞았습니다.");
					g_EnemyProjectiles.erase(g_EnemyProjectiles.begin() + static_cast<std::ptrdiff_t>(i));
					continue;
				}
				if (expired)
				{
					SpawnBurst(next, 16.f, 7, 3.8f, 3.8f, 0.28f, bolt.red, bolt.green, bolt.blue, bolt.leavesField);
					if (bolt.leavesField && bolt.ownerIndex < g_Enemies.size())
					{
						g_Enemies[bolt.ownerIndex].fieldCenter = next;
						g_Enemies[bolt.ownerIndex].fieldTime = 2.2f;
					}
					g_EnemyProjectiles.erase(g_EnemyProjectiles.begin() + static_cast<std::ptrdiff_t>(i));
					continue;
				}
				bolt.position = next;
				++i;
			}
		}

		{
			ScopedPerformanceStage actorSyncStage(g_PerformanceProfiler, PERFORMANCE_STAGE_ACTOR_SYNC);
			SyncSceneActors();
		}

		{
			ScopedPerformanceStage monitoringStage(g_PerformanceProfiler,
			                                       PERFORMANCE_STAGE_MONITORING_SNAPSHOT);
			UpdateMonitoring(deltaTime);
		}
	}

	void Idle()
	{
		int currentTime = glutGet(GLUT_ELAPSED_TIME);
		float deltaTime = (currentTime - g_LastTimeMs) / 1000.f;
		g_LastTimeMs = currentTime;
		deltaTime = std::min(deltaTime, 0.05f);
		Update(deltaTime);
		if (g_ResourceSmokeTest)
		{
			// Hidden smoke-test windows do not receive normal expose events.
			RenderScene();
		}
		else
		{
			glutPostRedisplay();
		}
	}

#include "JourneySave.inl"

	void KeyDown(unsigned char key, int, int)
	{
		key = static_cast<unsigned char>(tolower(key));
		if (g_Title)
		{
			if (key == '2' && g_HasSave && !g_ConfirmNew)
			{
				g_ConfirmNew = true;
				g_Message = L"이전 기록을 교체합니다. 2를 다시 누르면 새 항로를 시작합니다.";
				return;
			}
			if (key == '2' || (key == '1' && g_HasSave && LoadJourney()))
			{
				g_Title = false;
				SaveJourney();
				g_KeyDown[key] = true;
			}
			else if (key == 27)
			{
				glutLeaveMainLoop();
			}
			return;
		}
		if (!g_Talk.open && !g_ShowWorldMap && !g_Journal &&
		    (((key == 'i' || key == 9) && !g_KeyDown[key]) || (g_InventoryOpen && key == 27)))
		{
			g_InventoryOpen = !g_InventoryOpen;
			g_LeftMouseDown = false;
			g_KeyDown[key] = true;
			return;
		}
		if (g_InventoryOpen)
		{
			if (!g_KeyDown[key])
			{
				if (key == 'w')
				{
					g_SelectedItem = (g_SelectedItem + ITEM_COUNT - 1) % ITEM_COUNT;
				}
				else if (key == 's')
				{
					g_SelectedItem = (g_SelectedItem + 1) % ITEM_COUNT;
				}
				else if (key == 'e' && ITEM_CATALOG[g_SelectedItem].consumable)
				{
					if (UseConsumable(static_cast<ItemId>(g_SelectedItem)))
					{
						SaveJourney();
					}
				}
				else if (key == 'q')
				{
					g_InventoryTab = 1 - g_InventoryTab;
				}
				else if (key >= '1' && key <= '6')
				{
					bool ok = (g_InventoryTab == 0) ? TryCraftRecipe(key - '1') : TryCraftOrToggleModule(key - '1');
					if (ok)
					{
						SaveJourney();
					}
				}
			}
			g_KeyDown[key] = true;
			return;
		}
		if (!g_Talk.open && !g_ShowWorldMap && !g_PauseMenuOpen && !g_EndingChoiceOpen && !g_EndingReportOpen &&
		    ((key == 'n' && !g_KeyDown[key]) || (g_Journal && key == 27)))
		{
			g_Journal = !g_Journal;
			g_KeyDown[key] = true;
			return;
		}
		if (g_Journal)
		{
			if (!g_KeyDown[key] && key >= '1' && key <= '3')
			{
				g_JournalTab = key - '1';
			}
			g_KeyDown[key] = true;
			return;
		}
		if (g_Talk.open)
		{
			if (!g_KeyDown[key])
			{
				if (g_Choice == 1 && (key == '1' || key == '2'))
				{
					g_Choice = 0;
					RecoverManifest(key == '2');
				}
				else if (g_Choice == 2 && key == '1')
				{
					g_World.TellNpc(0);
					g_Trip.told = true;
					g_Choice = 0;
					g_Talk.question.clear();
					g_Talk.line = L"한서윤이 명부를 꼭 쥔다. ‘열일곱 번째 이름, 한 번만 더 읽어 주세요.’";
					SaveJourney();
				}
				else if (g_Choice == 3 && key == '1')
				{
					g_Choice = 0;
					g_Talk.open = false;
					g_InventoryOpen = true;
				}
				else if (g_Talk.routing && (key == '1' || key == '2'))
				{
					RouteSignal(key == '2');
					SaveJourney();
				}
				else if (key == '1' && !g_Talk.question.empty())
				{
					g_Talk.line = g_Talk.answer;
					g_Talk.question.clear();
				}
				else if (key == 'e' || key == 27)
				{
					g_Choice = 0;
					g_Talk.open = false;
					SaveJourney();
				}
			}
			g_KeyDown[key] = true;
			return;
		}
		if (g_EndingReportOpen)
		{
			if (!g_KeyDown[key] && (key == 27 || key == 13 || key == ' '))
			{
				g_EndingReportOpen = false;
			}
			g_KeyDown[key] = true;
			return;
		}
		if (g_EndingChoiceOpen)
		{
			if (!g_KeyDown[key])
			{
				if (key == 'w')
				{
					g_EndingChoiceSelected = (g_EndingChoiceSelected + 2) % 3;
				}
				else if (key == 's')
				{
					g_EndingChoiceSelected = (g_EndingChoiceSelected + 1) % 3;
				}
				else if (key == 13 || key == 'e')
				{
					SelectEndingBranch(g_EndingChoiceSelected + 1);
				}
				else if (key >= '1' && key <= '3')
				{
					SelectEndingBranch(key - '0');
				}
			}
			g_KeyDown[key] = true;
			return;
		}
		if (g_PauseMenuOpen)
		{
			if (!g_KeyDown[key])
			{
				if (key == 27)
				{
					if (g_ShowControlsOverlay)
					{
						g_ShowControlsOverlay = false;
					}
					else
					{
						g_PauseMenuOpen = false;
					}
				}
				else if (g_ShowControlsOverlay)
				{
					if (key == '3' || key == 13 || key == ' ')
					{
						g_ShowControlsOverlay = false;
					}
				}
				else if (key == 'w')
				{
					g_PauseSelected = (g_PauseSelected + 4) % 5;
				}
				else if (key == 's')
				{
					g_PauseSelected = (g_PauseSelected + 1) % 5;
				}
				else if (key == 13 || key == 'e')
				{
					ExecutePauseMenuAction(g_PauseSelected);
				}
				else if (key >= '1' && key <= '5')
				{
					ExecutePauseMenuAction(key - '1');
				}
			}
			g_KeyDown[key] = true;
			return;
		}
		if (key == 27)
		{
			if (g_ShowWorldMap)
			{
				g_ShowWorldMap = false;
				return;
			}
			g_PauseMenuOpen = true;
			g_ShowControlsOverlay = false;
			g_PauseSelected = 0;
			g_LeftMouseDown = false;
			return;
		}
		if (g_ShowWorldMap && key != 'm' && key != 't' && key != 'w' && key != 'a' && key != 's' &&
		    key != 'd' && key != 'q' && key != 'r' && key != 'b')
		{
			return;
		}
		if (key == 'b' && !g_KeyDown[key])
		{
			g_AudioEngine.ToggleBgmMuted();
			SetMessage(g_AudioEngine.IsBgmMuted() ? L"배경음을 음소거했습니다. ([B] 다시 켜기)"
			                                      : L"배경음을 켰습니다.",
			           3.f);
		}
		if (key == 'x' && !g_KeyDown[key] && !g_ShowWorldMap && g_PlayerActor != NULL)
		{
			Vec2 playerPos = GetActorPosition(g_PlayerActor);
			bool nearReclaimedGrace = false;
			for (int t = 0; t < 5; ++t)
			{
				if (g_TownReclaimed[t] && g_GraceActors[t] != NULL &&
				    Distance(playerPos, GetActorPosition(g_GraceActors[t])) <= 3.8f)
				{
					nearReclaimedGrace = true;
					break;
				}
			}
			if (nearReclaimedGrace)
			{
				PerformCommanderExchange();
			}
			else
			{
				SetMessage(L"지휘관 등가교환 [X]는 개척된 거점의 중앙 봉화 앞에서 진행할 수 있습니다.", 3.5f);
			}
		}
		if (key == 'f' && !g_KeyDown[key])
		{
			CastCoreSkill();
		}
		if (key == 'e' && !g_KeyDown[key] && !g_ShowWorldMap)
		{
			TryInteract();
		}
		if (key == ' ' && !g_KeyDown[key])
		{
			g_AttackRequested = true;
		}
		if (key == 'q' && !g_KeyDown[key])
		{
			g_DodgeRequested = true;
		}
		if (key == 'v' && !g_KeyDown[key])
		{
			g_MeleeRequested = true;
		}
		if (key == 'h' && !g_KeyDown[key])
		{
			UseConsumable(ITEM_NANO_MEDKIT);
		}
		if (key == 'g' && !g_KeyDown[key])
		{
			UseConsumable(ITEM_OVERDRIVE_AMP);
		}
		if (key >= '1' && key <= '4' && !g_KeyDown[key])
		{
			SelectCoreAbility(static_cast<CoreAbility>(CORE_ABILITY_PIERCE + key - '1'));
		}
		g_KeyDown[key] = true;
		if (key == 'r')
		{
			g_WalkMode = !g_WalkMode;
		}
		if (key == 't')
		{
			g_TrackBoss = !g_TrackBoss;
		}
		if (key == 'm')
		{
			g_ShowWorldMap = !g_ShowWorldMap;
			g_AttackRequested = false;
			g_DodgeRequested = false;
			g_KeyDown[' '] = false;
			g_MapDragging = false;
			if (g_ShowWorldMap && g_PlayerActor != NULL)
			{
				Vec2 pos = GetActorPosition(g_PlayerActor);
				g_MapZoom = 2.2f;
				g_MapFocus = {pos.x, pos.z};
				g_MapFollowPlayer = true;
				g_MapOpacity = 0.92f;
			}
			else
			{
				g_MapZoom = 1.f;
				g_MapFocus = {0.f, 0.f};
				g_MapFollowPlayer = true;
			}
		}
		if (key == 'j' && g_WorldTime - g_PlayerJumpStart >= 1.333f)
		{
			g_PlayerJumpStart = g_WorldTime;
		}
	}

	void KeyUp(unsigned char key, int, int)
	{
		g_KeyDown[static_cast<unsigned char>(tolower(key))] = false;
	}

	void MapMouseButton(int button, int state, int x, int y)
	{
		g_MouseX = x;
		g_MouseY = y;
		if (g_EndingReportOpen)
		{
			g_LeftMouseDown = false;
			if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
			{
				g_EndingReportOpen = false;
			}
			return;
		}
		if (g_EndingChoiceOpen)
		{
			g_LeftMouseDown = false;
			if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
			{
				float fx = static_cast<float>(x);
				float fy = static_cast<float>(y);
				for (int i = 0; i < 3; ++i)
				{
					if (PointInRect(fx, fy, g_EndingChoiceRects[i]))
					{
						SelectEndingBranch(i + 1);
						return;
					}
				}
			}
			return;
		}
		if (g_PauseMenuOpen)
		{
			g_LeftMouseDown = false;
			if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
			{
				if (g_ShowControlsOverlay)
				{
					g_ShowControlsOverlay = false;
					return;
				}
				float fx = static_cast<float>(x);
				float fy = static_cast<float>(y);
				for (int i = 0; i < 5; ++i)
				{
					if (PointInRect(fx, fy, g_PauseBtnRects[i]))
					{
						ExecutePauseMenuAction(i);
						return;
					}
				}
			}
			return;
		}
		if (g_Title)
		{
			g_LeftMouseDown = false;
			if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
			{
				float fx = static_cast<float>(x);
				float fy = static_cast<float>(y);
				if (PointInRect(fx, fy, g_TitleContinueRect) && g_HasSave && LoadJourney())
				{
					g_Title = false;
					SaveJourney();
				}
				else if (PointInRect(fx, fy, g_TitleNewRect))
				{
					g_Title = false;
					SaveJourney();
				}
			}
			return;
		}
		if (g_Journal)
		{
			g_LeftMouseDown = false;
			if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
			{
				float fx = static_cast<float>(x);
				float fy = static_cast<float>(y);
				for (int t = 0; t < 3; ++t)
				{
					if (PointInRect(fx, fy, g_JournalTabRects[t]))
					{
						g_JournalTab = t;
						return;
					}
				}
			}
			return;
		}
		if (g_Talk.open)
		{
			g_LeftMouseDown = false;
			if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
			{
				float fx = static_cast<float>(x);
				float fy = static_cast<float>(y);
				if (PointInRect(fx, fy, g_TalkChoiceRects[0]))
				{
					KeyDown('1', x, y);
					KeyUp('1', x, y);
					return;
				}
				if (PointInRect(fx, fy, g_TalkChoiceRects[1]))
				{
					unsigned char k = (g_Choice == 2) ? 'e' : '2';
					KeyDown(k, x, y);
					KeyUp(k, x, y);
					return;
				}
				if (PointInRect(fx, fy, g_TalkCloseRect))
				{
					KeyDown('e', x, y);
					KeyUp('e', x, y);
					return;
				}
			}
			return;
		}
		if (g_InventoryOpen)
		{
			g_LeftMouseDown = false;
			if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
			{
				float fx = static_cast<float>(x);
				float fy = static_cast<float>(y);
				for (int t = 0; t < 2; ++t)
				{
					if (PointInRect(fx, fy, g_InvTabRects[t]))
					{
						g_InventoryTab = t;
						return;
					}
				}
				for (int i = 0; i < ITEM_COUNT; ++i)
				{
					if (PointInRect(fx, fy, g_ItemRowRects[i]))
					{
						g_SelectedItem = i;
						return;
					}
				}
				if (PointInRect(fx, fy, g_UseItemBtnRect) && ITEM_CATALOG[g_SelectedItem].consumable)
				{
					if (UseConsumable(static_cast<ItemId>(g_SelectedItem)))
					{
						SaveJourney();
					}
					return;
				}
				if (g_InventoryTab == 0)
				{
					for (int r = 0; r < 6; ++r)
					{
						if (PointInRect(fx, fy, g_RecipeRowRects[r]))
						{
							if (TryCraftRecipe(r))
							{
								SaveJourney();
							}
							return;
						}
					}
				}
				else
				{
					for (int m = 0; m < TACTICAL_MODULE_COUNT; ++m)
					{
						if (PointInRect(fx, fy, g_ModuleRowRects[m]))
						{
							if (TryCraftOrToggleModule(m))
							{
								SaveJourney();
							}
							return;
						}
					}
				}
			}
			return;
		}
		if (g_ShowWorldMap)
		{
			float mapLeft = 58.f;
			float mapTop = 102.f;
			float mapW = static_cast<float>(g_WindowWidth) - 116.f;
			float mapH = static_cast<float>(g_WindowHeight) - 230.f;
			bool insideMap = (x >= mapLeft && x <= mapLeft + mapW && y >= mapTop && y <= mapTop + mapH);
			if (button == GLUT_LEFT_BUTTON)
			{
				if (state == GLUT_DOWN)
				{
					g_MapDragging = true;
					g_MapClickDownX = x;
					g_MapClickDownY = y;
					g_MapMouseX = x;
					g_MapMouseY = y;
				}
				else
				{
					g_MapDragging = false;
					int dragDist = abs(x - g_MapClickDownX) + abs(y - g_MapClickDownY);
					if (dragDist < 8 && insideMap)
					{
						WorldPoint clicked = g_TacticalMap.ScreenToWorldOnMap(
						    static_cast<float>(x),
						    static_cast<float>(y),
						    mapLeft,
						    mapTop,
						    mapW,
						    mapH,
						    g_MapFocus,
						    g_MapZoom);
						int bestTown = -1;
						float bestDist = 20.f;
						for (size_t t = 0; t < g_World.towns.size() && t < 5; ++t)
						{
							if (!g_TownReclaimed[t])
							{
								continue;
							}
							float d = WorldDistance(clicked, g_World.towns[t].center);
							if (d < bestDist)
							{
								bestDist = d;
								bestTown = static_cast<int>(t);
							}
						}
						if (bestTown >= 0)
						{
							TryFastTravelToTown(bestTown);
						}
					}
				}
				return;
			}
			if (button == GLUT_RIGHT_BUTTON && state == GLUT_DOWN && insideMap)
			{
				WorldPoint clicked = g_TacticalMap.ScreenToWorldOnMap(static_cast<float>(x),
				                                                      static_cast<float>(y),
				                                                      mapLeft,
				                                                      mapTop,
				                                                      mapW,
				                                                      mapH,
				                                                      g_MapFocus,
				                                                      g_MapZoom);
				Vec2 pinPos = {clicked.x, clicked.z};
				if (g_HasCustomPin && Distance(pinPos, g_CustomPin) < 14.f)
				{
					g_HasCustomPin = false;
					SetMessage(L"사용자 목적지 핀을 해제했습니다.", 3.f);
				}
				else
				{
					g_HasCustomPin = true;
					g_CustomPin = pinPos;
					g_TrackBoss = false;
					SetMessage(L"목적지 핀을 설정했습니다. 화면 가장자리 화살표가 안내합니다.", 3.5f);
				}
				return;
			}
			return;
		}
		if (g_Title || g_Journal || g_Talk.open || g_ShowWorldMap)
		{
			g_LeftMouseDown = false;
			return;
		}
		g_MouseAimActive = true;
		if (button == GLUT_LEFT_BUTTON)
		{
			g_LeftMouseDown = (state == GLUT_DOWN);
			if (state == GLUT_DOWN)
			{
				g_AttackRequested = true;
			}
		}
		else if (button == GLUT_RIGHT_BUTTON && state == GLUT_DOWN)
		{
			g_MeleeRequested = true;
		}
	}

	void SpecialKeyDown(int key, int, int)
	{
		if (g_Title || g_Journal || g_Talk.open || g_InventoryOpen || g_PauseMenuOpen || g_EndingChoiceOpen ||
		    g_EndingReportOpen)
		{
			return;
		}
		if (key == GLUT_KEY_SHIFT_L || key == GLUT_KEY_SHIFT_R)
		{
			g_DodgeRequested = true;
		}
	}

	void MapMouseMotion(int x, int y)
	{
		g_MouseX = x;
		g_MouseY = y;
		if (g_ShowWorldMap)
		{
			if (!g_MapDragging)
			{
				return;
			}
			g_MapFollowPlayer = false;
			float mapHeight = std::max(100.f, static_cast<float>(g_WindowHeight) - 230.f);
			WorldPoint worldSpan = g_TacticalMap.WorldSpan();
			float dr = -(x - g_MapMouseX) * (worldSpan.x / (mapHeight * g_MapZoom));
			float dd = -(y - g_MapMouseY) * (worldSpan.z / (mapHeight * g_MapZoom));
			const float invSqrt2 = 0.70710678f;
			g_MapFocus.x =
			    std::max(g_World.minimum.x, std::min(g_World.maximum.x, g_MapFocus.x + (dd + dr) * invSqrt2));
			g_MapFocus.z =
			    std::max(g_World.minimum.z, std::min(g_World.maximum.z, g_MapFocus.z + (dd - dr) * invSqrt2));
			g_MapMouseX = x;
			g_MapMouseY = y;
			return;
		}
		g_MouseAimActive = true;
	}

	void MousePassiveMotion(int x, int y)
	{
		g_MouseX = x;
		g_MouseY = y;
		if (!g_ShowWorldMap && !g_Title && !g_Journal && !g_Talk.open)
		{
			g_MouseAimActive = true;
		}
	}

	void MapMouseWheel(int, int direction, int, int)
	{
		if (g_ShowWorldMap)
		{
			g_MapZoom = std::max(1.f, std::min(7.f, g_MapZoom * (direction > 0 ? 1.2f : 0.833333f)));
		}
	}

	bool ValidateRuntimeIntegration()
	{
		g_World.writeEventLog = false;
		// Exercise the actual death and respawn path, not a second implementation of it.
		DamageEnemy(0, 10000.f, CORE_ABILITY_NONE);
		bool died = !g_Enemies[0].alive;
		for (int attempt = 0; attempt < 8 && !g_Enemies[0].alive; ++attempt)
		{
			g_Enemies[0].respawnTimer = 0.f;
			UpdateEnemies(0.01f);
		}
		Vec2 respawn = GetActorPosition(g_EnemyActors[0]);
		bool respawned = g_Enemies[0].alive && Distance(respawn, PLAYER_START) >= 25.f;

		// Check a projectile against the imported animal actor's world position.
		Vec2 original = GetActorPosition(g_EnemyActors[1]);
		float health = g_Enemies[1].health;
		SetActorPosition(g_EnemyActors[1], {PLAYER_START.x + 2.5f, PLAYER_START.z});
		g_PlayerFacing = {1.f, 0.f};
		SpawnProjectile();
		for (int step = 0; step < 30; ++step)
		{
			UpdateProjectiles(0.02f);
		}
		bool projectileHit = g_Enemies[1].health < health;
		g_Enemies[1].health = health;
		g_Enemies[1].provoked = false;
		SetActorPosition(g_EnemyActors[1], original);

		// Preserve the complete tutorial chain after replacing the fixed NPC list.
		SetActorPosition(g_PlayerActor, GetActorPosition(g_NpcActors[0]));
		TryInteract();
		bool quest = g_Talk.open && g_Quest == QUEST_COLLECT_CORES;
		KeyDown('1', 0, 0);
		quest = quest && g_Talk.question.empty() && g_Talk.line == g_Talk.answer;
		KeyUp('1', 0, 0);
		KeyDown('e', 0, 0);
		KeyUp('e', 0, 0);
		for (int core = 0; core < 3; ++core)
		{
			SetActorPosition(g_PlayerActor, GetActorPosition(g_QuestCoreActors[core]));
			TryInteract();
		}
		quest = quest && g_Quest == QUEST_EXCHANGE_CORES;
		SetActorPosition(g_PlayerActor, GetActorPosition(g_ExchangeActor));
		TryInteract();
		quest = quest && g_Quest == QUEST_CLEANSE_LAKE;
		SetActorPosition(g_PlayerActor, GetActorPosition(g_PurifierActor));
		TryInteract();
		quest = quest && g_Quest == QUEST_RETURN_TO_ARCHIVIST;
		SetActorPosition(g_PlayerActor, GetActorPosition(g_NpcActors[0]));
		TryInteract();
		quest = quest && g_Talk.open && g_Quest == QUEST_COMPLETE;
		KeyDown('e', 0, 0);
		KeyUp('e', 0, 0);
		SetActorPosition(g_PlayerActor, GetActorPosition(g_PurifierActor));
		TryInteract();
		quest = quest && g_Signal == Signal::Module;
		g_Talk = {};
		SetActorPosition(g_PlayerActor, GetActorPosition(g_ExchangeActor));
		TryInteract();
		quest = quest && g_Talk.routing;
		KeyDown('1', 0, 0);
		KeyUp('1', 0, 0);
		g_Talk = {};
		g_PlayerStats.health = 1.f;
		TryInteract();
		quest = quest && g_Signal == Signal::Beacon && g_PlayerStats.health == g_PlayerStats.maxHealth;
		g_Talk = {};
		SetActorPosition(g_PlayerActor, Site("truck"));
		TryInteract();
		g_Talk = {};
		SetActorPosition(g_PlayerActor, Site("callbox"));
		TryInteract();
		quest = quest && g_Trip.walking && g_World.npcs[Patient()].traveling;
		g_Talk = {};
		SetActorPosition(g_PlayerActor, GetActorPosition(g_ExchangeActor));
		g_Signal = Signal::Module;
		TryInteract();
		KeyDown('2', 0, 0);
		KeyUp('2', 0, 0);
		g_Talk = {};
		SetActorPosition(g_PlayerActor, GetActorPosition(g_Receiver));
		TryInteract();
		KeyDown('2', 0, 0);
		KeyUp('2', 0, 0);
		quest = quest && g_Signal == Signal::Archived;
		g_Talk = {};
		SetActorPosition(g_PlayerActor, Site("tag"));
		TryInteract();
		auto antenna = Site("antenna");
		auto& field = g_Skills[CORE_ABILITY_STASIS];
		field.end = antenna;
		field.remaining = 2.1f;
		SetActorPosition(field.actor, antenna);
		UpdateCoreSkills(0.2f);
		quest = quest && g_Trip.decoded;
		g_VerifySave = true;
		SaveJourney();
		g_Trip.tag = false;
		bool restored = LoadJourney() && g_World.npcs[Patient()].traveling && g_Trip.decoded && g_Trip.tag &&
		                g_Trip.manifest && g_Signal == Signal::Archived &&
		                Distance(GetActorPosition(g_PlayerActor), Site("tag")) < 0.01f;
		g_VerifySave = false;
		std::cout << "[smoke] save_resume=" << restored << std::endl;
		quest = quest && restored;
		g_Talk = {};
		g_Signal = Signal::Silent;
		g_Receiver->SetActive(false);
		bool navigation = true;
		for (const auto& site : g_World.episodeSites)
		{
			navigation = navigation && !g_World.FindPath(site.second, g_World.start).empty() &&
			             !g_World.FindPath(g_World.start, site.second).empty();
		}
		for (const Vec2& core : CORE_POSITIONS)
		{
			WorldPoint point(core.x, core.z);
			navigation =
			    navigation && g_World.Walkable(point) && !g_World.FindPath(g_World.start, point).empty();
		}
		Vec2 tracked;
		std::wstring label;
		bool tracking = false;
		for (size_t i = 0; i < g_Enemies.size(); ++i)
		{
			if (g_Enemies[i].archetype != ENEMY_ALPHA)
			{
				continue;
			}
			Vec2 previous = GetActorPosition(g_EnemyActors[i]);
			Vec2 moved = {previous.x + 2.f, previous.z - 1.f};
			SetActorPosition(g_EnemyActors[i], moved);
			g_TrackBoss = true;
			tracking = GetTrackedObjective(tracked, label) && Distance(tracked, moved) < 0.01f;
			SetActorPosition(g_EnemyActors[i], previous);
			g_TrackBoss = false;
			break;
		}
		g_ShowWorldMap = true;
		g_AttackRequested = false;
		KeyDown(' ', 0, 0);
		KeyDown('f', 0, 0);
		bool pausedInput = !g_AttackRequested && g_SkillCooldown[CORE_ABILITY_STASIS] == 0.f;
		MapMouseWheel(0, 1, 0, 0);
		bool controls = g_MapZoom > 1.f && pausedInput;
		MapMouseButton(GLUT_LEFT_BUTTON, GLUT_DOWN, 400, 300);
		MapMouseMotion(420, 310);
		controls = controls && (fabsf(g_MapFocus.x) + fabsf(g_MapFocus.z) > 0.01f);
		MapMouseButton(GLUT_LEFT_BUTTON, GLUT_UP, 420, 310);
		g_ShowWorldMap = false;
		g_MapFocus = {0.f, 0.f};
		g_MapZoom = 1.f;
		Vec2 testOrigin = GetActorPosition(g_PlayerActor);
		Enemy savedEnemy = g_Enemies[1];
		Vec2 savedPosition = GetActorPosition(g_EnemyActors[1]);
		float savedHealth = g_PlayerStats.health;
		g_PlayerFacing = {1.f, 0.f};
		SetActorPosition(g_EnemyActors[1], {testOrigin.x + 2.f, testOrigin.z});
		bool skills = true;
		for (int i = 1; i < CORE_ABILITY_COUNT; ++i)
		{
			g_SelectedCoreAbility = static_cast<CoreAbility>(i);
			g_UnlockedCoreAbilities[i] = true;
			g_Enemies[1].health = 500.f;
			CastCoreSkill();
			float firstCooldown = g_SkillCooldown[i];
			CastCoreSkill();
			skills = skills && firstCooldown > 0.f && firstCooldown == g_SkillCooldown[i];
			UpdateCoreSkills(0.26f);
			if (i == CORE_ABILITY_STASIS)
			{
				skills = skills && g_Enemies[1].slowTimer > 0.f;
			}
			else
			{
				skills = skills && g_Enemies[1].health < 500.f;
			}
			g_UnlockedCoreAbilities[i] = false;
			g_Skills[i].remaining = 0.f;
			g_Skills[i].actor->SetActive(false);
		}
		for (float& cooldown : g_SkillCooldown)
		{
			cooldown = 0.f;
		}
		g_SelectedCoreAbility = CORE_ABILITY_NONE;
		g_Enemies[1] = savedEnemy;
		SetActorPosition(g_EnemyActors[1], savedPosition);
		g_PlayerStats.health = savedHealth;
		// Verify inventory add, crafting/upgrade and quick-use consumable loop
		int savedInv[ITEM_COUNT];
		int savedUpg[4];
		std::copy_n(g_Inventory, ITEM_COUNT, savedInv);
		std::copy_n(g_UpgradeLevels, 4, savedUpg);
		float savedAtk = g_PlayerStats.attackPower;
		AddItem(ITEM_ALLOY_SCRAP, 5, false);
		AddItem(ITEM_ENERGY_CELL, 3, false);
		bool craftOk = TryCraftRecipe(0) && TryCraftRecipe(2) && (g_PlayerStats.attackPower > savedAtk);
		g_PlayerStats.health = g_PlayerStats.maxHealth * 0.4f;
		bool useOk = UseConsumable(ITEM_NANO_MEDKIT) && (g_PlayerStats.health > g_PlayerStats.maxHealth * 0.9f);
		bool inventoryCrafting = craftOk && useOk;
		std::copy_n(savedInv, ITEM_COUNT, g_Inventory);
		std::copy_n(savedUpg, 4, g_UpgradeLevels);
		g_PlayerStats.attackPower = savedAtk;
		g_PlayerStats.health = g_PlayerStats.maxHealth;
		g_PlayerDisplayHealth = g_PlayerStats.maxHealth;

		bool font = g_FontRenderer.Measure(L"한글ABC", 18) > g_FontRenderer.Measure(L"ABC", 18);
		std::cout << "[smoke] death=" << died << " respawn=" << respawned
		          << " projectile_hit=" << projectileHit << " tutorial_chain=" << quest
		          << " quest_navigation=" << navigation << " live_boss_tracking=" << tracking
		          << " active_skills=" << skills << " map_controls=" << controls
		          << " inventory_crafting=" << inventoryCrafting << " korean_font=" << font << std::endl;
		g_Quest = QUEST_MEET_ARCHIVIST;
		g_CoreCount = 0;
		for (int core = 0; core < 3; ++core)
		{
			g_CoreCollected[core] = false;
			g_QuestCoreActors[core]->SetActive(true);
		}
		g_PlayerStats.experience = 0;
		g_PlayerFacing = {0.7071068f, 0.7071068f};
		SetActorPosition(g_PlayerActor, PLAYER_START);
		g_Particles.clear();
		g_BeamTrails.clear();
		g_DashGhosts.clear();
		g_FloatingTexts.clear();
		g_EnemyProjectiles.clear();
		g_SlashArcs.clear();
		g_Scorches.clear();
		g_ShellCasings.clear();
		g_MagneticOrbs.clear();
		g_LootToasts.clear();
		g_ComboHits = 0;
		g_ComboTimer = 0.f;
		g_Overcharge = 0.f;
		g_OverdriveTimer = 0.f;
		g_CombatFaceTimer = 0.f;
		g_ZoneBannerTimer = 0.f;
		g_LevelUpBannerTimer = 0.f;
		g_HealFlashTimer = 0.f;
		g_TotalKills = 0;
		g_TotalParries = 0;
		g_TotalJustDodges = 0;
		g_AfterimageMines.clear();
		g_ShotComboCount = 0;
		const int defaultInv[ITEM_COUNT] = {3, 1, 0, 0, 2, 1};
		std::copy_n(defaultInv, ITEM_COUNT, g_Inventory);
		// Verify Tactical Module craft + equip + unequip cycle cleanly
		bool moduleTest = TryCraftOrToggleModule(MOD_AFTERIMAGE_MINE) && IsModuleEquipped(MOD_AFTERIMAGE_MINE) &&
		                  TryCraftOrToggleModule(MOD_AFTERIMAGE_MINE) && !IsModuleEquipped(MOD_AFTERIMAGE_MINE);
		g_ModuleUnlocked[MOD_AFTERIMAGE_MINE] = false;
		g_ModuleEquipped[MOD_AFTERIMAGE_MINE] = false;
		std::copy_n(defaultInv, ITEM_COUNT, g_Inventory);
		g_Message = L"추락한 수송선의 정착지, 잿빛 나루터. 기록관 한서윤을 만나세요.";
		g_MessageTimer = 6.f;
		return died && respawned && projectileHit && quest && navigation && tracking && controls && font &&
		       skills && inventoryCrafting && moduleTest;
	}

	void Reshape(int width, int height)
	{
		g_WindowWidth = std::max(1, width);
		g_WindowHeight = std::max(1, height);
		glViewport(0, 0, g_WindowWidth, g_WindowHeight);
		if (g_Renderer != NULL)
		{
			g_Renderer->Resize(g_WindowWidth, g_WindowHeight);
		}

		g_PerformanceProfiler.SetResolution(g_WindowWidth, g_WindowHeight);
	}
} // namespace

int main(int argc, char** argv)
{
	// Support Visual Studio, project-root launches and double-clicking the executable.
	wchar_t executablePath[32768] = {};
	GetModuleFileNameW(NULL, executablePath, 32768);
	std::wstring directory(executablePath);
	for (int parent = 0; parent < 8; ++parent)
	{
		size_t separator = directory.find_last_of(L"\\/");
		if (separator == std::wstring::npos)
		{
			break;
		}
		directory.resize(separator);
		std::wstring candidates[] = {directory, directory + L"\\SimpleGame"};
		bool found = false;
		for (const auto& candidate : candidates)
		{
			if (GetFileAttributesW((candidate + L"\\Shaders\\SkinnedMesh.vs").c_str()) !=
			        INVALID_FILE_ATTRIBUTES &&
			    GetFileAttributesW((candidate + L"\\Assets\\ModularWorld\\asset_manifest.json").c_str()) !=
			        INVALID_FILE_ATTRIBUTES)
			{
				SetCurrentDirectoryW(candidate.c_str());
				found = true;
				break;
			}
		}
		if (found)
		{
			break;
		}
	}
	for (int index = 1; index < argc; ++index)
	{
		if (std::string(argv[index]) == "--smoke-test")
		{
			g_ResourceSmokeTest = true;
		}
		if (std::string(argv[index]) == "--smoke-test-map")
		{
			g_ResourceSmokeTest = true;
			g_MapSmokeTest = true;
		}
		if (std::string(argv[index]) == "--smoke-test-lake")
		{
			g_ResourceSmokeTest = true;
			g_LakeSmokeTest = true;
		}
		if (std::string(argv[index]) == "--smoke-test-small")
		{
			g_ResourceSmokeTest = true;
			g_SmallSmokeTest = true;
		}
		if (std::string(argv[index]) == "--smoke-test-wildlife")
		{
			g_ResourceSmokeTest = true;
			g_WildlifeSmokeTest = true;
		}
		if (std::string(argv[index]) == "--smoke-test-inventory")
		{
			g_ResourceSmokeTest = true;
			g_InventorySmokeTest = true;
		}
		if (std::string(argv[index]) == "--smoke-test-modules")
		{
			g_ResourceSmokeTest = true;
			g_ModulesSmokeTest = true;
		}
		if (std::string(argv[index]) == "--smoke-test-pause")
		{
			g_ResourceSmokeTest = true;
			g_PauseSmokeTest = true;
		}
		if (std::string(argv[index]) == "--smoke-test-journal")
		{
			g_ResourceSmokeTest = true;
			g_JournalSmokeTest = true;
		}
		if (std::string(argv[index]) == "--smoke-test-ending")
		{
			g_ResourceSmokeTest = true;
			g_EndingSmokeTest = true;
		}
	}
	glutInit(&argc, argv);
	glutInitDisplayMode(GLUT_DEPTH | GLUT_DOUBLE | GLUT_RGBA);
	glutInitWindowPosition(80, 60);
	glutInitWindowSize(INITIAL_WIDTH, INITIAL_HEIGHT);
	glutCreateWindow("BaseProject_SE");
	SetWindowTextW(GetActiveWindow(), L"잔광의 항로 - 전쟁 이후의 행성");
	glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);

	GLenum glewResult = glewInit();
	if (glewResult != GLEW_OK)
	{
		std::cerr << "GLEW 초기화에 실패했습니다." << std::endl;
		return 1;
	}

	g_Renderer = new Renderer(INITIAL_WIDTH, INITIAL_HEIGHT);
	if (!g_Renderer->IsInitialized())
	{
		std::cerr << "렌더러 초기화에 실패했습니다." << std::endl;
		delete g_Renderer;
		return 1;
	}
	if (!InitializeKoreanFont())
	{
		std::cerr << "한글 글꼴 초기화에 실패했습니다." << std::endl;
		delete g_Renderer;
		return 1;
	}
	if (!g_ModelCache.Initialize("./Assets/Models/PrimitiveModels.cache"))
	{
		std::cerr << "모델 캐시를 초기화하지 못했습니다." << std::endl;
		DestroyKoreanFont();
		delete g_Renderer;
		return 1;
	}

	if (!g_World.Load("./Assets/ModularWorld") || !g_Renderer->LoadFrontierArt())
	{
		DestroyKoreanFont();
		g_MeshAssets.Shutdown();
		delete g_Renderer;
		return 1;
	}

	g_AudioEngine.Initialize(g_ResourceSmokeTest);
	g_Title = !g_ResourceSmokeTest;
	g_HasSave = GetFileAttributesW(L"Saves/journey.dat") != INVALID_FILE_ATTRIBUTES;
	GenerateFirstLevel(g_ResourceSmokeTest ? 20261207u : static_cast<unsigned int>(time(nullptr)));
	CreateSceneActors();
	std::vector<WorldPoint> mapTrees;
	for (const auto& tree : g_RandomTrees)
	{
		mapTrees.push_back({tree.x, tree.z});
	}
	std::vector<WorldPoint> mapLandmarks;
	for (const FieldBeacon& beacon : g_FieldBeacons)
	{
		mapLandmarks.push_back({beacon.position.x, beacon.position.z});
	}
	if (!g_TacticalMap.Initialize(g_World, mapTrees, mapLandmarks, g_PerformanceProfiler))
	{
		DestroyKoreanFont();
		delete g_Renderer;
		return 1;
	}
	g_TacticalMap.RevealArea(g_World.towns[0].center, 34.f);
	g_LastMapRevealPos = PLAYER_START;
	if (g_ResourceSmokeTest && !ValidateRuntimeIntegration())
	{
		std::cerr << "[smoke] runtime_integration_failed" << std::endl;
		g_TacticalMap.Shutdown();
		g_MeshAssets.Shutdown();
		DestroyKoreanFont();
		delete g_Renderer;
		return 1;
	}
	if (g_WildlifeSmokeTest)
	{
		WorldPoint sample = g_World.spawns[3].position;
		SetActorPosition(g_PlayerActor, {sample.x + 5.f, sample.z});
		g_CameraPosition = {sample.x + 5.f, sample.z};
		g_TacticalMap.RevealArea({sample.x + 5.f, sample.z}, 26.f);
	}
	if (g_LakeSmokeTest)
	{
		SetActorPosition(g_PlayerActor, {g_World.lake.x - 6.f, g_World.lake.z + 2.f});
		g_CameraPosition = {g_World.lake.x - 4.f, g_World.lake.z};
		g_TacticalMap.RevealArea(g_World.lake, 26.f);
		g_Quest = QUEST_CLEANSE_LAKE;
	}
	if (g_MapSmokeTest)
	{
		// Simulate having walked out along the road from Ash Harbor toward Dawn Outpost & the lake
		g_TacticalMap.RevealArea({g_World.lake.x, g_World.lake.z}, 22.f);
		g_TacticalMap.RevealArea({-74.f, -60.f}, 24.f);
		g_TacticalMap.RevealArea({-54.f, -38.f}, 24.f);
		g_ShowWorldMap = true;
		g_MapFollowPlayer = false;
		g_MapFocus = {-72.f, -62.f};
		g_MapZoom = 2.2f;
	}
	if (g_InventorySmokeTest)
	{
		g_InventoryOpen = true;
		g_InventoryTab = 0;
	}
	if (g_ModulesSmokeTest)
	{
		g_InventoryOpen = true;
		g_InventoryTab = 1;
	}
	if (g_PauseSmokeTest)
	{
		g_PauseMenuOpen = true;
	}
	if (g_JournalSmokeTest)
	{
		g_Journal = true;
		g_JournalTab = 0;
	}
	if (g_EndingSmokeTest)
	{
		g_EndingChoiceOpen = true;
	}
	if (g_SmallSmokeTest)
	{
		glutReshapeWindow(960, 640);
		Reshape(960, 640);
	}
	SyncSceneActors();
	if (!g_PerformanceProfiler.Initialize("./Logs/Performance", INITIAL_WIDTH, INITIAL_HEIGHT))
	{
		std::cerr << "성능 프로파일러를 초기화하지 못했습니다." << std::endl;
	}
	if (g_MonitoringServer.Start(17890, "./Assets/Monitoring/index.html"))
	{
		PublishMonitoringSnapshot();
		std::cout << std::endl << "월드 모니터링: " << g_MonitoringServer.GetUrl() << std::endl;
		if (!g_ResourceSmokeTest)
		{
			g_MonitoringServer.OpenDashboard();
		}
	}
	else
	{
		std::cerr << "로컬 월드 모니터링 서버를 시작하지 못했습니다." << std::endl;
	}

	glDisable(GL_DEPTH_TEST);
	g_LastTimeMs = glutGet(GLUT_ELAPSED_TIME);
	glutDisplayFunc(RenderScene);
	glutIdleFunc(Idle);
	glutKeyboardFunc(KeyDown);
	glutKeyboardUpFunc(KeyUp);
	glutSpecialFunc(SpecialKeyDown);
	glutMouseFunc(MapMouseButton);
	glutMotionFunc(MapMouseMotion);
	glutPassiveMotionFunc(MousePassiveMotion);
	glutMouseWheelFunc(MapMouseWheel);
	glutReshapeFunc(Reshape);
	glutIgnoreKeyRepeat(1);
	glutMainLoop();
	if (!g_Title && !g_ResourceSmokeTest)
	{
		SaveJourney();
	}

	ShutdownAudioMixer();
	g_MonitoringServer.Stop();
	g_PerformanceProfiler.Shutdown();
	g_TacticalMap.Shutdown();
	g_MeshAssets.Shutdown();
	DestroyKoreanFont();
	delete g_Renderer;
	g_Renderer = NULL;
	return 0;
}
