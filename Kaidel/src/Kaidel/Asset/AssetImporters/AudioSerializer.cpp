#include "KDpch.h"
#include "AudioSerializer.h"

#ifdef KD_PLATFORM_WINDOWS
#include "Platform/Windows/Audio/XAudioEngine.h"
#endif

namespace Kaidel
{
	
	void AudioSerializer::Serialize(const Path& path, Ref<AudioClip> audio, MetadataFile* mtdFile)
	{
		
	}


	void AudioSerializer::Deserialize(Ref<AudioClip> audio, const Path& path, MetadataFile* mtdFile)
	{
		audio->m_Data = Utils::ReadContents(path);

		auto type = path.extension() == ".mp3" ? AudioDecoderType::Mp3 : AudioDecoderType::Wav;

		audio->m_Type = type;

		AudioDecoder dec(audio->m_Data.Data, audio->m_Data.Length, type);

		audio->m_AudioFormat.ChannelCount = dec.GetInfo().Channels;
		audio->m_AudioFormat.Length = dec.GetInfo().TotalSamples / (float)dec.GetInfo().SampleRate;
		audio->m_AudioFormat.SamplesPerSecond = dec.GetInfo().SampleRate;
		audio->m_AudioFormat.SampleCount = dec.GetInfo().TotalSamples;


		//TODO: Deserialize Mode.
		
		switch (audio->m_Mode)
		{
		case AudioMode::Ram: 
		{
			uint64_t l = dec.BufferLengthForNFrames(-1);
			PCM* p = new PCM[l];

			dec.DecodeNFrames(p, -1);

			audio->m_Data = Utils::ManagedBuffer(p, l);
		} break;
		//Nothing to do.
		case AudioMode::CompressedRam: break;
		//Not Supported. 
		// TODO: add support.
		case AudioMode::Stream: KD_ASSERT(false); break;
		}
	}

}
