//#pragma once
//
//#include "KDpch.h"
//
//#include "Kaidel/Audio/AudioClip.h"
//
//#include <xaudio2.h>
//
//namespace Kaidel {
//	class WindowsAudioClip : public AudioClip
//	{
//	public:
//		WindowsAudioClip() = default;
//		~WindowsAudioClip();
//
//		void Start() override;
//
//		void Stop() override;
//
//		virtual void SeekTo(float offset = 0.0f) override;
//
//		virtual float CurrentTime() override;
//
//		void Pause() override;
//
//		void UnPause() override;
//
//		const uint8_t* GetBuffer() const { return m_BufferData; }
//
//	private:
//		uint64_t GetCurrentSample();
//	private:
//		WAVEFORMATEX m_Format;
//		IXAudio2SourceVoice* m_SourceVoice = nullptr;
//		uint8_t* m_BufferData = nullptr;
//		uint64_t m_BufferSize = 0;
//		//XAUDIO2_BUFFER m_Buffer;
//		IXAudio2VoiceCallback* m_EventsCallback = nullptr;
//
//		uint64_t m_RunStartFrame = 0;
//		uint64_t m_SamplesAtRunStart = 0;
//
//		friend class XAudioEngine;
//	};
//}
