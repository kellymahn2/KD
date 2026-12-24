#pragma once

#include "Event.h"

#include "Kaidel/Audio/AudioClip.h"

namespace Kaidel {
	
	class AudioStartEvent : public Event {
	public:
		AudioStartEvent(Ref<AudioClip> source)
			:m_Source(std::move(source)) {}
		
		Ref<AudioClip> GetSource() { return m_Source; }

		std::string ToString() const override
		{
			return fmt::format("AudioStartEvent: {}", (const void*)m_Source.Get());
		}

		EVENT_CLASS_TYPE(AudioStart)
		EVENT_CLASS_CATEGORY(EventCategoryAudio)
	private:
		Ref<AudioClip> m_Source;
	};

	class AudioEndEvent : public Event {
	public:
		AudioEndEvent(Ref<AudioClip> source)
			:m_Source(std::move(source)) {}

		Ref<AudioClip> GetSource() { return m_Source; }

		std::string ToString() const override
		{
			return fmt::format("AudioEndEvent: {}", (const void*)m_Source.Get());
		}

		EVENT_CLASS_TYPE(AudioEnd)
		EVENT_CLASS_CATEGORY(EventCategoryAudio)
	private:
		Ref<AudioClip> m_Source;
	};

	class AudioLoopEndEvent : public Event {
	public:
		AudioLoopEndEvent(Ref<AudioClip> source)
			:m_Source(std::move(source)) {}

		Ref<AudioClip> GetSource() { return m_Source; }

		std::string ToString() const override
		{
			return fmt::format("LoopEndEvent: {}", (const void*)m_Source.Get());
		}

		EVENT_CLASS_TYPE(AudioLoopEnd)
		EVENT_CLASS_CATEGORY(EventCategoryAudio)
	private:
		Ref<AudioClip> m_Source;
	};
}
