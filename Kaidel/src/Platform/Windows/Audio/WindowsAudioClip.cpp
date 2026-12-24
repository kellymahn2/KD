//#include "KDpch.h"
//#include "WindowsAudioClip.h"
//#include "AudioSourceCallback.h"
//
//#include "XAudioEngine.h"
//
//#include <algorithm>
//
//namespace Kaidel {
//
//	namespace Utils
//	{
//		static void SubmitFromFrame(IXAudio2SourceVoice* voice, const uint8_t* data, uint64_t bufferSize,
//			uint64_t startByteIndex, uint64_t& runStartFrame, uint64_t& samplesAtRunStart,
//			uint64_t startFrame, uint32_t blockAlign, uint64_t samplesPlayedNow)
//		{
//			XAUDIO2_BUFFER buffer = {};
//			buffer.AudioBytes = bufferSize - startByteIndex;
//			buffer.pAudioData = data + startByteIndex;
//			buffer.Flags = XAUDIO2_END_OF_STREAM;
//
//
//			KD_CORE_ASSERT(voice->SubmitSourceBuffer(&buffer) == S_OK);
//
//			
//
//			runStartFrame = startFrame;
//			samplesAtRunStart = samplesPlayedNow;
//		}
//	}
//
//	WindowsAudioClip::~WindowsAudioClip()
//	{
//		m_SourceVoice->Stop();
//		m_SourceVoice->DestroyVoice();
//		delete m_EventsCallback;
//		delete[] m_BufferData;
//	}
//
//	void WindowsAudioClip::Start()
//	{
//		UINT32 startSampleIndex = m_RunStartFrame;
//		size_t startByteIndex = startSampleIndex * m_Format.nChannels * sizeof(int16_t);
//
//		if (m_BufferSize <= startByteIndex)
//			return;
//
//		m_SourceVoice->Stop();
//		m_SourceVoice->FlushSourceBuffers();
//
//		XAUDIO2_VOICE_STATE state{};
//		m_SourceVoice->GetState(&state);
//
//		Utils::SubmitFromFrame(m_SourceVoice, m_BufferData, m_BufferSize, startByteIndex,
//			m_RunStartFrame, m_SamplesAtRunStart, startSampleIndex, m_Format.nBlockAlign, state.SamplesPlayed);
//
//		m_SourceVoice->Start();
//		m_PlaybackState = AudioPlaybackState::Playing;
//	}
//
//	void WindowsAudioClip::Stop()
//	{
//		m_PlaybackState = AudioPlaybackState::Stopped;
//		m_SourceVoice->Stop();
//		m_SourceVoice->FlushSourceBuffers();
//		m_RunStartFrame = 0;
//		m_SamplesAtRunStart = 0;
//	//}
//
//	void WindowsAudioClip::Pause()
//	{
//		m_RunStartFrame = GetCurrentSample();
//		XAUDIO2_VOICE_STATE state{};
//		m_SourceVoice->GetState(&state);
//		m_SamplesAtRunStart = state.SamplesPlayed;
//
//		m_PlaybackState = AudioPlaybackState::Paused;
//		m_SourceVoice->Stop();
//	}
//
//	void WindowsAudioClip::UnPause()
//	{
//		m_SourceVoice->Start();
//		m_PlaybackState = AudioPlaybackState::Playing;
//	}
//
//	uint64_t WindowsAudioClip::GetCurrentSample()
//	{
//		uint64_t frame = m_RunStartFrame;
//
//		if (m_PlaybackState == AudioPlaybackState::Playing || m_PlaybackState == AudioPlaybackState::Paused)
//		{
//			XAUDIO2_VOICE_STATE state{};
//			m_SourceVoice->GetState(&state);
//			frame += state.SamplesPlayed - m_SamplesAtRunStart;
//		}
//
//		return frame;
//	}
//
//	void WindowsAudioClip::SeekTo(float offset)
//	{
//		offset = std::clamp(offset, 0.0f, 1.0f);
//		UINT32 startSampleIndex = offset * m_AudioFormat.Length * m_AudioFormat.SamplesPerSecond;
//		size_t startByteIndex = startSampleIndex * m_Format.nChannels * sizeof(int16_t);
//
//		if (m_BufferSize <= startByteIndex)
//		{
//			Stop();
//			return;
//		}
//
//		bool wasPlaying = m_PlaybackState == AudioPlaybackState::Playing;
//
//		m_SourceVoice->Stop();
//		m_SourceVoice->FlushSourceBuffers();
//
//		XAUDIO2_VOICE_STATE state{};
//		m_SourceVoice->GetState(&state);
//
//		Utils::SubmitFromFrame(m_SourceVoice, m_BufferData, m_BufferSize, startByteIndex,
//			m_RunStartFrame, m_SamplesAtRunStart, startSampleIndex, m_Format.nBlockAlign, state.SamplesPlayed);
//
//		if (wasPlaying)
//		{
//			m_SourceVoice->Start();
//			m_PlaybackState = AudioPlaybackState::Playing;
//		}
//	}
//
//	float WindowsAudioClip::CurrentTime()
//	{
//		uint64_t frame = GetCurrentSample();
//
//		return static_cast<float>(frame) / m_AudioFormat.SamplesPerSecond;
//	}
//
//}
