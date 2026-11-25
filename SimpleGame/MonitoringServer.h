#pragma once

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct MonitoringNpcState
{
	std::string id;
	std::string name;
	std::string role;
	std::string faction;
	std::string region;
	std::string status;
	std::string activity;
	float positionX = 0.f;
	float positionZ = 0.f;
	float healthRatio = 1.f;
	int relationship = 0;
	bool isCharacter = true;
};

struct MonitoringSettlementState
{
	std::string id;
	std::string name;
	std::string mood;
	std::string rumor;
	std::string tendency;
	int population = 0;
	float safety = 0.f;
	float pollution = 0.f;
	int presentPopulation = 0;
	int travelingResidents = 0;
	float fear = 0.f, hope = 0.f, solidarity = 0.f, tension = 0.f, anger = 0.f;
	float lastAggregateTime = 0.f, lastRumorTime = 0.f;
	unsigned int lastRumorEvent = 0;
	float rumorPressure = 0.f;
	std::vector<std::pair<std::string, int>> moodDistribution;
};

struct MonitoringSnapshot
{
	unsigned long long sequence = 0;
	double worldTimeSeconds = 0.0;
	std::string questId;
	std::string questLabel;
	int npcCount = 0;
	int monitoringEntityCount = 0;
	int mobCount = 0;
	int activeMobCount = 0;
	std::string selectedCore;
	std::vector<std::string> unlockedCores;
	bool bossAlive = false;
	float bossHealthRatio = 0.f;
	float dodgeCooldownSeconds = 0.f;
	std::vector<MonitoringSettlementState> settlements;
	std::vector<MonitoringNpcState> npcs;
};

class MonitoringServer
{
  public:
	MonitoringServer();
	~MonitoringServer();

	bool Start(unsigned short preferredPort, const std::string& dashboardFilePath);
	void Stop();
	void Publish(const MonitoringSnapshot& snapshot);
	void OpenDashboard() const;

	bool IsRunning() const;
	std::string GetUrl() const;

  private:
	void Run(unsigned short preferredPort);
	std::string BuildSnapshotJson(const MonitoringSnapshot& snapshot) const;
	std::string ReadDashboardFile(const std::string& dashboardFilePath) const;

	std::atomic<bool> m_StopRequested;
	std::atomic<bool> m_Running;
	std::thread m_ServerThread;
	mutable std::mutex m_StateMutex;
	std::condition_variable m_StartCondition;
	std::string m_DashboardHtml;
	std::string m_SnapshotJson;
	unsigned short m_Port;
	bool m_StartFinished;
	bool m_StartSucceeded;
};
