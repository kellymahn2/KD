#pragma once
#include "Kaidel/Core/Base.h"

#include "AudioClip.h"
#include "AudioBus.h"

namespace Kaidel
{
	using AudioPlaybackHandle = UUID;

	struct AudioState : IRCCounter<false>
	{
		bool Playing;

	};

	class AudioDevice {
	public:
		static inline AudioPlaybackHandle Invalid = 0;
		static void Init();
		static void Shutdown();

		static AudioPlaybackHandle Play(Ref<AudioClip> clip, UUID busID, float normalized = 0.0f, bool loop = false);

		static void Stop(AudioPlaybackHandle handle);

		static bool Seek(AudioPlaybackHandle handle, float normalized);

		static bool IsPlaying(AudioPlaybackHandle handle);

		static float GetPosition(AudioPlaybackHandle handle);
	};
}
