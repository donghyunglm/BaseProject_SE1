#include "stdafx.h"
#include "AudioEngine.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <vector>

#pragma comment(lib, "winmm.lib")

namespace
{
	const float AUDIO_PI = 3.14159265359f;
	const int BGM_SAMPLE_RATE = 22050;
	const int BGM_SECONDS = 8;

	struct CachedWav
	{
		WAVEFORMATEX format{};
		std::vector<char> samples;
		bool loaded = false;
	};

	struct SoundVoice
	{
		HWAVEOUT handle = NULL;
		WAVEHDR header{};
		bool active = false;
	};

	std::map<std::wstring, CachedWav> g_AudioSfxCache;
	SoundVoice g_AudioSfxVoices[8];
	HWAVEOUT g_AudioBgmHandle = NULL;
	WAVEHDR g_AudioBgmHeader{};
	bool g_AudioBgmActive = false;
	std::vector<short> g_BgmTracks[4];

	bool LoadWavFile(const std::wstring& path, CachedWav& out)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
		{
			return false;
		}
		char riff[12] = {};
		file.read(riff, 12);
		if (!file || memcmp(riff, "RIFF", 4) != 0 || memcmp(riff + 8, "WAVE", 4) != 0)
		{
			return false;
		}
		bool hasFmt = false;
		bool hasData = false;
		while (file && (!hasFmt || !hasData))
		{
			char chunkId[4] = {};
			unsigned int chunkSize = 0;
			file.read(chunkId, 4);
			file.read(reinterpret_cast<char*>(&chunkSize), 4);
			if (!file)
			{
				break;
			}
			if (memcmp(chunkId, "fmt ", 4) == 0 && chunkSize >= 16)
			{
				std::vector<char> fmtBuf(chunkSize);
				file.read(fmtBuf.data(), chunkSize);
				memcpy(&out.format, fmtBuf.data(), std::min(sizeof(WAVEFORMATEX), fmtBuf.size()));
				out.format.cbSize = 0;
				hasFmt = true;
			}
			else if (memcmp(chunkId, "data", 4) == 0 && chunkSize > 0 && chunkSize <= 4 * 1024 * 1024)
			{
				out.samples.resize(chunkSize);
				file.read(out.samples.data(), chunkSize);
				hasData = static_cast<bool>(file);
			}
			else
			{
				file.seekg(chunkSize, std::ios::cur);
			}
			if (chunkSize & 1)
			{
				file.seekg(1, std::ios::cur);
			}
		}
		out.loaded = hasFmt && hasData;
		return out.loaded;
	}

	short FloatToSample(float v)
	{
		float clamped = std::max(-0.95f, std::min(0.95f, v));
		return static_cast<short>(clamped * 32000.f);
	}

	void BuildBgmTrack(BgmMood mood, std::vector<short>& pcm)
	{
		const int totalFrames = BGM_SAMPLE_RATE * BGM_SECONDS;
		pcm.assign(static_cast<size_t>(totalFrames) * 2, 0);

		for (int i = 0; i < totalFrames; ++i)
		{
			float t = static_cast<float>(i) / static_cast<float>(BGM_SAMPLE_RATE);
			float loopPhase = t / static_cast<float>(BGM_SECONDS);
			// Gentle crossfade window only at extreme 0.08s ends to guarantee click-free looping
			float edge = 1.f;
			if (t < 0.08f)
			{
				edge = t / 0.08f;
			}
			else if (t > static_cast<float>(BGM_SECONDS) - 0.08f)
			{
				edge = (static_cast<float>(BGM_SECONDS) - t) / 0.08f;
			}
			float left = 0.f;
			float right = 0.f;

			if (mood == BGM_SETTLEMENT)
			{
				// Warm postwar shelter pad: D minor9 -> F major7 breathing slowly
				bool secondHalf = (t >= 4.f);
				float root = secondHalf ? 174.61f : 146.83f;   // F3 / D3
				float third = secondHalf ? 220.00f : 174.61f;  // A3 / F3
				float fifth = secondHalf ? 261.63f : 220.00f;  // C4 / A3
				float ninth = secondHalf ? 329.63f : 329.63f;  // E4
				float swell = 0.55f + 0.45f * sinf(loopPhase * 4.f * AUDIO_PI - AUDIO_PI * 0.5f);
				float padL = sinf(2.f * AUDIO_PI * root * t) * 0.34f +
				             sinf(2.f * AUDIO_PI * third * t + 0.4f) * 0.22f +
				             sinf(2.f * AUDIO_PI * fifth * t * 1.002f) * 0.16f;
				float padR = sinf(2.f * AUDIO_PI * root * t * 0.998f) * 0.34f +
				             sinf(2.f * AUDIO_PI * fifth * t) * 0.22f +
				             sinf(2.f * AUDIO_PI * ninth * t + 1.1f) * 0.14f;

				// Soft distant bell chime every 2 seconds
				float bellLocal = fmodf(t, 2.f);
				int bellStep = static_cast<int>(t / 2.f) % 4;
				const float bellNotes[4] = {587.33f, 659.25f, 523.25f, 440.00f};
				float bellEnv = expf(-bellLocal * 3.2f);
				float bell = sinf(2.f * AUDIO_PI * bellNotes[bellStep] * t) * bellEnv * 0.14f;

				left = (padL * swell + bell * 0.8f) * 0.16f;
				right = (padR * swell + bell * 1.1f) * 0.16f;
			}
			else if (mood == BGM_WASTELAND)
			{
				// Dark lonely frontier sub-drone (A1 + E2) with slow radar pulse
				float sub = sinf(2.f * AUDIO_PI * 55.0f * t) * 0.48f +
				            sinf(2.f * AUDIO_PI * 82.41f * t + 0.5f) * 0.24f;
				float breath = 0.58f + 0.42f * sinf(2.f * AUDIO_PI * 0.25f * t);
				float shimmer = sinf(2.f * AUDIO_PI * 220.0f * t + sinf(t * 1.5f) * 0.4f) * 0.12f *
				                (0.5f + 0.5f * sinf(2.f * AUDIO_PI * 0.5f * t));
				float pingLocal = fmodf(t + 1.2f, 4.f);
				float pingEnv = expf(-pingLocal * 4.5f);
				float ping = sinf(2.f * AUDIO_PI * 493.88f * t) * pingEnv * 0.10f;

				left = (sub * breath + shimmer + ping * 0.7f) * 0.18f;
				right = (sub * breath * 0.96f - shimmer * 0.7f + ping * 1.1f) * 0.18f;
			}
			else if (mood == BGM_BOSS)
			{
				// Driving 120 BPM dark tactical boss pulse (2 beats/sec -> 16 beats per 8s)
				float beatTime = fmodf(t, 0.5f);
				float sixteenth = fmodf(t, 0.125f);
				int bar = static_cast<int>(t / 2.f) % 4;
				const float bassRoots[4] = {73.42f, 73.42f, 65.41f, 82.41f}; // D2, D2, C2, E2
				float bassFreq = bassRoots[bar];

				// Punchy synthetic kick on every beat
				float kickFreq = 115.f * expf(-beatTime * 18.f) + 42.f;
				float kickEnv = expf(-beatTime * 10.f);
				float kick = sinf(2.f * AUDIO_PI * kickFreq * beatTime) * kickEnv * 0.48f;

				// 16th-note driving dark synth bass
				float bassEnv = expf(-sixteenth * 12.f);
				float saw = sinf(2.f * AUDIO_PI * bassFreq * t) +
				            0.45f * sinf(4.f * AUDIO_PI * bassFreq * t) +
				            0.22f * sinf(6.f * AUDIO_PI * bassFreq * t);
				float bass = saw * bassEnv * 0.24f;

				// Tense minor ostinato arpeggio
				int arpStep = static_cast<int>(t / 0.25f) % 8;
				const float arpMult[8] = {1.f, 1.189f, 1.498f, 1.335f, 1.f, 1.498f, 1.782f, 1.498f};
				float arpLocal = fmodf(t, 0.25f);
				float arpEnv = expf(-arpLocal * 9.f);
				float arpFreq = bassFreq * 4.f * arpMult[arpStep];
				float arp = sinf(2.f * AUDIO_PI * arpFreq * t) * arpEnv * 0.14f;

				left = (kick + bass + arp * 0.85f) * 0.24f;
				right = (kick + bass * 0.94f + arp * 1.15f) * 0.24f;
			}

			pcm[static_cast<size_t>(i) * 2] = FloatToSample(left * edge);
			pcm[static_cast<size_t>(i) * 2 + 1] = FloatToSample(right * edge);
		}
	}
} // namespace

void AudioEngine::Initialize(bool silentMode)
{
	m_SilentMode = silentMode;
	m_BgmMuted = false;
	m_ActiveMood = BGM_NONE;
	m_PendingMood = BGM_NONE;
	m_MoodHoldTimer = 0.f;
}

void AudioEngine::EnsureBgmTracksGenerated()
{
	if (m_TracksGenerated)
	{
		return;
	}
	BuildBgmTrack(BGM_SETTLEMENT, g_BgmTracks[BGM_SETTLEMENT]);
	BuildBgmTrack(BGM_WASTELAND, g_BgmTracks[BGM_WASTELAND]);
	BuildBgmTrack(BGM_BOSS, g_BgmTracks[BGM_BOSS]);
	m_TracksGenerated = true;
}

void AudioEngine::StopBgmVoice()
{
	if (g_AudioBgmHandle != NULL)
	{
		waveOutReset(g_AudioBgmHandle);
		if (g_AudioBgmActive)
		{
			waveOutUnprepareHeader(g_AudioBgmHandle, &g_AudioBgmHeader, sizeof(WAVEHDR));
		}
		waveOutClose(g_AudioBgmHandle);
		g_AudioBgmHandle = NULL;
		g_AudioBgmActive = false;
	}
	m_ActiveMood = BGM_NONE;
}

void AudioEngine::StartBgmVoice(BgmMood mood)
{
	if (m_SilentMode || m_BgmMuted || mood == BGM_NONE)
	{
		return;
	}
	EnsureBgmTracksGenerated();
	StopBgmVoice();

	const std::vector<short>& track = g_BgmTracks[mood];
	if (track.empty())
	{
		return;
	}
	WAVEFORMATEX fmt{};
	fmt.wFormatTag = WAVE_FORMAT_PCM;
	fmt.nChannels = 2;
	fmt.nSamplesPerSec = BGM_SAMPLE_RATE;
	fmt.wBitsPerSample = 16;
	fmt.nBlockAlign = fmt.nChannels * (fmt.wBitsPerSample / 8);
	fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;

	if (waveOutOpen(&g_AudioBgmHandle, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
	{
		g_AudioBgmHandle = NULL;
		return;
	}
	memset(&g_AudioBgmHeader, 0, sizeof(WAVEHDR));
	g_AudioBgmHeader.lpData = const_cast<LPSTR>(reinterpret_cast<const char*>(track.data()));
	g_AudioBgmHeader.dwBufferLength = static_cast<DWORD>(track.size() * sizeof(short));
	g_AudioBgmHeader.dwFlags = WHDR_BEGINLOOP | WHDR_ENDLOOP;
	g_AudioBgmHeader.dwLoops = 0xFFFFFFFFu;
	if (waveOutPrepareHeader(g_AudioBgmHandle, &g_AudioBgmHeader, sizeof(WAVEHDR)) == MMSYSERR_NOERROR &&
	    waveOutWrite(g_AudioBgmHandle, &g_AudioBgmHeader, sizeof(WAVEHDR)) == MMSYSERR_NOERROR)
	{
		g_AudioBgmActive = true;
		m_ActiveMood = mood;
	}
	else
	{
		waveOutClose(g_AudioBgmHandle);
		g_AudioBgmHandle = NULL;
	}
}

void AudioEngine::UpdateBgm(BgmMood desiredMood, float deltaTime)
{
	if (m_SilentMode || m_BgmMuted)
	{
		if (g_AudioBgmHandle != NULL)
		{
			StopBgmVoice();
		}
		return;
	}
	if (desiredMood == m_ActiveMood)
	{
		m_PendingMood = desiredMood;
		m_MoodHoldTimer = 0.f;
		return;
	}
	if (desiredMood != m_PendingMood)
	{
		m_PendingMood = desiredMood;
		m_MoodHoldTimer = 0.f;
		return;
	}
	m_MoodHoldTimer += deltaTime;
	float requiredHold = (m_ActiveMood == BGM_NONE || desiredMood == BGM_BOSS) ? 0.15f : 0.75f;
	if (m_MoodHoldTimer >= requiredHold)
	{
		StartBgmVoice(desiredMood);
		m_MoodHoldTimer = 0.f;
	}
}

void AudioEngine::SetBgmMuted(bool muted)
{
	m_BgmMuted = muted;
	if (muted)
	{
		StopBgmVoice();
	}
}

bool AudioEngine::IsBgmMuted() const
{
	return m_BgmMuted;
}

void AudioEngine::ToggleBgmMuted()
{
	SetBgmMuted(!m_BgmMuted);
}

void AudioEngine::PlaySfx(const std::wstring& path)
{
	if (m_SilentMode)
	{
		return;
	}
	auto it = g_AudioSfxCache.find(path);
	if (it == g_AudioSfxCache.end())
	{
		CachedWav wav;
		LoadWavFile(path, wav);
		it = g_AudioSfxCache.emplace(path, std::move(wav)).first;
	}
	if (!it->second.loaded)
	{
		PlaySoundW(path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
		return;
	}
	SoundVoice* chosen = nullptr;
	for (SoundVoice& voice : g_AudioSfxVoices)
	{
		if (voice.active && (voice.header.dwFlags & WHDR_DONE))
		{
			waveOutUnprepareHeader(voice.handle, &voice.header, sizeof(WAVEHDR));
			waveOutClose(voice.handle);
			voice.handle = NULL;
			voice.active = false;
		}
		if (!voice.active && chosen == nullptr)
		{
			chosen = &voice;
		}
	}
	if (chosen == nullptr)
	{
		chosen = &g_AudioSfxVoices[0];
		if (chosen->handle != NULL)
		{
			waveOutReset(chosen->handle);
			waveOutUnprepareHeader(chosen->handle, &chosen->header, sizeof(WAVEHDR));
			waveOutClose(chosen->handle);
			chosen->handle = NULL;
			chosen->active = false;
		}
	}
	if (waveOutOpen(&chosen->handle, WAVE_MAPPER, &it->second.format, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR)
	{
		memset(&chosen->header, 0, sizeof(WAVEHDR));
		chosen->header.lpData = const_cast<LPSTR>(it->second.samples.data());
		chosen->header.dwBufferLength = static_cast<DWORD>(it->second.samples.size());
		if (waveOutPrepareHeader(chosen->handle, &chosen->header, sizeof(WAVEHDR)) == MMSYSERR_NOERROR &&
		    waveOutWrite(chosen->handle, &chosen->header, sizeof(WAVEHDR)) == MMSYSERR_NOERROR)
		{
			chosen->active = true;
		}
		else
		{
			waveOutClose(chosen->handle);
			chosen->handle = NULL;
		}
	}
}

void AudioEngine::Shutdown()
{
	StopBgmVoice();
	for (SoundVoice& voice : g_AudioSfxVoices)
	{
		if (voice.handle != NULL)
		{
			waveOutReset(voice.handle);
			if (voice.active)
			{
				waveOutUnprepareHeader(voice.handle, &voice.header, sizeof(WAVEHDR));
			}
			waveOutClose(voice.handle);
			voice.handle = NULL;
			voice.active = false;
		}
	}
	g_AudioSfxCache.clear();
	for (int i = 0; i < 4; ++i)
	{
		g_BgmTracks[i].clear();
	}
	m_TracksGenerated = false;
}
