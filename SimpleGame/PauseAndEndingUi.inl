// Included inside SimpleGame.cpp namespace for Pause Menu, Controls, Fast Travel,
// Commander Equivalent Exchange, and 3-Branch Multiple Ending UI.

bool g_ShowControlsOverlay = false;
int g_PauseSelected = 0;
UiRect g_PauseBtnRects[5]{};

bool g_HasCustomPin = false;
Vec2 g_CustomPin = {0.f, 0.f};
int g_MapClickDownX = 0;
int g_MapClickDownY = 0;

int g_ExchangeEscalation = 0; // Equivalent exchanges fed to Central Command (strengthens Omega-00)
int g_EndingChoiceSelected = 0;
int g_ChosenEnding = 0; // 0 none, 1 seal core, 2 reopen gate, 3 shared community exchange
UiRect g_EndingChoiceRects[3]{};

int CountReclaimedTowns()
{
	int count = 0;
	for (int i = 0; i < 5; ++i)
	{
		if (g_TownReclaimed[i])
		{
			++count;
		}
	}
	return count;
}

bool TryFastTravelToTown(int townIdx)
{
	if (townIdx < 0 || townIdx >= 5 || townIdx >= static_cast<int>(g_World.towns.size()))
	{
		return false;
	}
	if (!g_TownReclaimed[townIdx] || g_PlayerActor == NULL)
	{
		return false;
	}
	WorldPoint center = g_World.towns[townIdx].center;
	Vec2 dest = {center.x - 1.5f, center.z + 1.5f};
	if (!IsGroundPositionWalkable(dest))
	{
		dest = {center.x, center.z + 2.2f};
	}
	SetActorPosition(g_PlayerActor, dest);
	g_CameraPosition = dest;
	g_PlayerVelocity = {0.f, 0.f};
	g_ActiveRespawnTown = townIdx;
	g_ShowWorldMap = false;
	g_MapDragging = false;
	g_TacticalMap.RevealArea({dest.x, dest.z}, 30.f);
	g_LastMapRevealPos = dest;
	SpawnBurst(dest, 24.f, 26, 7.5f, 6.2f, 0.45f, 0.32f, 0.94f, 1.f, true);
	CombatSound(L"Assets/Audio/skill.wav");
	std::wstring townName = Utf8ToWide(g_World.towns[townIdx].name);
	SpawnFloatingText(dest, 108.f, townName + L" 도약!", FCT_STATUS);
	SetMessage(townName + L" 거점으로 전술 빠른 이동을 완료했습니다.", 4.f);
	SaveJourney();
	return true;
}

bool PerformCommanderExchange()
{
	if (g_ExchangeEscalation >= 4)
	{
		SetMessage(L"중앙 지휘 시스템과의 동기화가 이미 최대치(4단계)에 도달했습니다.", 4.f);
		return false;
	}
	if (g_Inventory[ITEM_OVERCHARGE_CAP] < 1 && g_Inventory[ITEM_ENERGY_CELL] < 2)
	{
		SetMessage(L"등가교환 재료 부족: 과충전 축전기 1개 또는 전술 에너지 셀 2개가 필요합니다.", 4.f);
		return false;
	}
	if (g_Inventory[ITEM_OVERCHARGE_CAP] >= 1)
	{
		--g_Inventory[ITEM_OVERCHARGE_CAP];
	}
	else
	{
		g_Inventory[ITEM_ENERGY_CELL] -= 2;
	}
	++g_ExchangeEscalation;
	g_PlayerStats.attackPower += 6.f;
	g_PlayerStats.maxHealth += 30.f;
	g_PlayerStats.health = g_PlayerStats.maxHealth;
	g_PlayerDisplayHealth = g_PlayerStats.maxHealth;
	g_Overcharge = 100.f;

	// Escalate final boss Omega-00 in proportion to equivalent exchanges transferred!
	for (size_t i = 0; i < g_Enemies.size(); ++i)
	{
		if (g_Enemies[i].finalBoss && g_Enemies[i].alive)
		{
			g_Enemies[i].maxHealth += 55.f;
			g_Enemies[i].health = std::min(g_Enemies[i].maxHealth, g_Enemies[i].health + 55.f);
		}
	}
	Vec2 player = GetActorPosition(g_PlayerActor);
	SpawnBurst(player, 26.f, 28, 8.f, 6.5f, 0.50f, 1.f, 0.42f, 0.24f, true);
	CombatSound(L"Assets/Audio/breach.wav");
	SpawnFloatingText(player, 114.f, L"등가교환 " + std::to_wstring(g_ExchangeEscalation) + L"단계!", FCT_STATUS);
	g_World.RecordEvent("equivalent_exchange",
	                    "중앙 지휘 단말에 지휘관 코어를 등가교환했습니다. (위험도 " +
	                        std::to_string(g_ExchangeEscalation) + "단계)",
	                    {player.x, player.z},
	                    g_WorldTime);
	SetMessage(L"등가교환 완료(공+6·체력+30). 경고: 전송된 코어가 최종 보스 Ω-00을 함께 강화했습니다!", 6.f);
	SaveJourney();
	return true;
}

void SelectEndingBranch(int branch)
{
	if (branch < 1 || branch > 3)
	{
		return;
	}
	if (branch == 3 && CountReclaimedTowns() < 4)
	{
		SetMessage(L"공동체 분담 결말은 최소 4개 이상의 거점을 개척해야 선택할 수 있습니다.", 4.f);
		return;
	}
	g_ChosenEnding = branch;
	g_SanctumEndingReached = true;
	g_EndingChoiceOpen = false;
	g_EndingReportOpen = true;
	CombatSound(L"Assets/Audio/breach.wav");
	std::string evDesc =
	    branch == 1   ? "원형 코어를 봉인해 성간문을 영구히 닫고 행성의 침묵을 지켰습니다."
	    : branch == 2 ? "성간문을 재가동해 고립된 항성계로 향하는 잔광의 항로를 열었습니다."
	                  : "개척된 거점 공동체가 대가를 분담해 희생 없는 새벽의 연대를 이루었습니다.";
	Vec2 player = GetActorPosition(g_PlayerActor);
	g_World.RecordEvent("ending_selected", evDesc, {player.x, player.z}, g_WorldTime);
	SaveJourney();
}

void ExecutePauseMenuAction(int idx)
{
	switch (idx)
	{
	case 0:
		g_PauseMenuOpen = false;
		g_ShowControlsOverlay = false;
		break;
	case 1:
		SaveJourney();
		SetMessage(L"현재 항로와 탐사 기록을 저장했습니다.", 3.5f);
		g_PauseMenuOpen = false;
		break;
	case 2:
		g_ShowControlsOverlay = !g_ShowControlsOverlay;
		break;
	case 3:
		g_AudioEngine.ToggleBgmMuted();
		SetMessage(g_AudioEngine.IsBgmMuted() ? L"배경음을 음소거했습니다." : L"배경음을 다시 켰습니다.", 3.f);
		break;
	case 4:
		SaveJourney();
		glutLeaveMainLoop();
		break;
	default:
		break;
	}
}

void DrawPauseMenu()
{
	g_Renderer->DrawSolidRect(0.f,
	                          0.f,
	                          static_cast<float>(g_WindowWidth),
	                          static_cast<float>(g_WindowHeight),
	                          0.01f,
	                          0.02f,
	                          0.035f,
	                          0.78f);

	if (g_ShowControlsOverlay)
	{
		float w = std::min(680.f, g_WindowWidth - 48.f);
		float h = 440.f;
		float left = (g_WindowWidth - w) * 0.5f;
		float top = (g_WindowHeight - h) * 0.5f;
		UiPanel(left, top, w, h, 0.34f, 0.90f, 0.96f);
		UiText(left + 24.f, top + 18.f, L"전술 조작 안내  //  CONTROLS", 0.38f, 0.92f, 0.96f, 22, true);
		const wchar_t* lines[] = {
		    L"[WASD] 이동   ·   [Shift / Q] 전술 대시 회피   ·   [R] 걷기 전환",
		    L"[좌클릭 / Space] 마우스 조준 사격 (3타 과충전)   ·   [우클릭 / V] 에너지 블레이드(탄막 패링)",
		    L"[1~4] 코어 무기 전환   ·   [F] 멀티 레이어 코어 기술 (기본: 펄스 노바)",
		    L"[E] NPC 대화 · 거점 봉화 점화/휴식(나노킷 보충) · 등가교환",
		    L"[H] 의료 나노킷 즉시 회복   ·   [G] 과충전 앰플 (12초 무한 과충전)",
		    L"[I / Tab] 인벤토리 및 현장 제작·장비 강화 (마우스 클릭 지원)",
		    L"[M] 실시간 반투명 지도 (이동 가능 · 개척 거점 클릭 빠른 이동 · 우클릭 핀 찍기)",
		    L"[T] 보스 위치 추적 전환   ·   [N] 탐사 수첩   ·   [B] 배경음 음소거   ·   [ESC] 일시정지"
		};
		for (int i = 0; i < 8; ++i)
		{
			UiText(left + 26.f, top + 68.f + static_cast<float>(i) * 38.f, lines[i], 0.88f, 0.94f, 0.97f, 15);
		}
		UiText(left + 26.f, top + h - 42.f, L"[ESC 또는 3] 메뉴로 돌아가기", 0.98f, 0.80f, 0.36f, 15, true);
		return;
	}

	float w = 390.f;
	float h = 390.f;
	float left = (g_WindowWidth - w) * 0.5f;
	float top = (g_WindowHeight - h) * 0.5f;
	UiPanel(left, top, w, h, 0.34f, 0.88f, 0.94f);
	UiText(left + 24.f, top + 18.f, L"작전 일시정지  //  PAUSED", 0.38f, 0.92f, 0.96f, 22, true);
	std::wstring sub = L"개척 거점 " + std::to_wstring(CountReclaimedTowns()) + L"/5  ·  탐사율 " +
	                   std::to_wstring(g_TacticalMap.ExploredPercent()) + L"%";
	UiText(left + 24.f, top + 48.f, sub, 0.66f, 0.80f, 0.86f, 14);

	std::wstring bgmLabel = g_AudioEngine.IsBgmMuted() ? L"[4] 배경음 상태: 꺼짐 (켜기)" : L"[4] 배경음 상태: 켜짐 (끄기)";
	const std::wstring labels[5] = {
	    L"[1] 계속하기  (ESC)", L"[2] 항로 수동 저장", L"[3] 조작법 안내 보기", bgmLabel, L"[5] 저장 후 게임 종료"};
	for (int i = 0; i < 5; ++i)
	{
		float by = top + 84.f + static_cast<float>(i) * 54.f;
		g_PauseBtnRects[i] = {left + 22.f, by, w - 44.f, 44.f};
		bool sel = (g_PauseSelected == i);
		UiPanel(left + 22.f,
		        by,
		        w - 44.f,
		        44.f,
		        sel ? 0.98f : (i == 4 ? 0.86f : 0.32f),
		        sel ? 0.78f : (i == 4 ? 0.32f : 0.78f),
		        sel ? 0.32f : (i == 4 ? 0.28f : 0.86f));
		UiText(left + 40.f,
		       by + 12.f,
		       labels[i],
		       sel ? 1.f : 0.86f,
		       sel ? 0.92f : 0.92f,
		       sel ? 0.66f : 0.96f,
		       16,
		       sel);
	}
	UiText(left + 24.f, top + h - 30.f, L"클릭 또는 [W/S + Enter] / [1~5] 선택", 0.58f, 0.72f, 0.78f, 13);
}

void DrawEndingChoiceUi()
{
	g_Renderer->DrawSolidRect(0.f,
	                          0.f,
	                          static_cast<float>(g_WindowWidth),
	                          static_cast<float>(g_WindowHeight),
	                          0.01f,
	                          0.018f,
	                          0.032f,
	                          0.86f);
	float w = std::min(780.f, g_WindowWidth - 48.f);
	float h = 500.f;
	float left = (g_WindowWidth - w) * 0.5f;
	float top = (g_WindowHeight - h) * 0.5f;
	UiPanel(left, top, w, h, 0.98f, 0.78f, 0.32f);
	UiText(left + 26.f, top + 20.f, L"최종 등가교환  //  별빛 성소 성간문 제어", 0.98f, 0.82f, 0.38f, 23, true);
	std::wstring intro = L"중앙 감시자 Ω-00이 침묵했습니다. 지금까지 전송한 등가교환 " +
	                     std::to_wstring(g_ExchangeEscalation) +
	                     L"회와 개척 거점 " + std::to_wstring(CountReclaimedTowns()) +
	                     L"/5의 전력이 성간문 앞에 모였습니다. 마지막 대가를 선택하세요.";
	UiWrappedText(left + 26.f, top + 58.f, w - 52.f, intro, 0.88f, 0.93f, 0.96f, 15);

	bool communityReady = (CountReclaimedTowns() >= 4);
	const wchar_t* titles[3] = {L"[1] 원형 코어 봉인  ·  침묵의 수호자 엔딩",
	                            L"[2] 성간문 재가동  ·  잔광의 항로 엔딩",
	                            L"[3] 공동체 분담 교환  ·  새벽의 연대 엔딩"};
	const wchar_t* descs[3] = {
	    L"자신의 원형 지휘 코어를 분해해 성간문을 영구 봉인합니다. 외부의 위협을 차단하고 폐허의 행성이 조용히 회복되도록 지킵니다.",
	    L"중앙 지휘 권한을 계승해 성간문을 다시 엽니다. 위험한 우주로 나아가지만, 단절되었던 인류 항성계와의 재연결을 시작합니다.",
	    communityReady
	        ? L"개척한 거점들의 전력을 함께 분담해 누구도 희생하지 않고 성간문을 안정화합니다. [조건 달성: 개척 거점 4개 이상]"
	        : L"[잠김] 거점을 4개 이상 개척해야 공동체 분담 등가교환을 선택할 수 있습니다."};

	for (int i = 0; i < 3; ++i)
	{
		float cy = top + 126.f + static_cast<float>(i) * 108.f;
		g_EndingChoiceRects[i] = {left + 26.f, cy, w - 52.f, 94.f};
		bool locked = (i == 2 && !communityReady);
		bool sel = (g_EndingChoiceSelected == i);
		UiPanel(left + 26.f,
		        cy,
		        w - 52.f,
		        94.f,
		        locked ? 0.42f : (sel ? 0.98f : 0.34f),
		        locked ? 0.46f : (sel ? 0.80f : 0.86f),
		        locked ? 0.50f : (sel ? 0.34f : 0.92f));
		UiText(left + 44.f,
		       cy + 12.f,
		       titles[i],
		       locked ? 0.56f : (sel ? 1.f : 0.88f),
		       locked ? 0.60f : (sel ? 0.88f : 0.95f),
		       locked ? 0.64f : (sel ? 0.46f : 0.98f),
		       17,
		       true);
		UiWrappedText(left + 44.f, cy + 40.f, w - 88.f, descs[i], locked ? 0.55f : 0.84f, locked ? 0.60f : 0.90f, 0.94f, 14);
	}
	UiText(left + 26.f, top + h - 36.f, L"클릭 또는 [1~3] 키로 결말을 확정하세요.", 0.70f, 0.82f, 0.88f, 14);
}

void DrawEndingReportUi()
{
	g_Renderer->DrawSolidRect(0.f,
	                          0.f,
	                          static_cast<float>(g_WindowWidth),
	                          static_cast<float>(g_WindowHeight),
	                          0.008f,
	                          0.015f,
	                          0.028f,
	                          0.88f);
	float w = std::min(720.f, g_WindowWidth - 48.f);
	float h = 420.f;
	float left = (g_WindowWidth - w) * 0.5f;
	float top = (g_WindowHeight - h) * 0.5f;
	UiPanel(left, top, w, h, 0.36f, 0.94f, 0.84f);

	const wchar_t* title = g_ChosenEnding == 1   ? L"ENDING A  //  침묵의 수호자"
	                       : g_ChosenEnding == 2 ? L"ENDING B  //  잔광의 항로"
	                                             : L"ENDING C  //  새벽의 연대 (진 엔딩)";
	const wchar_t* epilogue =
	    g_ChosenEnding == 1
	        ? L"원형 코어의 마지막 빛이 성간문을 감싸며 폭주 회로를 영원히 잠재웠습니다. 하늘은 고요해졌고, 잿빛 나루터와 개척된 거점들에는 다시 불빛이 번져 나갑니다."
	    : g_ChosenEnding == 2
	        ? L"중앙 감시자의 봉인이 풀리며 별빛 성소 위로 푸른 항로가 열렸습니다. 과거의 죄책과 가능성을 모두 짊어진 채, 생존자들은 다시 별을 향해 출항합니다."
	        : L"다섯 거점의 봉화가 하나의 회로로 이어졌습니다. 어느 누구의 희생도 없이 성간문이 안정화되었고, 기억을 되찾은 병기는 생존자들과 함께 새로운 시대를 열어 갑니다.";

	UiText(left + 28.f, top + 24.f, title, 0.42f, 0.96f, 0.88f, 25, true);
	UiWrappedText(left + 28.f, top + 76.f, w - 56.f, epilogue, 0.92f, 0.96f, 0.98f, 17);

	UiPanel(left + 28.f, top + 206.f, w - 56.f, 130.f, 0.96f, 0.78f, 0.34f);
	UiText(left + 44.f, top + 220.f, L"항로 완주 기록", 0.98f, 0.82f, 0.38f, 16, true);
	std::wstring s1 = L"달성 레벨: LV." + std::to_wstring(g_PlayerStats.level) +
	                  L"   ·   개척 거점: " + std::to_wstring(CountReclaimedTowns()) + L" / 5";
	std::wstring s2 = L"지도 탐사율: " + std::to_wstring(g_TacticalMap.ExploredPercent()) +
	                  L"%   ·   지휘관 등가교환: " + std::to_wstring(g_ExchangeEscalation) + L"회";
	UiText(left + 44.f, top + 254.f, s1, 0.90f, 0.95f, 0.98f, 16);
	UiText(left + 44.f, top + 286.f, s2, 0.90f, 0.95f, 0.98f, 16);

	UiText(left + 28.f, top + h - 42.f, L"[Enter / ESC / 클릭] 창을 닫고 자유 탐험 계속하기", 0.42f, 0.96f, 0.88f, 15, true);
}
