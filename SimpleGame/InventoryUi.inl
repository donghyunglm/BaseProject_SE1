// Included inside SimpleGame.cpp namespace for modular inventory & crafting UI.

void DrawLootToasts()
{
	if (g_LootToasts.empty())
	{
		return;
	}
	float cardW = std::min(372.f, g_WindowWidth * 0.34f);
	float left = static_cast<float>(g_WindowWidth) - cardW - 18.f;
	float startTop = (g_ComboHits >= 2 || g_Overcharge >= 12.f) ? 294.f : 214.f;
	for (size_t i = 0; i < g_LootToasts.size(); ++i)
	{
		const LootToast& t = g_LootToasts[i];
		float top = startTop + static_cast<float>(i) * 66.f;
		UiPanel(left, top, cardW, 58.f, t.red, t.green, t.blue);
		g_Renderer->DrawSprite(3,
		                       t.iconCell,
		                       left + 26.f - g_WindowWidth * 0.5f,
		                       g_WindowHeight * 0.5f - top - 32.f,
		                       32.f,
		                       32.f);
		UiText(left + 48.f, top + 8.f, t.title, t.red, t.green, t.blue, 14, true);
		UiWrappedText(left + 48.f, top + 29.f, cardW - 58.f, t.usage, 0.80f, 0.88f, 0.92f, 12);
	}
}

void DrawInventoryPanel()
{
	g_Renderer->DrawSolidRect(0.f,
	                          0.f,
	                          static_cast<float>(g_WindowWidth),
	                          static_cast<float>(g_WindowHeight),
	                          0.01f,
	                          0.02f,
	                          0.035f,
	                          0.82f);
	float width = std::min(960.f, static_cast<float>(g_WindowWidth) - 36.f);
	float height = std::min(600.f, static_cast<float>(g_WindowHeight) - 44.f);
	float left = (g_WindowWidth - width) * 0.5f;
	float top = (g_WindowHeight - height) * 0.5f;
	UiPanel(left, top, width, height, 0.28f, 0.88f, 0.94f);
	UiText(left + 22.f, top + 16.f, L"전술 인벤토리 · 현장 제작 및 강화", 0.36f, 0.90f, 0.96f, 22, true);
	int reclaimedCount = 0;
	for (int t = 0; t < 5; ++t)
	{
		reclaimedCount += g_TownReclaimed[t] ? 1 : 0;
	}
	std::wstring statSummary = L"공격 " + std::to_wstring(static_cast<int>(g_PlayerStats.attackPower)) +
	                           L"  ·  방어 " + std::to_wstring(static_cast<int>(g_PlayerStats.defense)) +
	                           L"  ·  개척 " + std::to_wstring(reclaimedCount) + L"/5  ·  교환 " +
	                           std::to_wstring(g_ExchangeEscalation) + L"회   [I / Esc 닫기]";
	float sumW = g_FontRenderer.Measure(statSummary, 14);
	UiText(left + width - sumW - 20.f, top + 22.f, statSummary, 0.72f, 0.84f, 0.90f, 14);

	float colGap = 18.f;
	float leftColW = (width - 44.f - colGap) * 0.45f;
	float rightColW = (width - 44.f - colGap) * 0.55f;
	float leftColX = left + 22.f;
	float rightColX = leftColX + leftColW + colGap;
	float bodyTop = top + 60.f;

	// Left column: Owned items list (clickable)
	UiText(leftColX, bodyTop, L"보유 아이템 (클릭 또는 W/S 선택)", 0.96f, 0.80f, 0.36f, 15, true);
	for (int i = 0; i < ITEM_COUNT; ++i)
	{
		const ItemMeta& meta = ITEM_CATALOG[i];
		float rowY = bodyTop + 26.f + static_cast<float>(i) * 48.f;
		g_ItemRowRects[i] = {leftColX, rowY, leftColW, 42.f};
		bool selected = (g_SelectedItem == i);
		UiPanel(leftColX,
		        rowY,
		        leftColW,
		        42.f,
		        selected ? 0.98f : meta.red * 0.6f,
		        selected ? 0.74f : meta.green * 0.6f,
		        selected ? 0.24f : meta.blue * 0.6f);
		g_Renderer->DrawSprite(3,
		                       meta.iconCell,
		                       leftColX + 22.f - g_WindowWidth * 0.5f,
		                       g_WindowHeight * 0.5f - rowY - 23.f,
		                       28.f,
		                       28.f);
		UiText(leftColX + 42.f, rowY + 6.f, meta.name, meta.red, meta.green, meta.blue, 15, selected);
		UiText(leftColX + 42.f, rowY + 23.f, meta.category, 0.60f, 0.72f, 0.78f, 12);
		std::wstring qty = L"×" + std::to_wstring(g_Inventory[i]);
		float qw = g_FontRenderer.Measure(qty, 16, true);
		UiText(leftColX + leftColW - qw - 12.f, rowY + 11.f, qty, 0.95f, 0.97f, 0.99f, 16, true);
	}

	// Left bottom: Selected item detail & usage card
	const ItemMeta& sel = ITEM_CATALOG[std::max(0, std::min(ITEM_COUNT - 1, g_SelectedItem))];
	float detailTop = bodyTop + 26.f + ITEM_COUNT * 48.f + 10.f;
	float detailH = std::max(130.f, top + height - detailTop - 18.f);
	UiPanel(leftColX, detailTop, leftColW, detailH, sel.red, sel.green, sel.blue);
	UiText(leftColX + 14.f,
	       detailTop + 10.f,
	       std::wstring(sel.name) + L"  ·  " + sel.category,
	       sel.red,
	       sel.green,
	       sel.blue,
	       16,
	       true);
	UiWrappedText(leftColX + 14.f, detailTop + 36.f, leftColW - 28.f, sel.description, 0.88f, 0.93f, 0.96f, 14);
	UiWrappedText(leftColX + 14.f, detailTop + 76.f, leftColW - 28.f, sel.usage, 0.98f, 0.82f, 0.42f, 13);
	g_UseItemBtnRect = {};
	if (sel.consumable && g_Inventory[g_SelectedItem] > 0)
	{
		float btnW = 148.f;
		float btnH = 28.f;
		float btnX = leftColX + leftColW - btnW - 12.f;
		float btnY = detailTop + detailH - btnH - 10.f;
		g_UseItemBtnRect = {btnX, btnY, btnW, btnH};
		UiPanel(btnX, btnY, btnW, btnH, 0.36f, 0.98f, 0.56f);
		UiText(btnX + 16.f, btnY + 6.f, L"[E / 클릭] 즉시 사용", 0.38f, 0.98f, 0.58f, 13, true);
	}

	// Right column: 2-tab switcher (Craft/Upgrade vs Tactical Modules)
	float tabW = (rightColW - 10.f) * 0.5f;
	g_InvTabRects[0] = {rightColX, bodyTop - 4.f, tabW, 28.f};
	g_InvTabRects[1] = {rightColX + tabW + 10.f, bodyTop - 4.f, tabW, 28.f};
	UiPanel(rightColX,
	        bodyTop - 4.f,
	        tabW,
	        28.f,
	        g_InventoryTab == 0 ? 0.36f : 0.32f,
	        g_InventoryTab == 0 ? 0.94f : 0.50f,
	        g_InventoryTab == 0 ? 0.98f : 0.58f);
	UiText(rightColX + 12.f,
	       bodyTop + 2.f,
	       L"제작 · 장비 강화 [1~6]",
	       g_InventoryTab == 0 ? 0.42f : 0.68f,
	       g_InventoryTab == 0 ? 0.96f : 0.78f,
	       0.98f,
	       13,
	       g_InventoryTab == 0);
	std::wstring modTabLabel = L"전술 모듈 (장착 " + std::to_wstring(CountEquippedModules()) + L"/2) [Q]";
	UiPanel(rightColX + tabW + 10.f,
	        bodyTop - 4.f,
	        tabW,
	        28.f,
	        g_InventoryTab == 1 ? 0.98f : 0.32f,
	        g_InventoryTab == 1 ? 0.78f : 0.50f,
	        g_InventoryTab == 1 ? 0.30f : 0.58f);
	UiText(rightColX + tabW + 22.f,
	       bodyTop + 2.f,
	       modTabLabel,
	       g_InventoryTab == 1 ? 1.f : 0.68f,
	       g_InventoryTab == 1 ? 0.88f : 0.78f,
	       g_InventoryTab == 1 ? 0.40f : 0.86f,
	       13,
	       g_InventoryTab == 1);

	if (g_InventoryTab == 0)
	{
		for (int m = 0; m < TACTICAL_MODULE_COUNT; ++m)
		{
			g_ModuleRowRects[m] = {};
		}
		for (int r = 0; r < 6; ++r)
		{
			RecipeSpec spec = GetRecipeSpec(r);
			float rowY = bodyTop + 30.f + static_cast<float>(r) * 76.f;
			g_RecipeRowRects[r] = {rightColX, rowY, rightColW, 68.f};
			bool maxed = (r >= 2 && spec.currentLevel >= spec.maxLevel);
			bool canAfford =
			    !maxed && g_Inventory[spec.matA] >= spec.countA && g_Inventory[spec.matB] >= spec.countB;
			UiPanel(rightColX,
			        rowY,
			        rightColW,
			        68.f,
			        canAfford ? 0.36f : 0.42f,
			        canAfford ? 0.94f : 0.48f,
			        canAfford ? 0.62f : 0.54f);
			std::wstring head = L"[" + std::to_wstring(r + 1) + L"] " + spec.title +
			                    (r >= 2 ? (L"  (LV." + std::to_wstring(spec.currentLevel) + L"/" +
			                               std::to_wstring(spec.maxLevel) + L")")
			                            : (L"  (보유 " + std::to_wstring(spec.currentLevel) + L")"));
			UiText(rightColX + 14.f,
			       rowY + 8.f,
			       head,
			       canAfford ? 0.95f : 0.74f,
			       canAfford ? 0.98f : 0.80f,
			       0.99f,
			       15,
			       true);
			UiText(rightColX + 14.f, rowY + 28.f, spec.effect, 0.68f, 0.86f, 0.92f, 13);
			std::wstring cost = std::wstring(ITEM_CATALOG[spec.matA].name) + L" " +
			                    std::to_wstring(g_Inventory[spec.matA]) + L"/" + std::to_wstring(spec.countA) +
			                    L"   ·   " + ITEM_CATALOG[spec.matB].name + L" " +
			                    std::to_wstring(g_Inventory[spec.matB]) + L"/" + std::to_wstring(spec.countB);
			UiText(rightColX + 14.f,
			       rowY + 46.f,
			       maxed ? L"최대 강화 완료" : cost,
			       maxed ? 0.98f : (canAfford ? 0.42f : 0.96f),
			       maxed ? 0.82f : (canAfford ? 0.96f : 0.44f),
			       maxed ? 0.36f : (canAfford ? 0.62f : 0.38f),
			       12,
			       canAfford);
			if (!maxed)
			{
				std::wstring tag = canAfford ? L"제작 가능" : L"재료 부족";
				float tw = g_FontRenderer.Measure(tag, 13, true);
				UiText(rightColX + rightColW - tw - 14.f,
				       rowY + 24.f,
				       tag,
				       canAfford ? 0.38f : 0.62f,
				       canAfford ? 0.98f : 0.66f,
				       canAfford ? 0.58f : 0.70f,
				       13,
				       true);
			}
		}
	}
	else
	{
		for (int r = 0; r < 6; ++r)
		{
			g_RecipeRowRects[r] = {};
		}
		for (int m = 0; m < TACTICAL_MODULE_COUNT; ++m)
		{
			const TacticalModuleMeta& mod = MODULE_CATALOG[m];
			float rowY = bodyTop + 30.f + static_cast<float>(m) * 76.f;
			g_ModuleRowRects[m] = {rightColX, rowY, rightColW, 68.f};
			bool unlocked = g_ModuleUnlocked[m];
			bool equipped = unlocked && g_ModuleEquipped[m];
			bool canCraft =
			    !unlocked && g_Inventory[mod.matA] >= mod.countA && g_Inventory[mod.matB] >= mod.countB;
			UiPanel(rightColX,
			        rowY,
			        rightColW,
			        68.f,
			        equipped ? 0.98f : (unlocked ? mod.red : (canCraft ? 0.36f : 0.40f)),
			        equipped ? 0.80f : (unlocked ? mod.green : (canCraft ? 0.92f : 0.44f)),
			        equipped ? 0.28f : (unlocked ? mod.blue : (canCraft ? 0.62f : 0.50f)));
			std::wstring head = L"[" + std::to_wstring(m + 1) + L"] " + mod.name + L"  ·  " + mod.tag;
			UiText(rightColX + 14.f, rowY + 8.f, head, mod.red, mod.green, mod.blue, 15, true);
			UiText(rightColX + 14.f, rowY + 28.f, mod.effect, 0.84f, 0.92f, 0.96f, 12);
			std::wstring foot =
			    unlocked ? (equipped ? L"현재 장착 중 (클릭하여 해제)" : L"보유 중 (클릭하여 즉시 장착)")
			             : (std::wstring(ITEM_CATALOG[mod.matA].name) + L" " +
			                std::to_wstring(g_Inventory[mod.matA]) + L"/" + std::to_wstring(mod.countA) +
			                L"   ·   " + ITEM_CATALOG[mod.matB].name + L" " +
			                std::to_wstring(g_Inventory[mod.matB]) + L"/" + std::to_wstring(mod.countB));
			UiText(rightColX + 14.f,
			       rowY + 46.f,
			       foot,
			       equipped ? 1.f : (unlocked ? 0.52f : (canCraft ? 0.42f : 0.94f)),
			       equipped ? 0.86f : (unlocked ? 0.94f : (canCraft ? 0.96f : 0.44f)),
			       equipped ? 0.36f : (unlocked ? 0.98f : (canCraft ? 0.62f : 0.38f)),
			       12,
			       equipped || canCraft);
			std::wstring badge = equipped ? L"장착 중" : (unlocked ? L"장착" : (canCraft ? L"제작 가능" : L"잠김"));
			float bw = g_FontRenderer.Measure(badge, 13, true);
			UiText(rightColX + rightColW - bw - 14.f,
			       rowY + 24.f,
			       badge,
			       equipped ? 1.f : (unlocked || canCraft ? 0.40f : 0.58f),
			       equipped ? 0.84f : (unlocked || canCraft ? 0.98f : 0.62f),
			       equipped ? 0.30f : (unlocked || canCraft ? 0.64f : 0.66f),
			       13,
			       true);
		}
	}
}
