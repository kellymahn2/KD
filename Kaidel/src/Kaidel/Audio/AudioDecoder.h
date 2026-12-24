
#pragma once
#include "Kaidel/Core/Base.h"

#include <minimp3.h>
#include <minimp3_ex.h>
#include "dr_wav.h"

namespace Kaidel
{
    typedef int16_t PCM;

    enum class AudioDecoderType
    {
        None = 0,
        Wav,
        Mp3
    };

	struct AudioInfo
	{
		uint32_t Channels;
		uint32_t SampleRate;
		//Total samples, byte size is TotalSamples * Channels * sizeof(PCM)
		uint32_t TotalSamples;
	};

	//TODO: add move semantics and delete copy.
    class AudioDecoder
    {
    public:
        static constexpr uint64_t SamplesPerFrame = 1152;

		AudioDecoder() = default;

        AudioDecoder(const void* rawData, uint64_t dataSize, AudioDecoderType type, const AudioInfo* info = nullptr);
        ~AudioDecoder();

		bool DecodeFrame(PCM* out);
		uint64_t DecodeNFrames(PCM* out, uint64_t n);
		void SeekDecoderToFrame(uint64_t to);

		uint64_t GetCurrentFrame() const { return m_CurrentFrame; }

		const AudioInfo& GetInfo() const { return m_Info; }
		
		uint64_t BufferLengthForNFrames(uint64_t n = 1) const { return n == -1 ? m_Info.TotalSamples * m_Info.Channels : n * SamplesPerFrame * m_Info.Channels; }

		AudioDecoder(const AudioDecoder&) = delete;
		AudioDecoder& operator=(const AudioDecoder&) = delete;

		AudioDecoder(AudioDecoder&& other) noexcept;
		AudioDecoder& operator=(AudioDecoder&& other) noexcept;
    private:
        union Decoder
        {
			drwav Wav{};
			struct _MP3
			{
				mp3dec_t Mp3{};
				uint64_t Decoded = 0;
			} Mp3;

            Decoder() {}
            ~Decoder() {}
        };

		Decoder m_Decoder{};

        AudioDecoderType m_Type = AudioDecoderType::None;

		AudioInfo m_Info;

		uint8_t* m_RawData = nullptr;
		uint64_t m_DataSize = 0;
		
		uint64_t m_CurrentFrame = -1;
    };
}
