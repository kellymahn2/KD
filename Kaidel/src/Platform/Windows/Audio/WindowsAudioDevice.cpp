#include "KDpch.h"
#include "Kaidel/Audio/AudioDevice.h"
#include "Kaidel/Core/Application.h"
#include "Kaidel/Core/SafeList.h" 
#include <xaudio2.h>

#include <variant>
#include <iterator>

namespace Kaidel
{
	static const uint32_t s_BuffersInFlight = 3;
	static const uint32_t s_BufferFrameCount = 10;
	static const uint32_t s_SamplesPerFrame = 1152;

	struct AudioPlaybackInstance {
		AudioPlaybackHandle Handle;

		Ref<AudioClip> Clip;

		IXAudio2SourceVoice* Source;
		Scope<IXAudio2VoiceCallback> Callback;

		//Position to stream from on the next Stream command.
		uint64_t CurrentPosSamples;

		// Recorded when streaming starts; used by GetPosition to derive the playhead.
		uint64_t StartByte = 0;          // byte offset in the clip where this stream begins
		uint64_t SegmentBytes = 0;       // bytes submitted per loop (StartByte to end of clip)
		uint64_t SamplesPlayedBase = 0;  // voice's SamplesPlayed when this stream started

		bool Looping = false;

		uint32_t SeekCount = 0;

		virtual ~AudioPlaybackInstance() = default;
	};

	struct AudioCompressedPlaybackInstance : AudioPlaybackInstance
	{
		AudioDecoder Dec;

		struct Buffer
		{
			Utils::ManagedBuffer DecodedData = {};
			XAUDIO2_BUFFER XAudioBuffer{};
		};


		Buffer DecodeBuffers[s_BuffersInFlight] = {};

		uint32_t NextBuffer = 0;

		// Buffers submitted to the voice whose OnBufferEnd has not been handled yet.
		uint32_t BuffersQueued = 0;
		// Of those, the ones a seek flushed. Their Stream commands must be ignored.
		uint32_t PendingFlushEnds = 0;
		// Sample position where the current stream began. Used by GetPosition.
		uint64_t StartSample = 0;
		// Set once a non-looping clip has no more frames to decode.
		bool StreamEnded = false;
	};

	enum class AudioCommandType
	{
		Create,
		Stream,
		Stop,
		Finished,
	};

	struct AudioCommand {
		AudioCommandType Type;
		AudioPlaybackHandle Handle;

		struct _CreateData
		{
			Ref<AudioClip> Clip;
			float PositionNormalized;

			bool Looping = false;
		};

		struct _StreamData
		{
			//Set to a negative value if this is to continue streaming from the current position.
			bool Seek = false;
			bool Stream = false;
			// Normalized seek target (0..1). Used only when Seek is set.
			float Position = 0.0f;
		};

		std::variant<_CreateData, _StreamData> _Datas;

		auto& CreateData() { return std::get<0>(_Datas); }

		auto& StreamData() { return std::get<1>(_Datas); }

		template<typename T>
		AudioCommand(AudioCommandType type, AudioPlaybackHandle handle, const T& args)
			: Type(type), Handle(handle), _Datas(args)
		{
		}

		AudioCommand(AudioCommandType type, AudioPlaybackHandle handle)
			: Type(type), Handle(handle)
		{
		}
	};

	struct XAudioEngineData {
		IXAudio2* AudioEngine = nullptr;
		IXAudio2MasteringVoice* OutputDevice = nullptr;

		std::thread Thread;

		std::deque<AudioCommand> Commands;

		std::mutex CommandMutex;
		std::condition_variable CV;

		SafeList<Scope<AudioPlaybackInstance>> PlayingInstances;

		std::atomic<uint64_t> NextHandle = 1;

		bool Running = true;
	}*s_XAudioEngineData;

	template<typename T>
	static void SubmitCommand(AudioCommandType type, AudioPlaybackHandle handle, const T& args)
	{
		std::unique_lock<std::mutex> lock(s_XAudioEngineData->CommandMutex);

		s_XAudioEngineData->Commands.push_back(AudioCommand(type, handle, args));
	}

	static void SubmitCommand(AudioCommandType type, AudioPlaybackHandle handle)
	{
		std::unique_lock<std::mutex> lock(s_XAudioEngineData->CommandMutex);

		s_XAudioEngineData->Commands.push_back(AudioCommand(type, handle));
	}

	static void SignalThread()
	{
		s_XAudioEngineData->CV.notify_one();
	}

	static auto FindPlayback(AudioPlaybackHandle handle)
	{
		auto it = s_XAudioEngineData->PlayingInstances.begin();

		for (; it != s_XAudioEngineData->PlayingInstances.end(); ++it)
		{
			if ((*it)->Handle == handle)
			{
				return std::move(it);
			}
		}

		return s_XAudioEngineData->PlayingInstances.end();
	}

	class AudioRamCallback : public IXAudio2VoiceCallback
	{
	public:
		AudioRamCallback()
		{
		}

		// Called when XAudio2 starts processing a submitted audio buffer.
		//
		// This does NOT necessarily mean the audio is already audible.
		//
		// pBufferContext:
		// The custom context pointer provided through XAUDIO2_BUFFER::pContext
		// when the buffer was submitted.
		//
		// Useful for tracking which buffer has started playing.
		void STDMETHODCALLTYPE OnBufferStart(void* pBufferContext) override {}

		// Called when a looping audio buffer reaches the end of one loop
		// and is about to begin another iteration.
		//
		// This callback is only relevant when using XAUDIO2_LOOP_INFINITE
		// or a finite loop count.
		//
		// pBufferContext:
		// The custom context pointer associated with the buffer.
		//
		// Useful for tracking loop iterations or synchronizing events
		// with looping audio.
		void STDMETHODCALLTYPE OnLoopEnd(void* pBufferContext) override {}

		// Called when the audio stream reaches its end.
		//
		// This happens when the final buffer marked with
		// XAUDIO2_END_OF_STREAM has finished playing.
		//
		// Unlike OnBufferEnd, this indicates that the entire stream
		// has finished, rather than just an individual buffer.
		//
		// Useful for detecting when a sound or streaming track has
		// completely finished playback.
		void STDMETHODCALLTYPE OnStreamEnd() override {}

		// Called when XAudio2 finishes processing an audio buffer.
		//
		// This is particularly important for streaming audio.
		//
		// Once this callback occurs, XAudio2 no longer needs the
		// buffer's audio data, so its memory can be reused or released.
		//
		// pBufferContext:
		// The custom context pointer associated with the submitted buffer.
		//
		// Useful for scheduling another decoding job and refilling
		// an available streaming buffer.
		void STDMETHODCALLTYPE OnBufferEnd(void* pBufferContext) override
		{
			SubmitCommand(AudioCommandType::Finished, (uint64_t)pBufferContext);

			SignalThread();
		}

		// Called when an error occurs while processing a source voice.
		//
		// Error:
		// The HRESULT describing the error.
		//
		// pBufferContext:
		// The custom context pointer associated with the buffer
		// being processed when the error occurred.
		//
		// Useful for logging errors and handling playback failures.
		void STDMETHODCALLTYPE OnVoiceError(void* pBufferContext, HRESULT Error) override {}

		// Called when XAudio2 finishes an audio processing pass.
		//
		// An audio processing pass is a period during which XAudio2
		// processes voices and mixes their audio.
		//
		// Useful for profiling audio processing or collecting statistics.
		//
		// Avoid performing expensive operations here.
		void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}

		// Called when XAudio2 starts an audio processing pass.
		//
		// BytesRequired:
		// The number of bytes required for the voice's processing
		// during the current pass.
		//
		// Useful for monitoring processing requirements and
		// profiling audio workloads.
		//
		// Avoid blocking or doing expensive work here.
		void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32 BytesRequired) override {}
	};

	class AudioCompressedCallback : public IXAudio2VoiceCallback
	{
	public:
		AudioCompressedCallback()
		{
		}

		// Called when XAudio2 starts processing a submitted audio buffer.
		//
		// This does NOT necessarily mean the audio is already audible.
		//
		// pBufferContext:
		// The custom context pointer provided through XAUDIO2_BUFFER::pContext
		// when the buffer was submitted.
		//
		// Useful for tracking which buffer has started playing.
		void STDMETHODCALLTYPE OnBufferStart(void* pBufferContext) override {}

		// Called when a looping audio buffer reaches the end of one loop
		// and is about to begin another iteration.
		//
		// This callback is only relevant when using XAUDIO2_LOOP_INFINITE
		// or a finite loop count.
		//
		// pBufferContext:
		// The custom context pointer associated with the buffer.
		//
		// Useful for tracking loop iterations or synchronizing events
		// with looping audio.
		void STDMETHODCALLTYPE OnLoopEnd(void* pBufferContext) override {}

		// Called when the audio stream reaches its end.
		//
		// This happens when the final buffer marked with
		// XAUDIO2_END_OF_STREAM has finished playing.
		//
		// Unlike OnBufferEnd, this indicates that the entire stream
		// has finished, rather than just an individual buffer.
		//
		// Useful for detecting when a sound or streaming track has
		// completely finished playback.
		void STDMETHODCALLTYPE OnStreamEnd() override {}

		// Called when XAudio2 finishes processing an audio buffer.
		//
		// This is particularly important for streaming audio.
		//
		// Once this callback occurs, XAudio2 no longer needs the
		// buffer's audio data, so its memory can be reused or released.
		//
		// pBufferContext:
		// The custom context pointer associated with the submitted buffer.
		//
		// Useful for scheduling another decoding job and refilling
		// an available streaming buffer.
		void STDMETHODCALLTYPE OnBufferEnd(void* pBufferContext) override
		{

			AudioCommand::_StreamData sData{};
			sData.Stream = true;

			SubmitCommand(AudioCommandType::Stream, (uint64_t)pBufferContext, sData);

			SignalThread();
		}

		// Called when an error occurs while processing a source voice.
		//
		// Error:
		// The HRESULT describing the error.
		//
		// pBufferContext:
		// The custom context pointer associated with the buffer
		// being processed when the error occurred.
		//
		// Useful for logging errors and handling playback failures.
		void STDMETHODCALLTYPE OnVoiceError(void* pBufferContext, HRESULT Error) override {}

		// Called when XAudio2 finishes an audio processing pass.
		//
		// An audio processing pass is a period during which XAudio2
		// processes voices and mixes their audio.
		//
		// Useful for profiling audio processing or collecting statistics.
		//
		// Avoid performing expensive operations here.
		void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}

		// Called when XAudio2 starts an audio processing pass.
		//
		// BytesRequired:
		// The number of bytes required for the voice's processing
		// during the current pass.
		//
		// Useful for monitoring processing requirements and
		// profiling audio workloads.
		//
		// Avoid blocking or doing expensive work here.
		void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32 BytesRequired) override {}
	};

	static void CreateCommand(AudioCommand& cmd)
	{
		Scope<AudioPlaybackInstance> inst;

		auto clip = cmd.CreateData().Clip;
		auto& format = clip->GetAudioFormat();

		switch (clip->GetMode())
		{
		case AudioMode::Ram:
		{
			inst = CreateScope<AudioPlaybackInstance>();
			inst->Callback = CreateScope<AudioRamCallback>();
		} break;
		case AudioMode::CompressedRam:
		{
			auto cInst = CreateScope<AudioCompressedPlaybackInstance>();
			cInst->Callback = CreateScope<AudioCompressedCallback>();

			XAUDIO2_BUFFER buffer = {};
			buffer.pContext = (void*)(uint64_t)cmd.Handle;
			buffer.LoopCount = 0;
			buffer.LoopBegin = buffer.LoopLength = 0;

			for (uint32_t i = 0; i < s_BuffersInFlight; ++i)
			{
				cInst->DecodeBuffers[i].XAudioBuffer = buffer;

				uint64_t len = s_BufferFrameCount * s_SamplesPerFrame * format.ChannelCount * sizeof(PCM);

				cInst->DecodeBuffers[i].DecodedData = Utils::ManagedBuffer(new Byte[len], len);
			}

			SCOPED_TIMER("Decoder Init");

			AudioInfo inf{};
			inf.Channels = format.ChannelCount;
			inf.SampleRate = format.SamplesPerSecond;
			inf.TotalSamples = format.SampleCount;

			cInst->Dec = AudioDecoder(clip->GetBuffer().Data, clip->GetBuffer().Length, clip->GetType(), &inf);

			inst = std::move(cInst);
		} break;
		default:
			KD_CORE_ASSERT(false); break;
		}

		auto& instance = *inst;

		instance.Handle = cmd.Handle;

		instance.Looping = cmd.CreateData().Looping;

		instance.Clip = clip;

		instance.CurrentPosSamples = cmd.CreateData().PositionNormalized * clip->GetAudioFormat().SampleCount;

		if (clip->GetMode() == AudioMode::CompressedRam)
		{
			// Until a stream starts, the playhead is the requested position.
			((AudioCompressedPlaybackInstance&)instance).StartSample = instance.CurrentPosSamples;
		}

		WAVEFORMATEX wfx{};

		wfx.wFormatTag = WAVE_FORMAT_PCM;
		wfx.nChannels = format.ChannelCount;
		wfx.nSamplesPerSec = format.SamplesPerSecond;
		wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nChannels * sizeof(PCM);
		wfx.nBlockAlign = wfx.nChannels * sizeof(PCM);
		wfx.wBitsPerSample = sizeof(PCM) * 8;

		KD_CORE_ASSERT(
			s_XAudioEngineData->AudioEngine->CreateSourceVoice(
				&instance.Source, &wfx, 0,
				XAUDIO2_DEFAULT_FREQ_RATIO, instance.Callback.get(),
				NULL, NULL)
			== S_OK);

		s_XAudioEngineData->PlayingInstances.Insert(std::move(inst));
	}

	// Converts a normalized position to a sample index (samples per channel).
	static uint64_t SeekSample(const AudioPlaybackInstance& instance, float normalized)
	{
		const uint64_t total = instance.Clip->GetAudioFormat().SampleCount;
		uint64_t pos = (uint64_t)(normalized * (float)total);

		return pos > total ? total : pos;
	}

	static void DestroyPlayback(SafeList<Scope<AudioPlaybackInstance>>::Iterator& it)
	{
		auto& instance = *(*it);

		if (instance.Source)
		{
			instance.Source->DestroyVoice();
			instance.Source = nullptr;
		}

		Application::Get().SubmitToMainThread([it = std::move(it)]()
			{
				s_XAudioEngineData->PlayingInstances.Erase(it);
			});
	}

	static void StreamCommand(AudioCommand& cmd)
	{
		auto it = FindPlayback(cmd.Handle);

		if (it == s_XAudioEngineData->PlayingInstances.end())
		{
			return;
		}

		auto& instance = *(*it);

		switch (instance.Clip->GetMode())
		{
		case AudioMode::Ram:
		{
			KD_CORE_ASSERT(instance.Source);

			if (cmd.StreamData().Seek)
			{
				instance.CurrentPosSamples = SeekSample(instance, cmd.StreamData().Position);
			}

			// CurrentPosSamples is in samples, the buffer is indexed in bytes.
			uint64_t offset = instance.CurrentPosSamples * instance.Clip->GetAudioFormat().ChannelCount * sizeof(PCM);

			const uint64_t blockAlign = instance.Clip->GetAudioFormat().ChannelCount * sizeof(PCM);

			offset -= offset % blockAlign;

			XAUDIO2_BUFFER buffer = {};
			buffer.AudioBytes = instance.Clip->GetBuffer().Length - offset;
			buffer.pAudioData = instance.Clip->GetBuffer().Data + offset;
			buffer.pContext = (void*)(uint64_t)cmd.Handle;
			buffer.LoopCount = instance.Looping ? 255 : 0;
			buffer.LoopBegin = buffer.LoopLength = 0;
			buffer.Flags = XAUDIO2_END_OF_STREAM;

			instance.StartByte = offset;
			instance.SegmentBytes = buffer.AudioBytes;

			if (cmd.StreamData().Seek)
			{
				instance.SeekCount++;
			}

			instance.Source->Stop();
			instance.Source->FlushSourceBuffers();

			// Take the baseline after the flush, while the voice is stopped,
			// so this works whether or not XAudio2 resets the counter on flush.
			XAUDIO2_VOICE_STATE state{};
			instance.Source->GetState(&state);
			instance.SamplesPlayedBase = state.SamplesPlayed;

			KD_CORE_ASSERT(instance.Source->SubmitSourceBuffer(&buffer) == S_OK);

			instance.Source->Start();
		} break;
		case AudioMode::CompressedRam:
		{
			auto& sData = cmd.StreamData();

			auto& compressedInstance = (AudioCompressedPlaybackInstance&)instance;

			// Playback that already ended has had its voice destroyed; there is nothing to feed.
			if (!compressedInstance.Source)
				return;

			int streamCount = 1;

			//Seeking and initialization both (re)start the stream at the requested position.
			if (sData.Seek || !sData.Stream)
			{
				if (sData.Seek)
				{
					instance.CurrentPosSamples = SeekSample(instance, sData.Position);

					// Everything queued belongs to the old position. Stopping and flushing the
					// voice makes XAudio2 report each flushed buffer through OnBufferEnd, which
					// queues a Stream command. Those must be ignored, or they would decode from
					// the new position and advance it a second time.
					compressedInstance.PendingFlushEnds = compressedInstance.BuffersQueued;
					compressedInstance.Source->Stop();
					compressedInstance.Source->FlushSourceBuffers();
				}

				// The decoder only starts at frame boundaries.
				instance.CurrentPosSamples -= instance.CurrentPosSamples % s_SamplesPerFrame;
				compressedInstance.StartSample = instance.CurrentPosSamples;
				compressedInstance.StreamEnded = false;

				// SamplesPlayed is counted from the start of the stream. Take the baseline
				// after the flush, while the voice is stopped.
				XAUDIO2_VOICE_STATE state{};
				compressedInstance.Source->GetState(&state);
				compressedInstance.SamplesPlayedBase = state.SamplesPlayed;

				streamCount = s_BuffersInFlight;
				compressedInstance.NextBuffer = 0;

				compressedInstance.Source->Start();
			}
			else
			{
				// A buffer has finished playing, so it is no longer queued.
				compressedInstance.BuffersQueued--;

				if (compressedInstance.PendingFlushEnds > 0)
				{
					// Left over from a seek: refill nothing for it.
					compressedInstance.PendingFlushEnds--;
					streamCount = 0;
				}
			}

			for (int i = 0; i < streamCount; ++i)
			{
				//SCOPED_TIMER("Audio decode");
				auto& dec = compressedInstance.Dec;

				auto& currentBuf = compressedInstance.DecodeBuffers[compressedInstance.NextBuffer];

				//Same for both mp3 and wav files.
				static const constexpr uint32_t samplesPerFrame = 1152;

				uint64_t startFrame = instance.CurrentPosSamples / samplesPerFrame;
				uint64_t offsetInFrame = instance.CurrentPosSamples % samplesPerFrame;
				KD_CORE_ASSERT(offsetInFrame == 0);
				uint64_t blockAlign = instance.Clip->GetAudioFormat().ChannelCount * sizeof(PCM);

				dec.SeekDecoderToFrame(startFrame);

				uint64_t framesDecoded = dec.DecodeNFrames((PCM*)currentBuf.DecodedData.Data, s_BufferFrameCount);


				if (framesDecoded == 0)
				{
					// Wrap at most once per call. On an empty clip, decoding from 0 also yields nothing.
					if (instance.Looping && instance.CurrentPosSamples != 0)
					{
						//Reset to 0 and go back to the beginning of the audio, and don't consume this buffer.
						i--;
						instance.CurrentPosSamples = 0;
						continue;
					}

					// Not looping and past the last frame: queue nothing more. The buffers already
					// queued play out, and the last one's Stream command ends the playback.
					compressedInstance.StreamEnded = true;
					break;
				}


				uint64_t byteOffset = offsetInFrame * blockAlign;

				uint64_t samplesPerChannel = framesDecoded * samplesPerFrame;
				uint64_t bytes = samplesPerChannel * blockAlign;

				currentBuf.XAudioBuffer.pAudioData = currentBuf.DecodedData.Data + byteOffset;
				currentBuf.XAudioBuffer.AudioBytes = bytes - byteOffset;

				compressedInstance.NextBuffer = (compressedInstance.NextBuffer + 1) % s_BuffersInFlight;

				KD_CORE_ASSERT(bytes <= currentBuf.DecodedData.Length);
				KD_CORE_ASSERT(byteOffset <= bytes);

				compressedInstance.Source->SubmitSourceBuffer(&currentBuf.XAudioBuffer);
				compressedInstance.BuffersQueued++;
				//KD_CORE_INFO("Streamed from {} to {} samples", instance.CurrentPosSamples, instance.CurrentPosSamples + samplesNeeded);
				instance.CurrentPosSamples += samplesPerChannel;
			}

			// The clip has no more frames and every queued buffer has played: playback is over.
			if (compressedInstance.StreamEnded && compressedInstance.BuffersQueued == 0)
			{
				DestroyPlayback(it);
				return;
			}
		} break;
		default:
			KD_CORE_ASSERT(false); break;
		}
	}

	

	static void AudioLoop()
	{
		while (s_XAudioEngineData->Running)
		{
			std::unique_lock<std::mutex> lock(s_XAudioEngineData->CommandMutex);
			s_XAudioEngineData->CV.wait(lock, []() { return !s_XAudioEngineData->Commands.empty() || !s_XAudioEngineData->Running; });

			std::vector<AudioCommand> commands(std::make_move_iterator(s_XAudioEngineData->Commands.begin()),
				std::make_move_iterator(s_XAudioEngineData->Commands.end()));
			s_XAudioEngineData->Commands.clear();

			lock.unlock();

			for (auto& cmd : commands)
			{
				switch (cmd.Type)
				{
				case AudioCommandType::Create: CreateCommand(cmd); break;
				case AudioCommandType::Stream: StreamCommand(cmd); break;
				case AudioCommandType::Stop:
				{
					auto it = FindPlayback(cmd.Handle);

					if (it == s_XAudioEngineData->PlayingInstances.end())
					{
						break;
					}

					auto source = (*it)->Source;

					source->Stop();
					source->FlushSourceBuffers();

					DestroyPlayback(it);
				} break;
				case AudioCommandType::Finished:
				{
					// Playback has naturally reached its end.
					// No need to Stop() or FlushSourceBuffers().

					auto it = FindPlayback(cmd.Handle);

					if (it == s_XAudioEngineData->PlayingInstances.end())
					{
						return;
					}

					auto& instance = *(*it);

					if (instance.SeekCount)
					{
						instance.SeekCount--;
						continue;
					}

					DestroyPlayback(it);
				} break;
				default:
					KD_ASSERT(false); break;
				}
			}
		}
	}

	void AudioDevice::Init()
	{
		s_XAudioEngineData = new XAudioEngineData;
		KD_CORE_ASSERT(XAudio2Create(&s_XAudioEngineData->AudioEngine, 0, XAUDIO2_USE_DEFAULT_PROCESSOR) == S_OK);
		s_XAudioEngineData->AudioEngine->CreateMasteringVoice(&s_XAudioEngineData->OutputDevice);

		s_XAudioEngineData->Thread = std::thread(&AudioLoop);
	}


	void AudioDevice::Shutdown()
	{
		s_XAudioEngineData->OutputDevice->DestroyVoice();
		s_XAudioEngineData->Running = false;

		SignalThread();

		s_XAudioEngineData->Thread.join();

		delete s_XAudioEngineData->AudioEngine;
	}

	AudioPlaybackHandle AudioDevice::Play(Ref<AudioClip> clip, UUID busID, float normalized, bool loop)
	{
		AudioCommand::_CreateData cData;
		cData.Clip = clip;
		cData.PositionNormalized = normalized;
		cData.Looping = loop;

		AudioPlaybackHandle handle = s_XAudioEngineData->NextHandle++;

		SubmitCommand(AudioCommandType::Create, handle, cData);

		AudioCommand::_StreamData sData{};

		SubmitCommand(AudioCommandType::Stream, handle, sData);

		SignalThread();

		return handle;
	}

	void AudioDevice::Stop(AudioPlaybackHandle handle)
	{
		SubmitCommand(AudioCommandType::Stop, handle);

		SignalThread();
	}

	bool AudioDevice::Seek(AudioPlaybackHandle handle, float normalized)
	{
		auto it = FindPlayback(handle);

		if (it == s_XAudioEngineData->PlayingInstances.end())
		{
			return false;
		}

		// The audio thread applies the position when it handles the command, so the
		// position is never written from two threads at once.
		AudioCommand::_StreamData sData{};
		sData.Seek = true;
		sData.Position = normalized;

		SubmitCommand(AudioCommandType::Stream, handle, sData);

		SignalThread();

		return true;
	}

	bool AudioDevice::IsPlaying(AudioPlaybackHandle handle)
	{
		auto it = FindPlayback(handle);

		return it != s_XAudioEngineData->PlayingInstances.end();
	}

	float AudioDevice::GetPosition(AudioPlaybackHandle handle)
	{
		auto it = FindPlayback(handle);

		if (it == s_XAudioEngineData->PlayingInstances.end())
			return 0.0f;

		const auto& instance = *(*it);

		const auto& format = instance.Clip->GetAudioFormat();
		const uint64_t totalSamples = format.SampleCount;

		if (instance.Clip->GetMode() == AudioMode::CompressedRam)
		{
			if (totalSamples == 0)
				return 0.0f;

			const auto& compressed = (const AudioCompressedPlaybackInstance&)instance;

			XAUDIO2_VOICE_STATE state{};
			if (compressed.Source)
				compressed.Source->GetState(&state);

			// SamplesPlayed counts frames from the start of the current stream, which began at StartSample.
			// Before streaming starts nothing has played, so this is the requested position.
			const uint64_t played = state.SamplesPlayed - compressed.SamplesPlayedBase;
			uint64_t pos = compressed.StartSample + played;

			if (instance.Looping)
				pos %= totalSamples;
			else if (pos > totalSamples)
				pos = totalSamples;

			return (float)pos / (float)totalSamples;
		}

		// Created but not streaming yet: report the requested position.
		if (!instance.Source || instance.SegmentBytes == 0)
			return totalSamples ? (float)instance.CurrentPosSamples / (float)totalSamples : 0.0f;

		const uint64_t dataLength = instance.Clip->GetBuffer().Length;
		if (dataLength == 0)
			return 0.0f;

		const uint64_t blockAlign = instance.Clip->GetAudioFormat().ChannelCount * sizeof(PCM);

		XAUDIO2_VOICE_STATE state{};
		instance.Source->GetState(&state);

		// SamplesPlayed counts frames (one sample per channel).
		const uint64_t framesPlayed = state.SamplesPlayed - instance.SamplesPlayedBase;
		const uint64_t bytesPlayed = framesPlayed * blockAlign;

		const uint64_t bytePos = instance.StartByte + bytesPlayed % instance.SegmentBytes;
		return (float)bytePos / (float)dataLength;
	}
}
