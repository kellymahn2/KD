#pragma once
#include "Kaidel/Core/Base.h"

#include "Kaidel/Core/UUID.h"

namespace Kaidel
{
	struct AudioBus : public IRCCounter<true>
	{
		UUID ID;
		std::string Name;

		virtual ~AudioBus() = default;

	private:

		static Ref<AudioBus> Create();

		friend class AudioBusManager;
	};

	class AudioBusManager 
	{
	public:

		static void Init();
		static void Shutdown();

		static Ref<AudioBus> CreateAudioBus(const std::string& name, UUID id = UUID());
	};

}
