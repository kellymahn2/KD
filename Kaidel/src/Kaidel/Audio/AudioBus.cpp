#include "KDpch.h"
#include "AudioBus.h"
#include "Platform/Windows/Audio/XAudioEngine.h"

namespace Kaidel
{
	
	Ref<AudioBus> AudioBus::Create()
	{
#ifdef KD_PLATFORM_WINDOWS
		//return XAudioEngine::CreateAudioBus();
		return {};
#endif
	}
		
	static std::unordered_map<UUID, Ref<AudioBus>> s_Buses;
	
	void AudioBusManager::Init()
	{
	}


	void AudioBusManager::Shutdown()
	{
		s_Buses.clear();
	}


	Kaidel::Ref<Kaidel::AudioBus> AudioBusManager::CreateAudioBus(const std::string& name, UUID id /*= UUID()*/)
	{
		Ref<AudioBus> bus = AudioBus::Create();
		bus->Name = name;
		bus->ID = id;
		
		return s_Buses[id] = bus;
	}

}
