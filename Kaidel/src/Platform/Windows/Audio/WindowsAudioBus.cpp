#include "KDpch.h"
#include "WindowsAudioBus.h"

namespace Kaidel
{
	WindowsAudioBus::~WindowsAudioBus()
	{
		Voice->DestroyVoice();
	}
}
