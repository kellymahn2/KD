#pragma once
#include "Kaidel/Audio/AudioBus.h"

#include <xaudio2.h>

namespace Kaidel
{
	struct WindowsAudioBus : AudioBus
	{
		virtual ~WindowsAudioBus();
		
		IXAudio2SubmixVoice* Voice;
	};
}
