#pragma once

#include "Kaidel/Audio/AudioClip.h"
#include "MetadataFile.h"

namespace Kaidel
{
	class AudioSerializer 
	{
	public:
		void Serialize(const Path& path, Ref<AudioClip> audio, MetadataFile* mtdFile);
		void Deserialize(Ref<AudioClip> audio, const Path& path, MetadataFile* mtdFile);
	};
}
