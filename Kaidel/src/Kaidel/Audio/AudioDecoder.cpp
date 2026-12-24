#include "KDpch.h"
#include "AudioDecoder.h"

#include <cstring>

namespace Kaidel
{
	AudioDecoder::AudioDecoder(
		const void* rawData,
		uint64_t dataSize,
		AudioDecoderType type, const AudioInfo* info)
		: m_Type(type)
	{
		KD_CORE_ASSERT(dataSize && rawData);

		m_DataSize = dataSize;
		m_RawData = (uint8_t*)rawData;

		memset(&m_Decoder, 0, sizeof(m_Decoder));

		switch (m_Type)
		{
		case AudioDecoderType::Wav:
		{
			drwav_init_memory(&m_Decoder.Wav, m_RawData, m_DataSize, nullptr);

			m_Info.Channels = m_Decoder.Wav.channels;
			m_Info.SampleRate = m_Decoder.Wav.sampleRate;
			m_Info.TotalSamples = m_Decoder.Wav.totalPCMFrameCount;
		} break;

		case AudioDecoderType::Mp3:
		{
			auto& mp3 = m_Decoder.Mp3;
			mp3dec_init(&mp3.Mp3);
			mp3.Decoded = 0;

			PCM tmp[MINIMP3_MAX_SAMPLES_PER_FRAME];
			uint64_t samples = 0;
			bool haveInfo = false;

			// Walk the whole stream once to count samples and read format info.
			if(info == nullptr)
			{
				SCOPED_TIMER("MP3 counter");
				while (mp3.Decoded < m_DataSize)
				{
					mp3dec_frame_info_t info{};
					int s = mp3dec_decode_frame(
						&mp3.Mp3,
						m_RawData + mp3.Decoded, m_DataSize - mp3.Decoded,
						tmp, &info);

					if (info.frame_bytes == 0)
						break; // no more frames

					mp3.Decoded += info.frame_bytes;

					if (!haveInfo && s > 0)
					{
						m_Info.Channels = info.channels;
						m_Info.SampleRate = info.hz;
						haveInfo = true;
					}

					samples += s; // per-channel samples
				}
			}
			else
			{
				m_Info = *info;
			}

			m_Info.TotalSamples = samples;

			// Reset to the start for normal decoding.
			mp3dec_init(&mp3.Mp3);
			mp3.Decoded = 0;
			m_CurrentFrame = 0;
		} break;
		}
	}

	AudioDecoder::AudioDecoder(AudioDecoder&& other) noexcept
		: m_Type(other.m_Type),
		m_Info(std::move(other.m_Info)),
		m_RawData(std::exchange(other.m_RawData, nullptr)),
		m_DataSize(std::exchange(other.m_DataSize, 0)),
		m_CurrentFrame(std::exchange(other.m_CurrentFrame, 0))
	{
		memcpy(&m_Decoder, &other.m_Decoder, sizeof(m_Decoder));
		other.m_Type = AudioDecoderType::None;
	}


	AudioDecoder& AudioDecoder::operator=(AudioDecoder&& other) noexcept
	{
		if (this == &other)
		{
			return *this;
		}

		if (m_Type == AudioDecoderType::Wav)
		{
			drwav_uninit(&m_Decoder.Wav);
		}

		m_Type = other.m_Type;
		m_Info = std::move(other.m_Info);
		m_RawData = std::exchange(other.m_RawData, nullptr);
		m_DataSize = std::exchange(other.m_DataSize, 0);
		m_CurrentFrame = std::exchange(other.m_CurrentFrame, 0);

		memcpy(&m_Decoder, &other.m_Decoder, sizeof(m_Decoder));
		other.m_Type = AudioDecoderType::None;

		return *this;
	}

	AudioDecoder::~AudioDecoder()
	{
		if (m_Type == AudioDecoderType::Wav)
			drwav_uninit(&m_Decoder.Wav);
	}

	bool AudioDecoder::DecodeFrame(PCM* out)
	{
		switch (m_Type)
		{
		case AudioDecoderType::Wav:
		{
			uint64_t read = drwav_read_pcm_frames_s16(
				&m_Decoder.Wav, SamplesPerFrame, out);

			if (read == 0)
				return false; // end of stream

			m_CurrentFrame++;
			return true;
		}

		case AudioDecoderType::Mp3:
		{
			auto& mp3 = m_Decoder.Mp3;

			while (mp3.Decoded < m_DataSize)
			{
				mp3dec_frame_info_t info{};
				int samples = mp3dec_decode_frame(
					&mp3.Mp3,
					m_RawData + mp3.Decoded, m_DataSize - mp3.Decoded,
					out, &info);

				if (info.frame_bytes == 0)
					break; // end of stream or unparseable tail

				mp3.Decoded += info.frame_bytes;

				if (samples > 0)
				{
					m_CurrentFrame++;
					return true;
				}
				// samples == 0 with frame_bytes > 0: skipped frame, keep going
			}

			return false;
		}
		}

		return false;
	}

	uint64_t AudioDecoder::DecodeNFrames(PCM* out, uint64_t n)
	{
		uint64_t countDecoded = 0;

		while (n)
		{
			if (!DecodeFrame(out))
				break; // end of stream

			countDecoded++;
			out += SamplesPerFrame * m_Info.Channels;
			--n;
		}

		return countDecoded;
	}

	void AudioDecoder::SeekDecoderToFrame(uint64_t to)
	{
		if (m_CurrentFrame == to)
			return;

		switch (m_Type)
		{
		case AudioDecoderType::Wav:
		{
			KD_ASSERT(drwav_seek_to_pcm_frame(&m_Decoder.Wav, to * SamplesPerFrame));

			m_CurrentFrame = to;
		} break;

		case AudioDecoderType::Mp3:
		{
			auto& mp3 = m_Decoder.Mp3;

			// MP3 frames depend on the bit reservoir, so seeking backward
			// means restarting from the beginning and decoding forward.
			if (m_CurrentFrame > to)
			{
				mp3dec_init(&mp3.Mp3);
				mp3.Decoded = 0;
				m_CurrentFrame = 0;
			}

			PCM tmp[MINIMP3_MAX_SAMPLES_PER_FRAME];

			while (m_CurrentFrame < to && mp3.Decoded < m_DataSize)
			{
				mp3dec_frame_info_t info{};
				int samples = mp3dec_decode_frame(
					&mp3.Mp3,
					m_RawData + mp3.Decoded, m_DataSize - mp3.Decoded,
					tmp, &info);

				if (info.frame_bytes == 0)
					break; // end of stream

				mp3.Decoded += info.frame_bytes;

				if (samples > 0)
					m_CurrentFrame++;
			}
		} break;
		}
	}
}
