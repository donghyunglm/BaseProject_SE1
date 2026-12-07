#pragma once

#include <string>

enum BgmMood
{
	BGM_NONE = 0,
	BGM_SETTLEMENT,
	BGM_WASTELAND,
	BGM_BOSS
};

class AudioEngine
{
  public:
	void Initialize(bool silentMode);
	void Shutdown();
	void PlaySfx(const std::wstring& path);
	void UpdateBgm(BgmMood desiredMood, float deltaTime);
	void SetBgmMuted(bool muted);
	bool IsBgmMuted() const;
	void ToggleBgmMuted();

  private:
	void StopBgmVoice();
	void StartBgmVoice(BgmMood mood);
	void EnsureBgmTracksGenerated();

	bool m_SilentMode = false;
	bool m_BgmMuted = false;
	bool m_TracksGenerated = false;
	BgmMood m_ActiveMood = BGM_NONE;
	BgmMood m_PendingMood = BGM_NONE;
	float m_MoodHoldTimer = 0.f;
};
