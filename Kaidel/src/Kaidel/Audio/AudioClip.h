#pragma once
#include "Kaidel/Asset/Asset.h"

#include "AudioBus.h"
#include "AudioDecoder.h"

namespace Kaidel
{
	enum class AudioMode
	{
		//The entire decompressed audio is in the ram.
		Ram,
		//The entire compressed audio is in the ram.
		CompressedRam,
		//The compressed data is streamed from disk and decompressed.
		Stream
	};


	struct AudioFormat
	{
		uint64_t SampleCount;
		uint32_t SamplesPerSecond;
		uint32_t ChannelCount;
		float Length;
	};

	class AudioClip : public AssetBase
	{
	public:
		AudioClip() = default;

		

		const AudioFormat& GetAudioFormat() const { return m_AudioFormat; }
		DECL_ASSET_TYPE(AudioClip);

		const auto& GetBuffer() const { return m_Data; }

		AudioMode GetMode() const { return m_Mode; }

		void SetMode(AudioMode mode) { m_Mode = mode; }

		AudioDecoderType GetType() const { return m_Type; }

	protected:
		AudioFormat m_AudioFormat;

		Utils::ManagedBuffer m_Data;

		AudioMode m_Mode = AudioMode::CompressedRam;
		AudioDecoderType m_Type;

		friend class AudioSerializer;
	};
}
