#include "stdafx.h"
#include "MonitoringServer.h"

#include <WinSock2.h>
#include <WS2tcpip.h>
#include <Windows.h>
#include <Shellapi.h>

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

#pragma comment(lib, "Ws2_32.lib")

namespace
{
	const unsigned short PORT_SEARCH_COUNT = 10;
	const int REQUEST_BUFFER_SIZE = 8192;

	std::string EscapeJson(const std::string& value)
	{
		std::ostringstream escaped;

		for (unsigned char character : value)
		{
			switch (character)
			{
			case '\"':
				escaped << "\\\"";
				break;

			case '\\':
				escaped << "\\\\";
				break;

			case '\b':
				escaped << "\\b";
				break;

			case '\f':
				escaped << "\\f";
				break;

			case '\n':
				escaped << "\\n";
				break;

			case '\r':
				escaped << "\\r";
				break;

			case '\t':
				escaped << "\\t";
				break;

			default:
				if (character < 0x20)
				{
					escaped << "\\u" << std::hex << std::setw(4) << std::setfill('0')
					        << static_cast<int>(character) << std::dec;
				}
				else
				{
					escaped << character;
				}
				break;
			}
		}

		return escaped.str();
	}

	bool SendAll(SOCKET clientSocket, const std::string& response)
	{
		size_t sentBytes = 0;

		while (sentBytes < response.size())
		{
			int result = send(
			    clientSocket, response.data() + sentBytes, static_cast<int>(response.size() - sentBytes), 0);

			if (result == SOCKET_ERROR || result == 0)
			{
				return false;
			}

			sentBytes += static_cast<size_t>(result);
		}

		return true;
	}

	void SendHttpResponse(SOCKET clientSocket,
	                      const char* status,
	                      const char* contentType,
	                      const std::string& body)
	{
		std::ostringstream header;
		header << "HTTP/1.1 " << status << "\r\n";
		header << "Content-Type: " << contentType << "\r\n";
		header << "Content-Length: " << body.size() << "\r\n";
		header << "Cache-Control: no-store\r\n";
		header << "Connection: close\r\n\r\n";

		SendAll(clientSocket, header.str());
		SendAll(clientSocket, body);
	}

	std::string BuildFallbackDashboard()
	{
		return "<!doctype html><html lang=\"ko\"><meta charset=\"utf-8\">"
		       "<title>월드 모니터링</title><body style=\"background:#10151d;color:#eef\">"
		       "<h1>월드 모니터링</h1><p>대시보드 파일을 읽지 못했습니다.</p>"
		       "<p><a style=\"color:#8dd\" href=\"/api/state\">JSON 상태 열기</a></p></body></html>";
	}
} // namespace

MonitoringServer::MonitoringServer()
    : m_StopRequested(false)
    , m_Running(false)
    , m_Port(0)
    , m_StartFinished(false)
    , m_StartSucceeded(false)
{
}

MonitoringServer::~MonitoringServer()
{
	Stop();
}

bool MonitoringServer::Start(unsigned short preferredPort, const std::string& dashboardFilePath)
{
	if (m_ServerThread.joinable())
	{
		return m_Running.load();
	}

	m_DashboardHtml = ReadDashboardFile(dashboardFilePath);
	if (m_DashboardHtml.empty())
	{
		m_DashboardHtml = BuildFallbackDashboard();
	}

	{
		std::lock_guard<std::mutex> lock(m_StateMutex);
		m_SnapshotJson = "{\"schema_version\":1,\"status\":\"waiting_for_game_state\"}";
		m_Port = 0;
		m_StartFinished = false;
		m_StartSucceeded = false;
	}

	m_StopRequested.store(false);
	m_ServerThread = std::thread(&MonitoringServer::Run, this, preferredPort);

	std::unique_lock<std::mutex> lock(m_StateMutex);
	m_StartCondition.wait_for(lock,
	                          std::chrono::seconds(2),
	                          [this]()
	                          {
		                          return m_StartFinished;
	                          });
	return m_StartFinished && m_StartSucceeded;
}

void MonitoringServer::Stop()
{
	m_StopRequested.store(true);

	if (m_ServerThread.joinable())
	{
		m_ServerThread.join();
	}

	m_Running.store(false);
}

void MonitoringServer::Publish(const MonitoringSnapshot& snapshot)
{
	std::string json = BuildSnapshotJson(snapshot);
	std::lock_guard<std::mutex> lock(m_StateMutex);
	m_SnapshotJson.swap(json);
}

void MonitoringServer::OpenDashboard() const
{
	if (!m_Running.load())
	{
		return;
	}

	std::string url = GetUrl();
	ShellExecuteA(NULL, "open", url.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

bool MonitoringServer::IsRunning() const
{
	return m_Running.load();
}

std::string MonitoringServer::GetUrl() const
{
	std::lock_guard<std::mutex> lock(m_StateMutex);
	return "http://127.0.0.1:" + std::to_string(m_Port) + "/";
}

void MonitoringServer::Run(unsigned short preferredPort)
{
	WSADATA socketData;
	SOCKET listenSocket = INVALID_SOCKET;
	bool initialized = WSAStartup(MAKEWORD(2, 2), &socketData) == 0;

	if (initialized)
	{
		listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	}

	if (listenSocket != INVALID_SOCKET)
	{
		BOOL exclusiveAddress = TRUE;
		setsockopt(listenSocket,
		           SOL_SOCKET,
		           SO_EXCLUSIVEADDRUSE,
		           reinterpret_cast<const char*>(&exclusiveAddress),
		           sizeof(exclusiveAddress));

		for (unsigned short offset = 0; offset < PORT_SEARCH_COUNT; ++offset)
		{
			unsigned short candidatePort = static_cast<unsigned short>(preferredPort + offset);
			sockaddr_in address = {};
			address.sin_family = AF_INET;
			address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
			address.sin_port = htons(candidatePort);

			if (bind(listenSocket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0)
			{
				std::lock_guard<std::mutex> lock(m_StateMutex);
				m_Port = candidatePort;
				break;
			}
		}
	}

	bool listening = listenSocket != INVALID_SOCKET && m_Port != 0 && listen(listenSocket, SOMAXCONN) == 0;

	{
		std::lock_guard<std::mutex> lock(m_StateMutex);
		m_StartSucceeded = listening;
		m_StartFinished = true;
	}
	m_Running.store(listening);
	m_StartCondition.notify_all();

	while (listening && !m_StopRequested.load())
	{
		fd_set readSockets;
		FD_ZERO(&readSockets);
		FD_SET(listenSocket, &readSockets);
		timeval timeout = {};
		timeout.tv_usec = 200000;

		int readySocketCount = select(0, &readSockets, NULL, NULL, &timeout);
		if (readySocketCount <= 0)
		{
			continue;
		}

		SOCKET clientSocket = accept(listenSocket, NULL, NULL);
		if (clientSocket == INVALID_SOCKET)
		{
			continue;
		}

		DWORD receiveTimeoutMs = 1000;
		setsockopt(clientSocket,
		           SOL_SOCKET,
		           SO_RCVTIMEO,
		           reinterpret_cast<const char*>(&receiveTimeoutMs),
		           sizeof(receiveTimeoutMs));

		char requestBuffer[REQUEST_BUFFER_SIZE] = {};
		int receivedBytes = recv(clientSocket, requestBuffer, REQUEST_BUFFER_SIZE - 1, 0);
		std::string requestPath;

		if (receivedBytes > 0)
		{
			std::istringstream request(std::string(requestBuffer, receivedBytes));
			std::string method;
			request >> method >> requestPath;

			if (method != "GET")
			{
				requestPath.clear();
			}

			size_t queryStart = requestPath.find('?');
			if (queryStart != std::string::npos)
			{
				requestPath.erase(queryStart);
			}
		}

		if (requestPath == "/" || requestPath == "/index.html")
		{
			SendHttpResponse(clientSocket, "200 OK", "text/html; charset=utf-8", m_DashboardHtml);
		}
		else if (requestPath == "/api/state")
		{
			std::string snapshotJson;
			{
				std::lock_guard<std::mutex> lock(m_StateMutex);
				snapshotJson = m_SnapshotJson;
			}
			SendHttpResponse(clientSocket, "200 OK", "application/json; charset=utf-8", snapshotJson);
		}
		else if (requestPath == "/health")
		{
			SendHttpResponse(clientSocket, "200 OK", "application/json; charset=utf-8", "{\"ok\":true}");
		}
		else
		{
			SendHttpResponse(clientSocket, "404 Not Found", "text/plain; charset=utf-8", "Not found");
		}

		shutdown(clientSocket, SD_BOTH);
		closesocket(clientSocket);
	}

	if (listenSocket != INVALID_SOCKET)
	{
		closesocket(listenSocket);
	}

	if (initialized)
	{
		WSACleanup();
	}

	m_Running.store(false);
}

std::string MonitoringServer::BuildSnapshotJson(const MonitoringSnapshot& snapshot) const
{
	std::ostringstream json;
	json << std::fixed << std::setprecision(2);
	json << "{";
	json << "\"schema_version\":1,";
	json << "\"sequence\":" << snapshot.sequence << ",";
	json << "\"world_time_seconds\":" << snapshot.worldTimeSeconds << ",";
	json << "\"quest\":{";
	json << "\"id\":\"" << EscapeJson(snapshot.questId) << "\",";
	json << "\"label\":\"" << EscapeJson(snapshot.questLabel) << "\"},";
	json << "\"counts\":{";
	json << "\"npc\":" << snapshot.npcCount << ",";
	json << "\"monitoring_entities\":" << snapshot.monitoringEntityCount << ",";
	json << "\"mobs_total\":" << snapshot.mobCount << ",";
	json << "\"mobs_alive\":" << snapshot.activeMobCount << ",";
	json << "\"mobs_defeated\":" << snapshot.mobCount - snapshot.activeMobCount << "},";
	json << "\"combat\":{";
	json << "\"selected_core\":\"" << EscapeJson(snapshot.selectedCore) << "\",";
	json << "\"unlocked_cores\":[";

	for (size_t index = 0; index < snapshot.unlockedCores.size(); ++index)
	{
		if (index > 0)
		{
			json << ",";
		}

		json << "\"" << EscapeJson(snapshot.unlockedCores[index]) << "\"";
	}

	json << "],";
	json << "\"boss_alive\":" << (snapshot.bossAlive ? "true" : "false") << ",";
	json << "\"boss_health_ratio\":" << snapshot.bossHealthRatio << ",";
	json << "\"dodge_cooldown_seconds\":" << snapshot.dodgeCooldownSeconds << "},";
	json << "\"settlements\":[";

	for (size_t index = 0; index < snapshot.settlements.size(); ++index)
	{
		const MonitoringSettlementState& settlement = snapshot.settlements[index];

		if (index > 0)
		{
			json << ",";
		}

		json << "{";
		json << "\"id\":\"" << EscapeJson(settlement.id) << "\",";
		json << "\"name\":\"" << EscapeJson(settlement.name) << "\",";
		json << "\"mood\":\"" << EscapeJson(settlement.mood) << "\",";
		json << "\"population\":" << settlement.population << ",";
		json << "\"rumor\":\"" << EscapeJson(settlement.rumor) << "\",";
		json << "\"tendency\":\"" << EscapeJson(settlement.tendency) << "\",";
		json << "\"safety\":" << settlement.safety << ",";
		json << "\"pollution\":" << settlement.pollution << ",";
		json << "\"resident_population\":" << settlement.population << ",";
		json << "\"present_npc_count\":" << settlement.presentPopulation << ",";
		json << "\"traveling_resident_count\":" << settlement.travelingResidents << ",";
		json << "\"last_rumor_delivery_world_time_seconds\":" << settlement.lastRumorTime << ",";
		json << "\"atmosphere\":{\"dominant_mood\":\"" << EscapeJson(settlement.mood) << "\",";
		json << "\"fear\":" << settlement.fear << ",\"hope\":" << settlement.hope << ",";
		json << "\"solidarity\":" << settlement.solidarity << ",\"tension\":" << settlement.tension << ",";
		json << "\"anger\":" << settlement.anger << ",\"safety\":" << settlement.safety << ",";
		json << "\"rumor_pressure\":" << settlement.rumorPressure << ",";
		json << "\"sample_npc_count\":" << settlement.presentPopulation << ",";
		json << "\"last_aggregate_world_time_seconds\":" << settlement.lastAggregateTime << ",";
		json << "\"last_delivered_rumor_event_id\":" << settlement.lastRumorEvent << ",";
		json << "\"mood_distribution\":{";
		for (size_t mood = 0; mood < settlement.moodDistribution.size(); ++mood)
		{
			if (mood)
			{
				json << ",";
			}
			json << "\"" << EscapeJson(settlement.moodDistribution[mood].first)
			     << "\":" << settlement.moodDistribution[mood].second;
		}
		json << "}}";
		json << "}";
	}

	json << "],\"npcs\":[";

	for (size_t index = 0; index < snapshot.npcs.size(); ++index)
	{
		const MonitoringNpcState& npc = snapshot.npcs[index];

		if (index > 0)
		{
			json << ",";
		}

		json << "{";
		json << "\"id\":\"" << EscapeJson(npc.id) << "\",";
		json << "\"name\":\"" << EscapeJson(npc.name) << "\",";
		json << "\"role\":\"" << EscapeJson(npc.role) << "\",";
		json << "\"faction\":\"" << EscapeJson(npc.faction) << "\",";
		json << "\"region\":\"" << EscapeJson(npc.region) << "\",";
		json << "\"status\":\"" << EscapeJson(npc.status) << "\",";
		json << "\"activity\":\"" << EscapeJson(npc.activity) << "\",";
		json << "\"position\":{\"x\":" << npc.positionX << ",\"z\":" << npc.positionZ << "},";
		json << "\"health_ratio\":" << npc.healthRatio << ",";
		json << "\"relationship\":" << npc.relationship << ",";
		json << "\"is_character\":" << (npc.isCharacter ? "true" : "false");
		json << "}";
	}

	json << "]}";
	return json.str();
}

std::string MonitoringServer::ReadDashboardFile(const std::string& dashboardFilePath) const
{
	std::ifstream file(dashboardFilePath, std::ios::binary);
	if (!file)
	{
		std::cerr << "모니터링 대시보드 파일을 읽지 못했습니다: " << dashboardFilePath << std::endl;
		return std::string();
	}

	std::ostringstream contents;
	contents << file.rdbuf();
	return contents.str();
}
